#include "WireText.h"
#include <map>

namespace hise
{
namespace mcp
{
using namespace juce;

struct Instance::Impl
{
	Impl(Registry& tools, String companyName, String pluginName, int overridePort, int timeoutMs,
	     Resources docs) :
		local(tools), company(companyName.trim().toLowerCase()), plugin(pluginName.trim()),
		httpPort(overridePort == 0 ? 10000 + (int)((uint32)company.hashCode() % 39000) : overridePort),
		timeout(jmax(1, timeoutMs)), documents(std::move(docs)) {}

	Registry& local;
	const String company, plugin, uuid = Uuid().toString();
	const int httpPort, timeout;
	const Resources documents;
	CriticalSection state;
	String preferred, assigned, failure;
	WaitableEvent stopping { true };
	std::thread worker;

	void status(String current, String error = {})
	{
		const ScopedLock lock(state);
		assigned = current;
		failure = error;
		if (current.isNotEmpty())
			preferred = current;
	}

	struct Link : InterprocessConnection
	{
		Link() : InterprocessConnection(false, 0x484d4350) {}
		std::atomic<bool> started { false }, lost { false };
		void connectionMade() override { started = true; }
		void connectionLost() override { lost = true; }
		bool gone() const { return lost || (started && !isConnected()); }

		void messageReceived(const MemoryBlock& data) final
		{
			var message;
			if (data.getSize() > 512 * 1024
			    || parseWireJson(decodeWireText(std::string((const char*)data.getData(), data.getSize())), message).failed()
			    || !message.isObject())
				lost = true;
			else
				receive(message);
		}

		virtual void receive(const var&) = 0;

		CriticalSection sending;
		bool send(const var& message)
		{
			const ScopedLock lock(sending);
			const auto text = JSON::toString(message, true, 17);
			const auto bytes = text.getNumBytesAsUTF8();
			if (bytes > 512 * 1024 || !sendMessage(MemoryBlock(text.toRawUTF8(), bytes)))
				lost = true;
			return !lost;
		}
	};

	// Each accepted socket belongs to exactly one registration. Never look up a replacement after queuing.
	struct Peer final : Link
	{
		~Peer() override { disconnect(); }
		std::function<void(Peer&, const var&)> registerPeer;
		String id, plugin, name;
		CriticalSection replies;
		String pending;
		var reply;
		WaitableEvent ready;

		void receive(const var& message) override
		{
			if (id.isEmpty())
			{
				registerPeer(*this, message);
				return;
			}
			const ScopedLock lock(replies);
			if (pending.isNotEmpty() && message["call"].toString() == pending)
			{
				reply = message["result"];
				ready.signal();
			}
		}

		Result forward(const Context& context, const var& arguments, var& output)
		{
			const auto token = Uuid().toString();
			{
				const ScopedLock lock(replies);
				pending = token;
				reply = var();
				ready.reset();
			}
			auto input = arguments.clone();
			input.getDynamicObject()->removeProperty("instanceId");
			const auto remaining = context.deadline - Context::Clock::now();
			const auto ms = (int)std::chrono::duration_cast<std::chrono::milliseconds>(remaining).count();
			if (ms <= 0 || context.shouldStop())
				return Result::fail("Call cancelled or deadline exceeded");
			if (!send(rpcObject({ { "call", token }, { "instanceId", id }, { "arguments", input }, { "ms", ms } })))
				return Result::fail("Instance disconnected");

			while (!gone() && !context.shouldStop())
			{
				if (!ready.wait(5))
					continue;
				const ScopedLock lock(replies);
				pending.clear();
				if ((bool)reply["isError"])
					return Result::fail(reply["content"][0]["text"].toString());
				output = reply["structuredContent"];
				return output.isObject() ? Result::ok() : Result::fail("Invalid instance response");
			}
			if (gone())
				return Result::fail("Instance disconnected");
			send(rpcObject({ { "cancel", token } }));
			return Result::fail("Call cancelled or deadline exceeded");
		}
	};

	struct Owner final : InterprocessConnectionServer
	{
		explicit Owner(Impl& mount) : parent(mount), server(mount.timeout, mount.documents), http(server) {}
		~Owner() override
		{
			http.stop();
			stop();
			for (auto& peer : peers)
				peer->disconnect();
		}

		Impl& parent;
		CriticalSection lock;
		std::vector<std::shared_ptr<Peer>> peers;
		std::map<String, int> counters;
		Registry directory;
		Server server;
		HttpTransport http;

		InterprocessConnection* createConnectionObject() override
		{
			auto peer = std::make_shared<Peer>();
			peer->registerPeer = [this](Peer& p, const var& data) { add(p, data); };
			const ScopedLock sl(lock);
			peers.push_back(peer);
			return peer.get();
		}

