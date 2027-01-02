#include "../mcp/WireText.h"
#include <map>
#include <thread>

namespace hise
{
namespace ai
{
namespace chatCompletions
{
using namespace juce;
using Names = std::map<String, String>;

// Validate the full authority, not a prefix or JUCE's extracted domain. Keep the base path
// literal: URL parameters would otherwise be folded into the JSON POST body by JUCE.
static bool validBase(const OpenAIClient::Config& config)
{
	const auto& base = config.baseUrl;
	const bool secure = base.startsWith("https://");
	if (!secure && !base.startsWith("http://")) return false;

	const auto rest = base.substring(secure ? 8 : 7);
	const auto authority = rest.upToFirstOccurrenceOf("/", false, false);
	const auto path = rest.substring(authority.length());
	const String letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
	if (!path.containsOnly(letters + "/-._~")) return false;

	const auto host = authority.startsWith("[::1]") ? String("[::1]")
	                                                : authority.upToFirstOccurrenceOf(":", false, false);
	if (host.isEmpty() || (host != "[::1]" && !host.containsOnly(letters + ".-"))) return false;
	if (!secure && host != "127.0.0.1" && host != "[::1]" && !host.equalsIgnoreCase("localhost"))
	{
		// Only opt in on a trusted network. Never send bearer keys over non-loopback HTTP.
		if (!config.allowInsecureHttp || config.apiKey.isNotEmpty()) return false;
	}

	const auto suffix = authority.substring(host.length());
	if (suffix.isEmpty()) return true;
	const auto port = suffix.substring(1);
	return suffix.startsWithChar(':') && port.length() <= 5 && port.containsOnly("0123456789")
	    && port.getIntValue() >= 1 && port.getIntValue() <= 65535;
}

// MCP permits dots and up to 128 characters. Use the same alias in history even on a
// tools-disabled summary request. Reject collisions when building the advertised set.
static String functionName(const String& name)
{
	if (name.length() <= 64 && !name.containsChar('.')) return name;
	return name.substring(0, 46).replaceCharacter('.', '_') + "__" + String::toHexString(name.hashCode64());
}

static var functionCall(const ToolCall& call)
{
	var function(new DynamicObject());
	function.getDynamicObject()->setProperty("name", functionName(call.name));
	function.getDynamicObject()->setProperty("arguments", JSON::toString(call.arguments, true, 17));
	var item(new DynamicObject());
	item.getDynamicObject()->setProperty("type", "function");
	item.getDynamicObject()->setProperty("id", call.id);
	item.getDynamicObject()->setProperty("function", function);
	return item;
}

static var encode(const Message& message)
{
	var item(new DynamicObject());
	auto& object = *item.getDynamicObject();
	object.setProperty("content", message.text);
	switch (message.role)
	{
		case Message::Role::System: object.setProperty("role", "system"); break;
		case Message::Role::User: object.setProperty("role", "user"); break;
		case Message::Role::Tool:
			object.setProperty("role", "tool");
			object.setProperty("tool_call_id", message.callId);
			break;
		case Message::Role::Assistant:
			object.setProperty("role", "assistant");
			if (!message.calls.empty())
			{
				Array<var> calls;
				for (const auto& call : message.calls) calls.add(functionCall(call));
				object.setProperty("tool_calls", calls);
			}
			break;
	}
	return item;
}

static bool addTools(DynamicObject& request, const Array<var>& tools, Names& names)
{
	Array<var> functions;
	for (const auto& tool : tools)
	{
		if (!tool["name"].isString() || !tool["description"].isString() || !tool["inputSchema"].getDynamicObject())
			return false;
		const auto name = tool["name"].toString();
		const auto alias = functionName(name);
		if (name.isEmpty() || !names.emplace(alias, name).second) return false;
		var function(new DynamicObject());
		function.getDynamicObject()->setProperty("name", alias);
		function.getDynamicObject()->setProperty("description", tool["description"]);
		function.getDynamicObject()->setProperty("parameters", tool["inputSchema"]);
		var item(new DynamicObject());
		item.getDynamicObject()->setProperty("type", "function");
		item.getDynamicObject()->setProperty("function", function);
		functions.add(item);
	}
	if (!functions.isEmpty()) request.setProperty("tools", functions);
	return true;
}

static bool matches(const var& value, const char* text)
{
	return value.isString() && value.toString() == text;
}

static bool decode(const std::string& bytes, const Names& names, Message& reply)
{
	var root;
	if (mcp::parseWireJson(mcp::decodeWireText(bytes), root).failed())
		return false;
	const auto& choices = root["choices"];
	if (!root["error"].isVoid() || !choices.isArray() || choices.size() != 1) return false;
	const auto& choice = choices[0];
	const auto& message = choice["message"];
	const auto& content = message["content"];
	const auto& calls = message["tool_calls"];
	if (!matches(message["role"], "assistant") || !message["function_call"].isVoid()
	    || !message["refusal"].isVoid() || !choice["error"].isVoid()
	    || (!content.isVoid() && !content.isString()) || (!calls.isVoid() && !calls.isArray()))
		return false;
	if (content.isString()) reply.text = content.toString();
	if (calls.isVoid() || calls.size() == 0)
		return matches(choice["finish_reason"], "stop") && reply.text.isNotEmpty();
	if (!matches(choice["finish_reason"], "tool_calls")) return false;

	std::set<String> ids;
	for (const auto& item : *calls.getArray())
	{
		const auto& function = item["function"];
		if (!matches(item["type"], "function") || !item["id"].isString() || !function["name"].isString()
		    || !function["arguments"].isString()) return false;
		const auto found = names.find(function["name"].toString());
		ToolCall call;
		call.id = item["id"].toString();
		if (found == names.end() || call.id.trim().isEmpty() || !ids.insert(call.id).second
		    || mcp::parseWireJson(function["arguments"].toString(), call.arguments).failed()
		    || !call.arguments.getDynamicObject()) return false;
		call.name = found->second;
		reply.calls.push_back(std::move(call));
	}
	return true;
}

struct Deadline final : WebInputStream::Listener
{
	Deadline(int timeoutMs, const std::atomic<bool>& flag)
		: end(Time::getMillisecondCounterHiRes() + timeoutMs), cancelled(flag) {}

