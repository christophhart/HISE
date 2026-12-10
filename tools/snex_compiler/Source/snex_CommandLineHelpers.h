/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace snex {

std::unique_ptr<SnexCallableObjectBase::Factory> SnexCallableObjectBase::Holder::getSnexCallableObjectFactory()
{
	return {};
}

}

namespace snex {
namespace cli {
using namespace juce;
using namespace hise;

/** A base class for objects that connect to a logger and perform a task. */
struct ProcessorBase
{
	ProcessorBase(UriErrorLogger& logger_, const UriLocation& fileUri_);;

	void logMessage(const String& m);
	void logError(const String& m);

	virtual String getMessagePrefix() const = 0;

protected:

	UriError::SourceType currentState;
	UriErrorLogger& logger;
	const UriLocation fileUri;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProcessorBase);
};

/** A simulator that periodically calls a callback with a buffer. */
struct AudioCallbackSimulator : public ProcessorBase,
								public ReferenceCountedObject
{
	using Ptr = ReferenceCountedObjectPtr<AudioCallbackSimulator>;
	
	AudioCallbackSimulator(UriErrorLogger& logger_, const UriLocation& fileUri_, const AudioSampleBuffer& testSignal_, const var& eventData_, double sampleRate_);
	String getMessagePrefix() const override { return "audio-process"; }

	PrepareSpecs getPrepareSpecs(int maxBlockSize) const; 
	void forEachBlock(int requestedSize, const std::function<void(ProcessDataDyn&)>& audioCallback);;

	void writeOutputSignal(const File& outputFile, bool jsonOutput, double overSampleFactor);

	void setEnableProfiling(bool shouldBeEnabled)
	{
		enableProfiling = shouldBeEnabled;
	}

private:

	ProcessDataDyn getNextBlock(int requestedBlockSize);
	void bumpChannelPointers(int processedBlockSize);

	struct ScopedProfiler
	{
		ScopedProfiler(bool enabled, int blockSize, double sampleRate, std::vector<double>& runs_);
		~ScopedProfiler();

		const double start;
		const double blockDuration;
		std::vector<double>& runs;
	};

	PolyHandler polyHandler;
	int blockSize = 0;


	float* channelPtrs[NUM_MAX_CHANNELS];
	int processPosition = 0;

	AudioSampleBuffer testSignal;
	const double sampleRate;
	var eventData;

	std::vector<double> profileRuns;
	bool enableProfiling = true;
};

struct MetadataProviderBase
{
	virtual ~MetadataProviderBase() = default;

	virtual int getNumChannels() const = 0;
	virtual SnexCallableObjectBase::RuntimeCallableList getCallables() const = 0;
};

struct ExportedMetadataProvider: public MetadataProviderBase
{
	ExportedMetadataProvider(int numChannels_);

	int getNumChannels() const { return numChannels; }

	SnexCallableObjectBase::RuntimeCallableList getCallables() const override { return callables;  }

