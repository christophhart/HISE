#include <JuceHeader.h>
#include <iostream>

#if HISE_INCLUDE_MCP_SERVER
#include "PlaygroundTools.h"
#endif
#if HISE_INCLUDE_EMBEDDED_AGENT
#include "AgentPlayground.cpp"
#endif

namespace
{
using namespace juce;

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
#if HISE_INCLUDE_EMBEDDED_AGENT
	if (argc > 1 && juce::String(argv[1]) != "--serve")
		return runAgentPlayground(argc, argv);
#endif

#if HISE_INCLUDE_MCP_SERVER
	hise::mcp::Server server;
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
	if (!listing.modern || listing.body["result"]["tools"].size() != 4)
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
