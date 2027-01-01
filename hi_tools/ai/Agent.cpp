namespace hise
{
namespace ai
{
using namespace juce;

struct Agent::Impl
{
	using Clock = std::chrono::steady_clock;
	using State = Outcome::State;

	Impl(InferenceClient& c, mcp::Server& s, Config options, Listener* l) :
		client(c), server(s), config(std::move(options)), listener(l) {}

	InferenceClient& client;
	mcp::Server& server;
	Config config;
	Listener* listener;
	std::atomic<bool> cancelled { false };

	// Owned only for one prompt, including any time suspended for a developer-supplied confirmation UI.
	struct Run
	{
		Clock::time_point deadline, paused;
		std::vector<Message> messages;
		Array<var> tools;
		StringArray names;
		std::vector<ToolCall> pending;
		String proposalText;
		size_t next = 0;
		uint64 approvalRevision = 0;
		int rounds = 0, calls = 0, requestId = 0;
	};
	std::unique_ptr<Run> run;

	int timeLeft() const
	{
		return (int)std::chrono::duration_cast<std::chrono::milliseconds>(run->deadline - Clock::now()).count();
	}

	bool stopped() const { return cancelled.load() || timeLeft() <= 0; }

	Outcome finish(State state, const String& text, const var& result = {})
	{
		Outcome out { state, text, {}, result, run->rounds, run->calls };
		run.reset();
		return out;
	}

	Outcome fail(const String& text) { return finish(State::Failed, text); }

	var rpc(const String& method, var params, mcp::CallControl* control = nullptr)
	{
		const auto meta = mcp::rpcObject({ { "io.modelcontextprotocol/protocolVersion", "2026-07-28" },
		                                   { "io.modelcontextprotocol/clientCapabilities", mcp::rpcObject({}) } });
		params.getDynamicObject()->setProperty("_meta", meta);
		auto request = mcp::rpcObject({ { "jsonrpc", "2.0" }, { "id", ++run->requestId },
		                               { "method", method }, { "params", params } });
		return server.handleRequest(JSON::toString(request, true, 17), {}, [this] { return stopped(); }, control).body;
	}

	Result infer(Message& reply, bool summary)
	{
		if (stopped())
			return Result::fail("Cancelled or timed out");
		if (run->rounds >= config.maxIterations)
			return Result::fail("Inference budget exhausted");
		++run->rounds;
		if (listener != nullptr)
			listener->inferenceStarted(run->rounds);
		if (stopped())
			return Result::fail("Cancelled or timed out");

		const Array<var> none;
		auto status = client.complete(run->messages, summary ? none : run->tools, reply, timeLeft(), cancelled);
		if (stopped())
			return Result::fail("Cancelled or timed out");
		if (status.failed())
			return status;
		if (reply.role != Message::Role::Assistant || (summary && !reply.calls.empty())
		    || (reply.calls.empty() && reply.text.trim().isEmpty()))
			return Result::fail("Invalid assistant response");
		return Result::ok();
	}

	Outcome start(const String& prompt)
	{
		if (run)
			return { State::Failed, "Prompt already active", {}, {}, 0, 0 };
		cancelled = false;
		run = std::make_unique<Run>();
		run->deadline = Clock::now() + std::chrono::milliseconds(config.timeoutMs);
		if (prompt.trim().isEmpty())
			return fail("Empty prompt");

		const auto listing = rpc("tools/list", mcp::rpcObject({}));
		const auto* descriptors = listing["result"]["tools"].getArray();
		if (descriptors == nullptr)
			return fail("MCP discovery failed");

		StringArray writes;
		for (const auto& descriptor : *descriptors)
		{
			const auto name = descriptor["name"].toString();
			if (name == "list_instances" || name == "select_instance" || name == "get_current_instance")
				continue;
			run->tools.add(descriptor);
			run->names.add(name);
			if (!server.tools.policyFor(name).readOnly)
				writes.add(name);
		}

		String instructions = "Handle one request on this instrument. Inspect before editing. "
			"Use at most one write, alone in its round. Submit all edits as one batch. "
			"Do not ask follow-up questions. If ambiguous, explain without editing. "
			"Never claim an edit without a successful tool result. Write tools: ";
		instructions << writes.joinIntoString(", ") << "\n" << config.instructions;
		run->messages.push_back({ Message::Role::System, instructions, {}, {} });
		run->messages.push_back({ Message::Role::User, prompt, {}, {} });
		return advance();
	}

	Result plan(Message& reply)
	{
		if (reply.calls.size() > (size_t)jmax(0, config.maxToolCalls - run->calls))
			return Result::fail("Tool budget exhausted");
		run->calls += (int)reply.calls.size();
		StringArray ids;
		String problem;
		for (auto& call : reply.calls)
		{
			if (call.id.isEmpty() || ids.contains(call.id) || !call.arguments.isObject()
			    || !ValidatedJSON::Schema::checkJSON(call.arguments, "arguments").wasOk())
				return Result::fail("Malformed function call");
			ids.add(call.id);
			call.arguments = call.arguments.clone();
			if (!run->names.contains(call.name))
				problem = "Unknown or unavailable tool: " + call.name;
			else if (reply.calls.size() > 1 && !server.tools.policyFor(call.name).readOnly)
				problem = "A write must be the only call in its round";
		}

		run->messages.push_back(reply);
		run->pending.clear();
		run->next = 0;
		if (problem.isEmpty())
		{
			run->proposalText = reply.text;
			run->pending = std::move(reply.calls);
		}
		else
			for (const auto& call : reply.calls)
				run->messages.push_back({ Message::Role::Tool, "Batch rejected: " + problem, call.id, {} });
		return Result::ok();
	}

	Outcome advance()
	{
		while (!stopped())
		{
			if (run->next == run->pending.size())
			{
				Message reply;
				if (auto r = infer(reply, false); r.failed())
					return fail(r.getErrorMessage());
				if (reply.calls.empty())
					return finish(State::Completed, reply.text);
				if (auto r = plan(reply); r.failed())
					return fail(r.getErrorMessage());
				continue;
			}

			const auto& call = run->pending[run->next];
			const auto policy = server.tools.policyFor(call.name);
			const bool approved = run->approvalRevision != 0;
			mcp::CallControl control { policy.needsConfirmation() && !approved, run->approvalRevision };
			run->approvalRevision = 0;
			if (!control.validateOnly && listener != nullptr)
				listener->toolCalled(call.name, call.arguments.clone());

			auto params = mcp::rpcObject({ { "name", call.name }, { "arguments", call.arguments } });
			const auto response = rpc("tools/call", params, &control);
			const auto& result = response["result"];
			if (!result.isObject())
				return fail(response["error"]["message"].toString());
			const bool error = (bool)result["isError"];
			if (control.validateOnly && !error)
			{
				run->approvalRevision = control.revision;
				run->paused = Clock::now();
				ToolCall proposal { call.id, call.name, call.arguments.clone() };
				return { State::AwaitingConfirmation, run->proposalText, proposal, {}, run->rounds, run->calls };
			}

			if (!control.validateOnly && listener != nullptr)
				listener->toolCompleted(call.name, result.clone());
			const auto text = !error && result.hasProperty("structuredContent")
				? JSON::toString(result["structuredContent"], true, 17) : result["content"][0]["text"].toString();
			if (error && (approved || (control.dispatched && !policy.readOnly)))
				return finish(State::Failed, text, result);

			run->messages.push_back({ Message::Role::Tool, error ? "Error: " + text : text, call.id, {} });
			++run->next;
			if (!policy.readOnly && control.dispatched)
			{
				// No more decisions after dispatch. A failed summary must not invite a second write.
				if (config.summarize && run->rounds < config.maxIterations)
				{
					run->messages.push_back({ Message::Role::User, "Summarize the verified result only.", {}, {} });
					Message summary;
					if (infer(summary, true).wasOk())
						return finish(State::Completed, summary.text, result);
				}
				return finish(State::Completed, call.name + ": " + text, result);
			}
		}
		return fail("Cancelled or timed out");
	}

	Outcome confirm(bool approve)
	{
		if (!run || run->approvalRevision == 0)
			return { State::Failed, "No pending confirmation", {}, {}, 0, 0 };
		if (!approve)
			return finish(State::Rejected, "Rejected");
		const auto paused = Clock::now() - run->paused;
		if (cancelled.load() || paused >= std::chrono::milliseconds(config.confirmationMs))
			return fail("Confirmation expired or cancelled");
		run->deadline += paused;
		return advance();
	}
};

Agent::Agent(InferenceClient& client, mcp::Server& server, Config config, Listener* listener) :
	impl(new Impl(client, server, std::move(config), listener)) {}
Agent::~Agent() = default;
Agent::Outcome Agent::perform(const String& prompt) { return impl->start(prompt); }
Agent::Outcome Agent::confirm(bool approve) { return impl->confirm(approve); }
void Agent::cancel() { impl->cancelled = true; }
}
}
