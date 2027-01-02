#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <vector>

namespace hise
{
namespace mcp
{
/** Valid only during a synchronous call. Long operations must cooperate with cancellation. */
class Context
{
public:
	bool shouldStop() const;
	bool wait(int milliseconds) const;

private:
	friend class Server;
	friend class Instance;
	// Pin the connection, not just the UUID, before entering the execution gate.
	std::function<juce::Result(const Context&, const juce::var&, juce::var&)> forward;
	using Clock = std::chrono::steady_clock;
	Context(const juce::WaitableEvent& stop, int timeout, std::function<bool()> cancelled);
	const juce::WaitableEvent& shutdown;
	Clock::time_point deadline;
	std::function<bool()> isCancelled;
};

enum class Confirmation { Default, Never, Always };

/** Trusted registration metadata, never set by an RPC caller. Unknown effects count as writes. */
struct Policy
{
	bool readOnly = false;
	Confirmation confirmation = Confirmation::Default;

	bool needsConfirmation() const
	{
		return confirmation == Confirmation::Always || (!readOnly && confirmation == Confirmation::Default);
	}
};

/** Local preflight and execution receipt. A nonzero revision pins a previously validated call. */
struct CallControl
{
	bool validateOnly = false;
	juce::uint64 revision = 0;
	bool dispatched = false;
};

/** One per target. Populate before serving; the catalog is immutable while in use. */
class Registry
{
public:
	Registry();
	~Registry();
	using Callback = std::function<juce::Result(const Context&, const juce::var&, juce::var&)>;
	/** Optional side-effect-free check after schema validation, before confirmation or dispatch. */
	using Preflight = std::function<juce::Result(const juce::var&)>;
	juce::Result add(const juce::String& name, const juce::String& description, const juce::var& inputSchema,
	                 const juce::var& outputSchema, Callback callback, Policy policy = {}, Preflight check = {});
	Policy policyFor(const juce::String& name) const;
	juce::var list() const;
	bool contains(const juce::String& name) const;
	juce::var call(const juce::String& name, const juce::var& arguments, const Context& context,
	               CallControl* control = nullptr);

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};

/** Immutable text served by exact URI, without file or network resolution. */
struct TextResource
{
	juce::String uri, name, description, mimeType, text;
};
using Resources = std::vector<TextResource>;

/** Stateless JSON-RPC endpoint shared by local and network callers. */
class Server
{
public:
	explicit Server(int timeoutMs = 30000, Resources documents = {});
	Registry tools;

	struct Reply
	{
		juce::var body;
		bool modern = false;
	};

	using CheckEnvelope = std::function<bool(const juce::var&, bool modern)>;
	Reply handleRequest(const juce::String& json, CheckEnvelope check = {}, std::function<bool()> cancelled = {},
	                    CallControl* control = nullptr);
	void shutdown();

private:
	friend class Instance;
	Registry* directory = nullptr;
	std::function<void(Context&, const juce::var&)> capture;
	juce::WaitableEvent stopping { true };
	const int timeout;
	const Resources resources;
};

#if HISE_INCLUDE_MCP_SERVER
/** One per processor. The local registry must outlive the mount. Arm/disarm off the audio thread. */
class Instance
{
public:
	Instance(Registry& localTools, juce::String company, juce::String plugin, int portOverride = 0,
	         int timeoutMs = 30000, Resources documents = {});
	~Instance();
	void arm(juce::String preferredName = {});
	void disarm();
	juce::String id() const;
	juce::String name() const;
	juce::String error() const;
	int port() const;

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};

/** Single-use loopback listener. Stop joins its workers; the server must outlive it. */
class HttpTransport
{
public:
	explicit HttpTransport(Server& server);
	~HttpTransport();
	int start(int port = 0, const juce::String& discovery = {});
	static juce::String discover(int port);
	void stop();

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};
#endif
}
}
