namespace hise
{
namespace ai
{
using namespace juce;

struct EmbeddedAgentTests : public UnitTest
{
	EmbeddedAgentTests() : UnitTest("Embedded Agent tests") {}
	using State = Agent::Outcome::State;
	using Role = Message::Role;

	struct ReplayClient final : InferenceClient
	{
		std::vector<Message> replies;
		std::vector<std::vector<Message>> histories;
		std::vector<Array<var>> catalogs;
		std::function<void()> duringInference;

		Result complete(const std::vector<Message>& messages, const Array<var>& tools, Message& reply,
		                int timeoutMs, const std::atomic<bool>& cancelled) override
		{
			const auto index = histories.size();
			histories.push_back(messages);
			catalogs.push_back(tools);
			if (index >= replies.size() || timeoutMs <= 0 || cancelled.load())
				return Result::fail("Unexpected inference");

			reply = replies[index];
			if (duringInference)
				duringInference(); // Simulate cancellation or expiry as a reply arrives.
			return Result::ok();
		}

		String toolText(size_t round, const String& id) const
		{
			if (round < histories.size())
				for (const auto& message : histories[round])
					if (message.role == Role::Tool && message.callId == id)
						return message.text;

			return {};
		}
	};

	struct Instrument
	{
		var controls = JSON::fromString(R"({"reverb":20,"gain":73})");
		int reads = 0, writes = 0;
		bool failWrite = false;
		mcp::Server server;

		explicit Instrument(UnitTest& test)
		{
			const auto empty = JSON::fromString(R"({"type":"object","properties":{},"additionalProperties":false})");
			const auto edit = JSON::fromString(R"({
				"type":"object","properties":{"control":{"type":"string"},"value":{"type":"integer"}},
				"required":["control","value"],"additionalProperties":false
			})");
			auto check = [&test](Result r) { test.expect(r.wasOk(), r.getErrorMessage()); };
			check(server.tools.add("list_controls", "List controls", empty, {},
				[this](const mcp::Context&, const var&, var& out)
				{
					++reads;
					out = JSON::fromString(R"({"names":["reverb","gain"]})");
					return Result::ok();
				}, { true }));
			check(server.tools.add("read_mix", "Read mix", empty, {},
				[this](const mcp::Context&, const var&, var& out)
				{
					++reads;
					out = controls;
					return Result::ok();
				}, { true }));

			auto write = [this](const mcp::Context&, const var& args, var& out)
			{
				++writes;
				if (failWrite)
					return Result::fail("Edit refused");

				controls.getDynamicObject()->setProperty(Identifier(args["control"].toString()), args["value"]);
				out = controls;
				return Result::ok();
			};
			check(server.tools.add("set_value", "Set value", edit, {}, write, { false, mcp::Confirmation::Never }));
			check(server.tools.add("custom_edit", "Custom edit", edit, {}, write, { false }));
		}
	};

	static Message calls(std::initializer_list<ToolCall> batch)
	{
		Message m;
		m.calls = batch;
		return m;
	}

	static Message text(const String& answer)
	{
		Message m;
		m.text = answer;
		return m;
	}

	static ToolCall edit(const String& name = "set_value", const String& id = "edit")
	{
		return { id, name, JSON::fromString(R"({"control":"reverb","value":45})") };
	}