		void prune()
		{
			// Join receiver threads only after releasing the directory lock.
			std::vector<std::shared_ptr<Peer>> removed;
			const ScopedLock sl(lock);
			for (auto it = peers.begin(); it != peers.end();)
			{
				if ((*it)->gone())
				{
					removed.push_back(*it);
					it = peers.erase(it);
				}
				else
					++it;
			}
		}

		void add(Peer& peer, const var& data)
		{
			const auto id = data["instanceId"].toString();
			const auto plugin = data["plugin"].toString();
			if (data["company"].toString() != parent.company || data["owner"].toString() != parent.uuid
			    || id.length() != 32 || !id.containsOnly("0123456789abcdef") || plugin.isEmpty() || plugin.length() > 128)
			{
				peer.lost = true;
				return;
			}
			// A caller may see the new entry immediately. Always send the acknowledgement first.
			const ScopedLock first(peer.sending);
			const auto prefix = plugin.toLowerCase().replaceCharacter(' ', '-') + "-";
			String name = data["preferred"].toString();
			const auto suffix = name.substring(prefix.length());
			{
				const ScopedLock sl(lock);
				StringArray used;
				for (const auto& other : peers)
				{
					if (other->gone())
						continue;
					if (other->id == id)
					{
						peer.lost = true;
						return;
					}
					used.add(other->name);
				}
				auto& counter = counters[prefix];
				if (!name.startsWith(prefix) || suffix.length() < 3 || suffix.length() > 8
				    || !suffix.containsOnly("0123456789") || suffix.getIntValue() == 0 || used.contains(name))
				{
					do
					{
						name = prefix + String(++counter).paddedLeft('0', 3);
					} while (used.contains(name));
				}
				else
					counter = jmax(counter, suffix.getIntValue());
				peer.name = name;
				peer.plugin = plugin;
				peer.id = id;
			}
			peer.send(rpcObject({ { "name", name }, { "company", parent.company }, { "owner", parent.uuid } }));
		}

		Result list(var& output)
		{
			Array<var> items;
			const ScopedLock sl(lock);
			for (const auto& p : peers)
				if (p->id.isNotEmpty() && !p->gone())
					items.add(rpcObject({ { "instanceId", p->id }, { "name", p->name }, { "plugin", p->plugin } }));
			output = rpcObject({ { "instances", items } });
			return Result::ok();
		}

		void capture(Context& context, const var& args)
		{
			const auto id = args["instanceId"].toString();
			const ScopedLock sl(lock);
			for (const auto& p : peers)
			{
				if (id.isNotEmpty() && p->id == id && !p->gone())
				{
					context.forward = [p](const Context& c, const var& input, var& out)
					{
						return p->forward(c, input, out);
					};
					context.isCancelled = [p, cancel = context.isCancelled] { return p->gone() || (cancel && cancel()); };
					return;
				}
			}
		}

		bool start(const var& info)
		{
			server.directory = &directory;
			server.capture = [this](Context& c, const var& args) { capture(c, args); };
			const auto empty = JSON::fromString(R"({"type":"object","properties":{},"additionalProperties":false})");
			if (directory.add("list_instances", "List armed instances", empty, {},
			    [this](const Context&, const var&, var& out) { return list(out); }, { true }).failed())
				return false;

			// Only the common read-only tool is routable. Custom catalogs and writes are later milestones.
			auto schema = info["inputSchema"].clone();
			if (!schema["properties"].isObject())
				return false;
			schema["properties"].getDynamicObject()->setProperty("instanceId", rpcObject({ { "type", "string" } }));
			Array<var> required;
			if (auto* existing = schema["required"].getArray())
				required = *existing;
			required.add("instanceId");
			schema.getDynamicObject()->setProperty("required", required);
			auto route = [](const Context& c, const var& args, var& out)
			{
				if (c.forward)
					return c.forward(c, args, out);
				return Result::fail("Instance not available");
			};
			if (server.tools.add("get_plugin_info", "Read an armed plugin by instanceId", schema,
			                     info["outputSchema"], route, { true }).failed())
				return false;
			if (!beginWaitingForSocket(0, "127.0.0.1") || getBoundPort() <= 0)
				return false;
			const auto data = rpcObject({ { "company", parent.company }, { "owner", parent.uuid },
			                              { "port", getBoundPort() } });
			return http.start(parent.httpPort, JSON::toString(data, true)) > 0;
		}
	};