	int remaining() const { return (int)jmax(0.0, end - Time::getMillisecondCounterHiRes()); }
	bool stopped() const { return cancelled.load() || remaining() == 0; }
	bool postDataSendProgress(WebInputStream&, int, int) override { return !stopped(); }
	Result failure() const { return Result::fail(cancelled.load() ? "Inference cancelled" : "Inference timed out"); }

	const double end;
	const std::atomic<bool>& cancelled;
};

// Native timeouts can be inactivity limits. Interrupt blocking I/O too, but never
// detach work that could outlive the stream, caller's cancellation flag or plugin.
struct Watchdog
{
	Watchdog(WebInputStream& stream, const Deadline& deadline)
		: worker([this, &stream, &deadline]
		{
			while (!deadline.stopped())
				if (done.wait(10)) return;
			stream.cancel();
		}) {}

	~Watchdog()
	{
		done.signal();
		worker.join();
	}

	WaitableEvent done;
	std::thread worker;
};

static Result receive(WebInputStream& stream, Deadline& deadline, std::string& bytes)
{
	constexpr int kMaxBytes = 1024 * 1024;
	const auto failure = Result::fail("Inference transport failed");
#if !JUCE_MAC
	Watchdog watchdog(stream, deadline);
#endif
	if (!stream.connect(&deadline) || deadline.stopped()) return failure;
#if JUCE_MAC
	// Mac connect() polls the listener every millisecond and may reset its connection
	// on failure without taking the cancel lock. Only cancel concurrent reads there.
	Watchdog watchdog(stream, deadline);
#endif
	const auto status = stream.getStatusCode();
	if (status != 200) return Result::fail("Inference HTTP status " + String(status));
	const auto length = stream.getTotalLength();
	const auto oversized = Result::fail("Inference response too large");
	if (length > kMaxBytes) return oversized;
	while (!deadline.stopped())
	{
		char buffer[8192];
		const int n = stream.read(buffer, (int)sizeof(buffer));
		if (n <= 0)
		{
#if JUCE_ANDROID
			// JuceHTTPStream.isExhausted() always returns false; Java reports EOF as -1.
			if (n != -1) return failure;
#else
			if (n != 0 || !stream.isExhausted()) return failure;
#endif
			if (stream.isError() || (length >= 0 && length != (int64)bytes.size())) return failure;
			return Result::ok();
		}
		if (bytes.size() + (size_t)n > kMaxBytes) return oversized;
		bytes.append(buffer, (size_t)n);
	}
	return deadline.failure();
}

static Result post(const OpenAIClient::Config& config, const String& path, const var& request,
                   Deadline& deadline, std::string& bytes)
{
	if (deadline.stopped()) return deadline.failure();
#if JUCE_LINUX && !JUCE_USE_CURL
	// The raw socket backend lacks TLS and unconditionally honours http_proxy even
	// for loopback. Do not send local prompts or credentials through that fallback.
	return Result::fail("Inference requires JUCE_USE_CURL on Linux");
#endif
	if (!validBase(config) || config.model.trim().isEmpty()
	    || !config.apiKey.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~+/="))
		return Result::fail("Invalid inference configuration");

	String headers = "Content-Type: application/json\r\nAccept: application/json\r\nAccept-Encoding: identity\r\n";
	if (config.apiKey.isNotEmpty()) headers << "Authorization: Bearer " << config.apiKey << "\r\n";
	const URL url(config.baseUrl.trimCharactersAtEnd("/") + path);
	WebInputStream stream(url.withPOSTData(JSON::toString(request, true)), true);
	if (deadline.stopped()) return deadline.failure();
	stream.withExtraHeaders(headers).withNumRedirectsToFollow(0).withConnectionTimeout(jmax(1, deadline.remaining()));
	const auto result = receive(stream, deadline, bytes);
	return deadline.stopped() ? deadline.failure() : result;
}
}

juce::Result OpenAIClient::decide(const juce::var& state, const juce::var& questions, juce::var& response,
                                 int timeoutMs, const std::atomic<bool>& cancelled) const
{
	using namespace juce;
	using namespace chatCompletions;
	Deadline deadline(timeoutMs, cancelled);
	var request(new DynamicObject());
	request.getDynamicObject()->setProperty("model", config.model);
	request.getDynamicObject()->setProperty("state", state);
	request.getDynamicObject()->setProperty("questions", questions);
	std::string bytes;
	if (auto r = post(config, "/decisions", request, deadline, bytes); r.failed())
		return r;
	if (mcp::parseWireJson(mcp::decodeWireText(bytes), response).failed() || response.hasProperty("error")
	    || !response["answers"].isObject())
		return Result::fail("Invalid decisions response");
	return deadline.stopped() ? deadline.failure() : Result::ok();
}

juce::Result OpenAIClient::complete(const std::vector<Message>& messages, const juce::Array<juce::var>& tools,
                                    Message& reply, int timeoutMs, const std::atomic<bool>& cancelled)
{
	using namespace juce;
	using namespace chatCompletions;
	Deadline deadline(timeoutMs, cancelled);
	var request(new DynamicObject());
	Array<var> history;
	for (const auto& message : messages) history.add(encode(message));
	request.getDynamicObject()->setProperty("model", config.model);
	request.getDynamicObject()->setProperty("messages", history);
	request.getDynamicObject()->setProperty("stream", false);
	if (config.reasoningEffort.isNotEmpty())
		request.getDynamicObject()->setProperty("reasoning_effort", config.reasoningEffort);
	Names names;
	if (!addTools(*request.getDynamicObject(), tools, names)) return Result::fail("Invalid inference tools");
	std::string bytes;
	if (auto r = post(config, "/chat/completions", request, deadline, bytes); r.failed())
		return r;
	Message parsed;
	const bool valid = decode(bytes, names, parsed);
	if (deadline.stopped()) return deadline.failure();
	if (!valid) return Result::fail("Invalid inference response");
	reply = std::move(parsed);
	return Result::ok();
}
}
}
