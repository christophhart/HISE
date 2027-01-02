#pragma once

#include <atomic>
#include <vector>

namespace hise
{
namespace ai
{
struct ToolCall
{
	juce::String id, name;
	juce::var arguments;
};

struct Message
{
	enum class Role { System, User, Assistant, Tool };
	Role role = Role::Assistant;
	juce::String text, callId;
	std::vector<ToolCall> calls;
};

/** A synchronous request. The client must honour the remaining timeout and cancellation. */
struct InferenceClient
{
	virtual ~InferenceClient() = default;
	virtual juce::Result complete(const std::vector<Message>& messages, const juce::Array<juce::var>& tools,
	                              Message& reply, int timeoutMs, const std::atomic<bool>& cancelled) = 0;
};

class OpenAIClient final : public InferenceClient
{
public:
	struct Config
	{
		juce::String baseUrl, model, apiKey, reasoningEffort;
		bool allowInsecureHttp = false;
	};
	explicit OpenAIClient(Config c) : config(std::move(c)) {}
	/** Typed judgments use /decisions, not a Chat Completions message. */
	juce::Result decide(const juce::var& state, const juce::var& questions, juce::var& response,
	                    int timeoutMs, const std::atomic<bool>& cancelled) const;
	juce::Result complete(const std::vector<Message>& messages, const juce::Array<juce::var>& tools,
	                      Message& reply, int timeoutMs, const std::atomic<bool>& cancelled) override;
private:
	Config config;
};

/** One local prompt at a time. Only cancel() may be called concurrently. */
class Agent
{
public:
	struct Config
	{
		int maxIterations = 5, maxToolCalls = 10, timeoutMs = 30000, confirmationMs = 60000;
		bool summarize = false;
		juce::String instructions;
	};

	struct Listener
	{
		virtual ~Listener() = default;
		virtual void inferenceStarted(int) {}
		virtual void toolCalled(const juce::String&, const juce::var&) {}
		virtual void toolCompleted(const juce::String&, const juce::var&) {}
	};

	struct Outcome
	{
		enum class State { Failed, AwaitingConfirmation, Completed, Rejected };
		State state = State::Failed;
		juce::String message;
		ToolCall proposal;
		juce::var result;
		int iterations = 0, calls = 0;
	};

	Agent(InferenceClient& client, mcp::Server& server, Config config, Listener* listener = nullptr);
	~Agent();
	Outcome perform(const juce::String& prompt);
	Outcome confirm(bool approve);
	void cancel();

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};
}
}