	// Receive only deposits work or signals cancellation. The mount thread runs the target registry.
	struct Client final : Link
	{
		Client(Impl& mount, String ownerId) : parent(mount), owner(ownerId) {}
		~Client() override { disconnect(); }
		Impl& parent;
		const String owner;
		CriticalSection lock;
		WaitableEvent wake;
		std::atomic<bool> registered { false }, cancelled { false };
		String active;
		var next;

		void receive(const var& message) override
		{
			if (!registered)
			{
				if (message["company"].toString() != parent.company || message["owner"].toString() != owner
				    || message["name"].toString().isEmpty())
				{
					lost = true;
					return;
				}
				parent.status(message["name"].toString());
				registered = true;
				return;
			}
			const ScopedLock sl(lock);
			if (message.hasProperty("cancel"))
			{
				const auto token = message["cancel"].toString();
				if (active == token)
					cancelled = true;
				if (next["call"].toString() == token)
					next = var();
			}
			else if (message["instanceId"].toString() == parent.uuid && message["call"].isString()
			         && message["arguments"].isObject() && message["ms"].isInt() && next.isVoid())
			{
				next = message;
				wake.signal();
			}
			else
				lost = true;
		}

		void execute()
		{
			var request;
			{
				const ScopedLock sl(lock);
				if (next.isVoid())
					return;
				request = next;
				next = var();
				active = request["call"].toString();
				cancelled = false;
			}
			Context context(parent.stopping, jmin(parent.timeout, (int)request["ms"]),
			                [this] { return cancelled || gone(); });
			const auto result = parent.local.call("get_plugin_info", request["arguments"], context);
			if (!cancelled && !gone())
				send(rpcObject({ { "call", active }, { "result", result } }));
		}
	};

	void run()
	{
		var info;
		const auto catalog = local.list();
		for (const auto& descriptor : *catalog.getArray())
			if (descriptor["name"].toString() == "get_plugin_info")
				info = descriptor;
		if (company.isEmpty() || company.length() > 128 || plugin.isEmpty() || plugin.length() > 128
		    || httpPort < 1 || httpPort > 65535 || !local.policyFor("get_plugin_info").readOnly)
		{
			status({}, "Expected company, plugin, valid port and read-only get_plugin_info");
			return;
		}

		std::unique_ptr<Owner> host;
		while (!stopping.wait(0))
		{
			const auto text = HttpTransport::discover(httpPort);
			if (text.isEmpty())
			{
				if (!host && !stopping.wait(0))
				{
					auto candidate = std::make_unique<Owner>(*this);
					if (candidate->start(info))
					{
						host = std::move(candidate);
						continue;
					}
					status({}, "Cannot claim company endpoint; retrying discovery");
				}
				stopping.wait(250);
				continue;
			}
			var data;
			if (parseWireJson(text, data).failed() || data["company"].toString() != company
			    || !data["port"].isInt() || (int)data["port"] <= 0 || (int)data["port"] > 65535
			    || data["owner"].toString().length() != 32)
			{
				status({}, "Company mismatch or incompatible endpoint on port " + String(httpPort));
				return;
			}
			const auto owner = data["owner"].toString();
			Client client(*this, owner);
			if (client.connectToSocket("127.0.0.1", data["port"], 300))
			{
				client.send(rpcObject({ { "company", company }, { "owner", owner }, { "instanceId", uuid },
				                        { "plugin", plugin }, { "preferred", preferred } }));
				const auto limit = Time::getMillisecondCounterHiRes() + 1500.0;
				while (!stopping.wait(0) && !client.gone())
				{
					if (!client.registered && Time::getMillisecondCounterHiRes() >= limit)
						break;
					if (host)
						host->prune();
					if (client.wake.wait(50))
						client.execute();
				}
			}
			client.disconnect();
			status({});
			stopping.wait(100);
		}
	}
};

Instance::Instance(Registry& tools, String company, String plugin, int portOverride, int timeoutMs,
                   Resources documents) :
	impl(new Impl(tools, company, plugin, portOverride, timeoutMs, std::move(documents))) {}
Instance::~Instance() { disarm(); }
String Instance::id() const { return impl->uuid; }
int Instance::port() const { return impl->httpPort; }
String Instance::name() const { const ScopedLock lock(impl->state); return impl->assigned; }
String Instance::error() const { const ScopedLock lock(impl->state); return impl->failure; }

void Instance::arm(String preferredName)
{
	if (impl->worker.joinable())
		return;
	if (preferredName.isNotEmpty())
		impl->preferred = preferredName;
	impl->stopping.reset();
	impl->worker = std::thread([this] { impl->run(); });
}

void Instance::disarm()
{
	impl->stopping.signal();
	if (impl->worker.joinable())
		impl->worker.join();
	impl->status({});
}
}
}
