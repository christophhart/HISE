#include <JuceHeader.h>
#include <iostream>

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

int main()
{
	std::cout << "mcp_playground: " << juce::SystemStats::getOperatingSystemName() << ", "
	          << juce::SystemStats::getJUCEVersion() << ", HI_RUN_UNIT_TESTS=" << HI_RUN_UNIT_TESTS << std::endl;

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

	const bool ok = validatorOk && schemaOk;
	std::cout << (ok ? "PASS" : "FAIL") << std::endl;
	return ok ? 0 : 1;
}
