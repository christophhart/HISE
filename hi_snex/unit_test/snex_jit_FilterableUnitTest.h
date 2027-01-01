#pragma once

#if HI_RUN_UNIT_TESTS
namespace snex
{
namespace jit
{
class FilterableUnitTest : public juce::UnitTest
{
public:
	FilterableUnitTest(const juce::String& name, const juce::String& category) : UnitTest(name, category) {}

	static void setTestFilter(const juce::String& name) { isolatedTestName = name; }
	static bool hasTestFilter() { return isolatedTestName.isNotEmpty(); }

	void setOptimizations(const StringArray& o)
	{
		optimizations = o;
	}

	static bool isSoloTest() { return isolatedTestName.isNotEmpty(); }

	bool shouldRunTest(const juce::String& testName)
	{
		currentTestName = testName;

		if (isolatedTestName.isEmpty())
		{
			beginTest(testName);
			return true;
		}

		auto cliName = testName.toLowerCase().replaceCharacters(" _", "--");
		auto filter = isolatedTestName.toLowerCase().replaceCharacters(" _", "--");

		if (cliName.contains(filter) || testName == isolatedTestName)
		{
			beginTest(testName);
			return true;
		}

		return false;
	}

	UriLocation createBaseLocation() const
	{
		UriLocation bl;
		bl.processorId = UnitTest::getName();
		bl.uri = currentTestName.toLowerCase().replaceCharacters(" _", "--");
		return bl;
	}

protected:

	static const juce::String& getTestFilter() { return isolatedTestName; }
	StringArray optimizations;

private:
	static juce::String isolatedTestName;
	String currentTestName;
};
}
}
#endif