	Result r;
	SnexCallableObjectBase::RuntimeCallableList callables;
	const int numChannels;
};

/** A simulator for runtime callables using the stock juce::JavascriptEngine.

It compiles a Javascript file and looks for a Functions JSON object with this
envelope:

```js
var RuntimeCallables = {
	Engine: {
	  getUptime: {
		 signature: "double()",
		 callback: function() { return Math.random(); },
		 realtimeSafe: false // optional, defaults to true
	  },
	},
	MyButton: {
	  setValue: {
		 signature: "void(double)",
		 callback: function(value) { Console.print(value); }
	}
};

var TestSignal = {
	sampleRate: 44100.0,
	data = [[][]];
	file = "../sine.wav" // optional, relative to this file
};

for(i = 0; i < 44100; i++)
{
	data[0][i] = Math.sin(i * 0.02);
	data[1][i] = Math.random();
}

```

then exposes these as runtime callables to the run / process function.
*/
struct StockJavascriptRuntimeCallable : public ProcessorBase,
										public MetadataProviderBase
{
	static constexpr int ApiVersion = 2;

	StockJavascriptRuntimeCallable(const UriLocation& fileUri_, UriErrorLogger& logger_);
	~StockJavascriptRuntimeCallable() {
		logTestReport();
	}

	AudioCallbackSimulator::Ptr createAudioCallbackSimulator();

	String getMessagePrefix() const;;

	void registerInbuiltFunctions();

	void parseTestData();
	void parseRuntimeCallables();

	var call(const Identifier& className, const Identifier& methodName, const var::NativeFunctionArgs& a);

	int getNumChannels() const override
	{ 
		auto nc = testSignal.getNumChannels(); 

		if (nc == 0)
			return 2;

		return nc;
	}

	SnexCallableObjectBase::RuntimeCallableList getCallables() const override
	{
		SnexCallableObjectBase::RuntimeCallableList all;

		all.insert(all.end(), internals.begin(), internals.end());
		all.insert(all.end(), callables.begin(), callables.end());
		return all;
	}

	void setInterpreter(snex::interpreter::Engine* e)
	{
		currentEngine = e;
	}

	void setTestNamesFromEnum(std::map<int, String>&& names)
	{
		testNamesFromEnum = std::move(names);
	}

	void logTestReport()
	{
		if (testCounter > 0)
		{
			String msg;
			msg << "Test summary: ";
			msg << String(testCounter - failedTests) << " tests passed. ";
			msg << String(failedTests) << " tests failed";

			if (failedTests > 0)
				logError(msg);
			else
				logMessage(msg);
		}
	}

private:

	static String getTestValue(double numericValue)
	{
		if (hmath::fmod(numericValue, 1.0) == 0.0)
			return String(roundToInt(numericValue));
		else
			return Types::Helpers::getCppValueString(numericValue, Types::ID::Double);
	}

	void logTestSucess()
	{
		testCounter++;
	}

	int failedTests = 0;
	int testCounter = 0;

	void logTestFail(int testIndex, const String& message)
	{
		testCounter++;
		failedTests++;

		String msg;
		msg << "test failed: ";

		if (isPositiveAndBelow(testIndex, this->testNames.size()))
			msg << testNames[testIndex] << " - ";
		else if (testNamesFromEnum.find(testIndex) != testNamesFromEnum.end())
			msg << testNamesFromEnum.at(testIndex) << " - ";
		else
			msg << "#" << String(testIndex) << " - ";

		msg << message;

		auto ue = UriError::fail(msg);

		if (currentEngine != nullptr)
			ue.fillLocation(currentEngine->getDebugLocation());

		logger.logUriError(UriError::SourceType::Runtime, ue);
	}

	StringArray testNames;
	std::map<int, String> testNamesFromEnum;

	WeakReference<snex::interpreter::Engine> currentEngine;

	var::NativeFunction getUptime;

	AudioCallbackSimulator::Ptr currentSimulator;

	double sampleRate = 0.0;
	AudioSampleBuffer testSignal;

	JavascriptEngine engine;
	SnexCallableObjectBase::RuntimeCallableList internals;
	SnexCallableObjectBase::RuntimeCallableList callables;
};

struct CommandLineSession : public ProcessorBase
{
	CommandLineSession(UriErrorLogger& logger_, UriLocation& fileUri_, const String& backend, const StringArray& optimizations):
	  ProcessorBase(logger_, fileUri_),
	  holder(dynamic_cast<SnexCallableObjectBase::Holder*>(&logger)),
	  forcedBackend(Identifier("jit")),
	  sm(optimizations)
	{
		jassert(holder != nullptr);
		sm.registerFrontendBackend(*holder);
		sm.registerCompilerBackends();

		currentState = UriError::Include;

		if (backend.isNotEmpty())
		{
			auto bToUse = backend == "debug" ? "interpreter" : backend;

			auto ok = sm.setForceBackend(Identifier(bToUse));

			if (ok)
				forcedBackend = Identifier(bToUse);

			if (!ok)
			{
				logError("Can't resolve backend " + bToUse);
				return;
			}
		}
	}

	bool compile(MetadataProviderBase& metadata)
	{
		auto code = logger.getUriContent(fileUri.uri);

		if (!code.first)
		{
			logError("Can't load file " + fileUri.uri);
			return false;
		}

		SnexCallableObjectBase::CreateData cd;
		cd.owner = holder;
		cd.rootDirectory = File::getCurrentWorkingDirectory();
		cd.instanceId = "cli";
		cd.uri = fileUri.uri;
		
		currentState = UriError::SourceType::Compilation;
		
		sm.rebuild();

		auto callables = metadata.getCallables();

		sm.setRuntimeCallables(callables);
		auto ok = sm.addSourceToCompile({ "cli", fileUri }, code.second, metadata.getNumChannels());

		auto collection = sm.createForAllBackends(cd, true);
		selectedBackend = collection[forcedBackend];

		for (auto e : sm.getErrorForBackend(forcedBackend))
		{
			e.errorMessage = getMessagePrefix() + ": " + e.errorMessage;
			logger.logUriError(UriError::SourceType::Compilation, e);
		}

		return selectedBackend != nullptr;
	}

	String getMessagePrefix() const override { return "compiler"; }

	SnexCallableObjectBase::Holder* holder;
	Identifier forcedBackend;
	snex::SnexMetaFactory sm;
	
	SnexCallableObjectBase::Ptr selectedBackend;
};

} // namespace cli
} // namespace snex