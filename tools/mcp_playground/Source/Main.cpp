#include <JuceHeader.h>
#include <iostream>
#if HISE_INCLUDE_MCP_CORE
#include "SynthHelp.h"
#include "Sequencer.h"
#endif

#if HISE_INCLUDE_MCP_SERVER
#include "PlaygroundTools.h"
#include <mutex>
#endif
#if HISE_INCLUDE_EMBEDDED_AGENT
#include "AgentPlayground.cpp"
#endif

namespace
{
using namespace juce;

#if HISE_INCLUDE_MCP_SERVER
void reportMount(const String& line)
{
	static std::mutex outputLock;
	const std::lock_guard<std::mutex> lock(outputLock);
	std::cout << line << std::endl;
}

struct DummyMount
{
	DummyMount(const String& company, const String& plugin, int port, int timeout)
		: mount(tools, company, plugin, port, timeout, synthHelp()) {}

	Result registerTool(const String& plugin)
	{
		const auto input = JSON::fromString(R"({
			"type":"object","properties":{"milliseconds":{"type":"integer","minimum":0,"maximum":60000}},
			"additionalProperties":false
		})");
		const auto output = JSON::fromString(R"({
			"type":"object","properties":{"plugin":{"type":"string"},"instanceId":{"type":"string"}},
			"required":["plugin","instanceId"],"additionalProperties":false
		})");
		auto read = [this, plugin](const hise::mcp::Context& context, const var& args, var& data)
		{
			const auto milliseconds = (int)args.getProperty("milliseconds", 0);
			const auto id = mount.id();
			if (milliseconds > 0)
			{
				reportMount("Wait entered: " + id + " " + String(milliseconds));
				if (context.wait(milliseconds))
					return Result::fail("Wait cancelled or deadline exceeded");
			}

			data = new DynamicObject();
			data.getDynamicObject()->setProperty("plugin", plugin);
			data.getDynamicObject()->setProperty("instanceId", id);
			return Result::ok();
		};
		return tools.add("get_plugin_info", "Read the mounted plugin identity.", input, output, read, { true });
	}

	void arm(int index, const String& preferred)
	{
		mount.arm(preferred);
		report(index);
	}

	void report(int index)
	{
		var state(new DynamicObject());
		auto* object = state.getDynamicObject();
		object->setProperty("index", index);
		object->setProperty("instanceId", mount.id());
		object->setProperty("name", mount.name());
		object->setProperty("port", mount.port());
		object->setProperty("error", mount.error());
		reportMount("Mount: " + JSON::toString(state, true));
	}

	hise::mcp::Registry tools;
	hise::mcp::Instance mount;
};

int runMounts(int argc, char** argv)
{
	auto usage = []
	{
		std::cerr << "Usage: mcp_playground --mount COMPANY PLUGIN [--count N] [--name NAME] "
		             "[--port PORT] [--timeout MS] [--standby]" << std::endl;
		return 1;
	};
	if (argc < 4)
		return usage();

	int count = 1, port = 0, timeout = 30000;
	bool standby = false;
	String preferred;
	for (int i = 4; i < argc; ++i)
	{
		const String key(argv[i]);
		if (key == "--standby")
		{
			standby = true;
			continue;
		}
		if (++i == argc)
			return usage();
		const String value(argv[i]);
		if (key == "--name")
			preferred = value;
		else if (value.isEmpty() || value.length() > 8 || !value.containsOnly("0123456789"))
			return usage();
		else if (key == "--count")
			count = value.getIntValue();
		else if (key == "--port")
			port = value.getIntValue();
		else if (key == "--timeout")
			timeout = value.getIntValue();
		else
			return usage();
	}
	if (count < 1 || count > 64 || port > 65535 || timeout == 0)
		return usage();

	OwnedArray<DummyMount> mounts;
	for (int i = 0; i < count; ++i)
	{
		auto* dummy = mounts.add(new DummyMount(argv[2], argv[3], port, timeout));
		if (auto r = dummy->registerTool(argv[3]); r.failed())
		{
			std::cerr << r.getErrorMessage() << std::endl;
			return 1;
		}
		if (!standby)
			dummy->arm(i, preferred);
	}

	reportMount("Ready");
	std::string line;
	while (std::getline(std::cin, line))
	{
		const auto command = String(line).trim();
		if (command == "stop")
			break;
		const auto op = command.upToFirstOccurrenceOf(" ", false, false);
		const auto arg = command.fromFirstOccurrenceOf(" ", false, false).trim();
		const auto index = arg.getIntValue();
		if (arg.isNotEmpty() && (arg.length() > 2 || !arg.containsOnly("0123456789")))
			return usage();
		if (!isPositiveAndBelow(index, count))
			return usage();
		if (op == "arm")
			mounts[index]->arm(index, preferred);
		else if (op == "status")
			mounts[index]->report(index);
		else if (op == "disarm")
		{
			mounts[index]->mount.disarm();
			reportMount("Disarmed: " + String(index));
		}
		else
			return usage();
	}
	return 0;
}
#endif

#if HI_RUN_UNIT_TESTS
struct ConsoleRunner final : UnitTestRunner
{
	void logMessage(const String& message) override
	{
		std::cout << message << std::endl;
	}
};
#endif