	void runTest() override
	{
		const ToolCall list { "list", "list_controls", JSON::fromString("{}") };
		const ToolCall read { "mix", "read_mix", JSON::fromString("{}") };
		const auto proposal = calls({ edit("custom_edit") });

		/** Setup: Two local reads and an unconfirmed value change.
		 *  Scenario: Inspect the instrument, raise reverb, then ask a new question.
		 *  Expected: Correlated structured results, one edit, no cross-prompt history.
		 */
		beginTest("Make the reverb louder");
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { calls({ list, read }), calls({ edit() }), text("Fresh answer") };
			Agent agent(client, instrument.server, {});
			const auto result = agent.perform("make the reverb louder");
			expect(result.state == State::Completed);
			expectEquals(result.iterations, 2);
			expectEquals(result.calls, 3);
			expectEquals(instrument.reads, 2);
			expectEquals(instrument.writes, 1);
			expectEquals((int)instrument.controls["reverb"], 45);
			expectEquals((int)instrument.controls["gain"], 73);
			expect(JSON::fromString(client.toolText(1, "list"))["names"].isArray());
			expectEquals((int)JSON::fromString(client.toolText(1, "mix"))["reverb"], 20);
			expect(!client.catalogs.empty() && client.catalogs.front().size() == 4);
			const auto fresh = agent.perform("Another question");
			expect(fresh.state == State::Completed && fresh.message == "Fresh answer");
			expect(client.histories.size() == 3);
			if (client.histories.size() == 3)
			{
				int users = 0;
				for (const auto& m : client.histories.back())
				{
					if (m.role == Role::User)
					{
						++users;
						expect(m.text == "Another question");
					}
					else
						expect(m.role == Role::System);
				}
				expectEquals(users, 1);
			}
		}

		/** Setup: Invalid batches, unknown names and invalid arguments followed by a correction.
		 *  Scenario: Submit model calls that cannot be executed as proposed.
		 *  Expected: Reject before dispatch; only a corrected standalone edit can run.
		 */
		beginTest("No mixed batches, multiple writes or unregistered tools");
		for (auto invalid : { calls({ read, edit() }), calls({ edit(), edit("set_value", "second") }),
		                      calls({ { "unknown", "external_tool", JSON::fromString("{}") } }) })
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { invalid, text("Cannot do that") };
			Agent agent(client, instrument.server, {});
			const auto outcome = agent.perform("Invalid request");
			expect(outcome.state == State::Failed || (outcome.state == State::Completed
				&& outcome.message == "Cannot do that" && client.toolText(1, invalid.calls.front().id).isNotEmpty()));
			expectEquals(instrument.reads, 0);
			expectEquals(instrument.writes, 0);
		}

