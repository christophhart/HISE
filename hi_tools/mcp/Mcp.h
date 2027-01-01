#pragma once

#include <chrono>
#include <functional>
#include <memory>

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
	using Clock = std::chrono::steady_clock;
	Context(const juce::WaitableEvent& stop, int timeout, std::function<bool()> cancelled);
	const juce::WaitableEvent& shutdown;
	Clock::time_point deadline;
	std::function<bool()> isCancelled;
};

/** One per target. Populate before serving; the catalog is immutable while in use. */
class Registry
{
public:
	Registry();
	~Registry();
	using Callback = std::function<juce::Result(const Context&, const juce::var&, juce::var&)>;
	juce::Result add(const juce::String& name, const juce::String& description, const juce::var& inputSchema,
	                 const juce::var& outputSchema, Callback callback);
	juce::var list() const;
	bool contains(const juce::String& name) const;
	juce::var call(const juce::String& name, const juce::var& arguments, const Context& context);

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};

/** Stateless JSON-RPC endpoint shared by local and network callers. */
class Server
{
public:
	explicit Server(int timeoutMs = 30000);
	Registry tools;

	struct Reply
	{
		juce::var body;
		bool modern = false;
	};

	using CheckEnvelope = std::function<bool(const juce::var&, bool modern)>;
	Reply handleRequest(const juce::String& json, CheckEnvelope check = {}, std::function<bool()> cancelled = {});
	void shutdown();

private:
	juce::WaitableEvent stopping { true };
	const int timeout;
};

#if HISE_INCLUDE_MCP_SERVER
/** Single-use loopback listener. Stop joins its workers; the server must outlive it. */
class HttpTransport
{
public:
	explicit HttpTransport(Server& server);
	~HttpTransport();
	int start(int port = 0);
	void stop();

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};
#endif
}
}