bool checkSuite(const String& name)
{
	Array<UnitTest*> matches;

	for (auto* test : UnitTest::getAllTests())
		if (test->getName() == name)
			matches.add(test);

	std::cout << name << ": registrations=" << matches.size() << std::endl;

#if HI_RUN_UNIT_TESTS
	if (matches.size() != 1)
		return false;

	ConsoleRunner runner;
	runner.setAssertOnFailure(false);
	runner.runTests(matches);

	int passes = 0;
	int failures = 0;

	for (int i = 0; i < runner.getNumResults(); ++i)
	{
		auto* result = runner.getResult(i);
		passes += result->passes;
		failures += result->failures;
	}

	std::cout << name << ": sections=" << runner.getNumResults() << " passes=" << passes
	          << " failures=" << failures << std::endl;
	return passes > 0 && failures == 0;
#else
	return matches.isEmpty();
#endif
}
}

int main(int argc, char** argv)
{
	std::cout << "mcp_playground: " << juce::SystemStats::getOperatingSystemName() << ", "
	          << juce::SystemStats::getJUCEVersion() << ", HI_RUN_UNIT_TESTS=" << HI_RUN_UNIT_TESTS << std::endl;

	std::cout << "Features: server=" << HISE_INCLUDE_MCP_SERVER
	          << " agent=" << HISE_INCLUDE_EMBEDDED_AGENT << std::endl;
#if HISE_INCLUDE_MCP_SERVER
	if (argc > 1 && juce::String(argv[1]) == "--mount")
		return runMounts(argc, argv);
#endif
#if HISE_INCLUDE_EMBEDDED_AGENT
	if (argc > 1 && juce::String(argv[1]) != "--serve")
		return runAgentPlayground(argc, argv);
#endif

#if HISE_INCLUDE_MCP_SERVER
	hise::mcp::Server server(30000, synthHelp());
	if (auto r = PlaygroundSequencer::add(server.tools); r.failed())
	{
		std::cerr << r.getErrorMessage() << std::endl;
		return 1;
	}
	if (auto r = registerPlaygroundTools(server.tools); r.failed())
	{
		std::cerr << r.getErrorMessage() << std::endl;
		return 1;
	}

	if (argc > 1)
	{
		const String port = argc == 4 ? argv[3] : "8989";
		if (String(argv[1]) != "--serve" || (argc != 2 && (argc != 4 || String(argv[2]) != "--port"))
		    || port.isEmpty() || port.length() > 5 || !port.containsOnly("0123456789"))
		{
			std::cerr << "Usage: mcp_playground --serve [--port 0..65535]" << std::endl;
			return 1;
		}
		hise::mcp::HttpTransport http(server);
		const auto bound = http.start(port.getIntValue());
		if (bound <= 0)
		{
			std::cerr << "Cannot start loopback listener" << std::endl;
			return 1;
		}
		std::cout << "Listening: http://127.0.0.1:" << bound << "/mcp" << std::endl;
		std::cin.get();
		return 0;
	}
	// The in-process path shares protocol handling but needs neither HTTP headers nor a listener.
	const auto listing = server.handleRequest(R"({"jsonrpc":"2.0","id":"local","method":"tools/list",
		"params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28",
		"io.modelcontextprotocol/clientCapabilities":{}}}})");
	if (!listing.modern || listing.body["result"]["tools"].size() != 5)
		return 1;

#if HI_RUN_UNIT_TESTS
	hise::mcp::Server shortDeadline(50);
	if (registerPlaygroundTools(shortDeadline.tools).failed())
		return 1;
	const auto blocked = shortDeadline.handleRequest(R"({"jsonrpc":"2.0","id":1,"method":"tools/call",
		"params":{"name":"wait","arguments":{"milliseconds":1000}}})");
	if (!(bool)blocked.body["result"]["isError"]
	    || !blocked.body["result"]["content"][0]["text"].toString().contains("deadline"))
		return 1;

	const auto cancelled = server.handleRequest(R"({"jsonrpc":"2.0","id":1,"method":"tools/call",
		"params":{"name":"counter"}})", {}, [] { return true; });
	if (!cancelled.body.hasProperty("error"))
		return 1;
#endif
#else
	if (argc > 1)
		return 1;
#endif

	const bool validatorOk = checkSuite("JSON Validator tests");
	const bool schemaOk = checkSuite("JSON Schema tests");

#if !HI_RUN_UNIT_TESTS
	// Exercise the public module header and linked implementation without the test translation units.
	hise::ValidatedJSON schema(nullptr);
	const auto result = hise::ValidatedJSON::Schema::importSchema(schema, "probe",
		juce::JSON::fromString(R"({"type":"object","properties":{},"additionalProperties":false})"));

	if (result.failed())
	{
		std::cerr << result.getErrorMessage() << std::endl;
		return 1;
	}
#endif

	bool ok = validatorOk && schemaOk;
#if HISE_INCLUDE_EMBEDDED_AGENT
	ok = checkSuite("Embedded Agent tests") && ok;
#endif
	std::cout << (ok ? "PASS" : "FAIL") << std::endl;
	return ok ? 0 : 1;
}