		beginTest("Malformed replies cannot dispatch tools");
		for (auto malformed : { Message{}, calls({ read, read }), calls({ edit("set_value", "") }) })
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { malformed };
			Agent agent(client, instrument.server, {});
			expect(agent.perform("Malformed request").state == State::Failed);
			expect(client.histories.size() == 1);
			expectEquals(instrument.reads + instrument.writes, 0);
		}

		beginTest("Correct invalid arguments before dispatch");
		{
			Instrument instrument(*this);
			ReplayClient client;
			auto invalid = edit("set_value", "bad");
			invalid.arguments.getDynamicObject()->setProperty("value", "louder");
			client.replies = { calls({ invalid }), calls({ edit() }) };
			Agent agent(client, instrument.server, {});
			expect(agent.perform("Raise reverb").state == State::Completed);
			expect(client.toolText(1, "bad").isNotEmpty());
			expectEquals(instrument.writes, 1);
			expectEquals((int)instrument.controls["reverb"], 45);
		}

		/** Setup: A custom mutation uses default confirmation on a shared server.
		 *  Scenario: Modify the displayed copy, reject, or commit a competing change.
		 *  Expected: Only the frozen current operation can be approved, exactly once.
		 */
		beginTest("Approval consumes the frozen proposal");
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { proposal };
			Agent agent(client, instrument.server, {});
			auto pending = agent.perform("Custom edit");
			expect(pending.state == State::AwaitingConfirmation);
			expectEquals(instrument.writes, 0);
			expect(pending.proposal.name == "custom_edit" && (int)pending.proposal.arguments["value"] == 45);
			if (auto* args = pending.proposal.arguments.getDynamicObject())
				args->setProperty("value", 99);
			expect(agent.confirm(true).state == State::Completed);
			expect(agent.confirm(true).state == State::Failed);
			expectEquals(instrument.writes, 1);
			expectEquals((int)instrument.controls["reverb"], 45);
			expect(client.histories.size() == 1);
		}

		beginTest("Rejection ends the prompt");
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { proposal };
			Agent agent(client, instrument.server, {});
			expect(agent.perform("Custom edit").state == State::AwaitingConfirmation);
			expect(agent.confirm(false).state == State::Rejected);
			expect(agent.confirm(true).state == State::Failed);
			expectEquals(instrument.writes, 0);
		}

		beginTest("Expired or cancelled approval never dispatches");
		for (bool cancel : { false, true })
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { proposal };
			Agent::Config config;
			if (!cancel)
				config.confirmationMs = 0;
			Agent agent(client, instrument.server, config);
			expect(agent.perform("Custom edit").state == State::AwaitingConfirmation);
			if (cancel)
				agent.cancel();
			expect(agent.confirm(true).state == State::Failed);
			expectEquals(instrument.writes, 0);
		}

		beginTest("Another successful write invalidates approval");
		{
			Instrument instrument(*this);
			ReplayClient client, other;
			client.replies = { proposal };
			other.replies = { calls({ edit() }) };
			Agent agent(client, instrument.server, {}), writer(other, instrument.server, {});
			expect(agent.perform("Custom edit").state == State::AwaitingConfirmation);
			expect(writer.perform("Change mix").state == State::Completed);
			expect(agent.confirm(true).state == State::Failed);
			expectEquals(instrument.writes, 1);
		}

		/** Setup: A write callback can fail or succeed with a follow-up summary.
		 *  Scenario: Replay a retry after failure or summarize a successful write.
		 *  Expected: No retry after dispatch and no tools offered for summarization.
		 */
		beginTest("Dispatch failure is terminal");
		{
			Instrument instrument(*this);
			instrument.failWrite = true;
			ReplayClient client;
			client.replies = { calls({ edit() }), calls({ edit() }) };
			Agent agent(client, instrument.server, {});
			expect(agent.perform("Raise reverb").state == State::Failed);
			expectEquals(instrument.writes, 1);
			expect(client.histories.size() == 1);
		}

		beginTest("Summarization cannot issue another write");
		for (bool retry : { false, true })
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { calls({ edit() }), retry ? calls({ edit() }) : text("Reverb raised") };
			Agent::Config config;
			config.summarize = true;
			Agent agent(client, instrument.server, config);
			const auto result = agent.perform("Raise reverb");
			if (!retry)
				expect(result.state == State::Completed && result.message == "Reverb raised");
			expect(client.catalogs.size() == 2 && client.catalogs.back().isEmpty());
			expect(client.toolText(1, "edit").isNotEmpty());
			expectEquals(instrument.writes, 1);
		}

		/** Setup: Constrain iterations, calls, elapsed time or cancel during inference.
		 *  Scenario: The replay tries to write beyond the limit.
		 *  Expected: Failure without dispatching the write.
		 */
		beginTest("Inference and tool budgets");
		for (bool iterations : { false, true })
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { calls({ read }), calls({ edit() }) };
			Agent::Config config;
			if (iterations)
				config.maxIterations = 1;
			else
				config.maxToolCalls = 1;
			Agent agent(client, instrument.server, config);
			expect(agent.perform("Inspect and edit").state == State::Failed);
			expectEquals(instrument.reads, 1);
			expectEquals(instrument.writes, 0);
			if (iterations)
				expect(client.histories.size() == 1);
		}

		beginTest("Cancellation and timeout");
		for (bool cancel : { false, true })
		{
			Instrument instrument(*this);
			ReplayClient client;
			client.replies = { calls({ edit() }) };
			Agent::Config config;
			if (!cancel)
				config.timeoutMs = 20;
			Agent agent(client, instrument.server, config);
			client.duringInference = [&agent, cancel]()
			{
				if (cancel)
					agent.cancel();
				else
					Thread::sleep(30);
			};
			expect(agent.perform("Raise reverb").state == State::Failed);
			expect(client.histories.size() == 1);
			expectEquals(instrument.writes, 0);
		}
	}
};

static EmbeddedAgentTests embeddedAgentTests;
}
}
