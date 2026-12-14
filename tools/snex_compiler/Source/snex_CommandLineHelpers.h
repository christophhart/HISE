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
	struct ParameterEvent
	{
		int16 parameterIndex = -1;
		int timestamp = 0;
		double value = 0;
	};

	struct Event
	{
		Event() :
		  parameter(ParameterEvent()),
		  hiseEvent(HiseEvent())
		{}

		explicit Event(ParameterEvent p) :
		  parameter(p),
		  hiseEvent(HiseEvent())
		{};

		explicit Event(HiseEvent e) :
		  parameter(ParameterEvent()),
		  hiseEvent(e)
		{}

		static var createMetadata();

		static Array<Event> fromJSON(const var& list);

		ParameterEvent parameter;
		HiseEvent hiseEvent;

		bool isParameterEvent() const { return this->parameter.parameterIndex != -1;}
		int getTimestamp() const { return isParameterEvent() ? this->parameter.timestamp : this->hiseEvent.getTimeStamp(); }
	};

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

	void setEvents(const Array<Event>& eventList)
	{
		events = eventList;
	}

	void setEventFunction(const std::function<void(Event)>& f)
	{
		eventFunction = f;
	}

	void setPolyHandler(PolyHandler* p)
	{
		polyHandler = p;
	}

private:

	std::function<void(const Event&)> eventFunction;
	Array<Event> events;

	Range<int> getEventsInTimestampRange(Range<int> timestampRange) const
	{
		auto min = events.size() + 1;
		int max = -1;

		for (int i = 0; i < events.size(); i++)
		{
			auto ts = events[i].getTimestamp();

			if (timestampRange.contains(ts))
			{
				min = jmin(i, min);
				max = jmax(i, max);
			}
		}

		if (max >= min)
			return { min, max + 1 };
		else
			return {};
	}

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

	PolyHandler* polyHandler = nullptr;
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

	virtual Result getLastCompileResult() const = 0;
};

struct ExportedMetadataProvider: public MetadataProviderBase
{
	ExportedMetadataProvider(int numChannels_);

	int getNumChannels() const { return numChannels; }

	Result getLastCompileResult() const override { return r; }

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

	void setIsPolyphonic(bool shouldBePolyphonic)
	{
		polyphonic = shouldBePolyphonic;
	}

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

	Result getLastCompileResult() const override { return lastResult; }

private:

	Array<var> metadataScheme;

	Result lastResult;
	Array<AudioCallbackSimulator::Event> eventList;

	bool polyphonic = false;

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

struct CommandLineSession : public ProcessorBase,
							public UriErrorLogger::Listener
{
	CommandLineSession(UriErrorLogger& logger_, const UriLocation& fileUri, SnexCallableObjectBase::Ptr backend);
	~CommandLineSession();

	bool compile(MetadataProviderBase& metadata);

	void onError(const UriError& e, int numOccurrences) override
	{
		auto copy = e;
		copy.processorId = logger.getUriProcessorId();
		auto s = e.sourceType;
		copy.sourceType = UriError::SourceType::None;
		logger.logUriError(s, copy);
	}

	void onClear(UriError::SourceType s) override {};

	String getMessagePrefix() const override { return "compiler"; }

	SnexCallableObjectBase::Holder* holder;
	SnexCallableObjectBase::Ptr selectedBackend;
};


struct CommandLineCodeBuilder: public ProcessorBase
{
	using CallbackId = SnexCallableObjectBase::FunctionCollection::CallbackSlot;

	CommandLineCodeBuilder(UriErrorLogger& logger, const UriLocation::WithExpression& url_) :
		ProcessorBase(logger, url_.second),
		url(url_),
		builder(cppgen::Base::OutputType::AddTabs)
	{
		jassert(Types::Helpers::getValidCppVariableName(url.first) == url.first);
	}

	String getMessagePrefix() const
	{
		return "codegen";
	}

	void addParameter(const String& id, const String& code)
	{
		jassert(!flushed);
		scriptnode::parameter::pod data;
		data.setId(id);
		data.index = parameters.size();
		data.ok = true;
		parameters.push_back({ data, code });
	}

	void addInitCode(const String& initCode)
	{
		jassert(!flushed);
		initCodeLines.add(initCode);
	}

	void setBody(CallbackId id, const String& code)
	{
		jassert(!flushed);
		functionBodies[id] = code;
	}

	void setDisableBody(CallbackId id)
	{
		jassert(!flushed);
		functionBodies[id] = "omit";
	}

	void setWrapNodeTemplate(bool shouldWrap)
	{
		wrapNodeTemplate = shouldWrap;
	}

	SnexCallableObjectBase::CreateData makeCreateData()
	{
		SnexCallableObjectBase::CreateData cd;
		cd.context = wrapNodeTemplate ?
			SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode :
			SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;

		cd.url = url;

		for (auto p : parameters)
			cd.parameters.push_back(p.first);

		return cd;
	}

	std::unique_ptr<SnexSession::CodeProvider> makeCodeProvider()
	{
		flush();
		auto code = builder.toString();

		std::unique_ptr<SnexSession::CodeProvider> cp;
		cp.reset(new SnexSession::RawStringProvider(code, url.second.uri, url.first));
		return std::move(cp);
	}

private:

	std::map<CallbackId, String> comments;
	bool wrapNodeTemplate = false;

	void addCode(CallbackId id, const String& code)
	{
		auto lineSplit = code.replace("; ", ";\n");

		if (id == CallbackId::handleModulation && lineSplit.isEmpty())
			lineSplit = "return 0;";

		std::map<CallbackId, std::pair<String, String>> wildcards;

		wildcards[CallbackId::prepare] = { "$p0", "ps" };
		wildcards[CallbackId::process1] = { "$p0", "pd" };
		wildcards[CallbackId::process2] = { "$p0", "pd" };
		wildcards[CallbackId::processDyn] = { "$p0", "pd" };
		wildcards[CallbackId::processFrame1] = { "$p0", "fd" };
		wildcards[CallbackId::processFrame2] = { "$p0", "fd" };
		wildcards[CallbackId::processFrameDyn] = { "$p0", "fd" };
		wildcards[CallbackId::handleHiseEvent] = { "$p0", "e" };
		wildcards[CallbackId::handleModulation] = { "$p0", "value" };
		wildcards[CallbackId::setExternalData] = { "$p0", "ed" };

		// use for parameters:
		wildcards[CallbackId::unknown] = { "$p0", "newValue" };

		if (wildcards.find(id) != wildcards.end())
			lineSplit = lineSplit.replace(wildcards.at(id).first, wildcards.at(id).second);

		auto lines = StringArray::fromLines(lineSplit);

		for (auto l : lines)
			builder.addWithSemicolon(l);
	}

	void flush()
	{
		if (flushed)
			return;

		if (wrapNodeTemplate)
		{
			builder.addComment("Polyphonic class template", cppgen::Base::CommentType::FillTo80);
			String classDefinition;
			classDefinition << "template <int NV> struct " << url.first;
			builder << classDefinition;
			builder << "{";
		}

		builder.addComment("Static node properties", cppgen::Base::CommentType::FillTo80Light);
		
		for (const auto& l : initCodeLines)
			builder.addWithSemicolon(l);

		builder.addEmptyLine();
		builder.addComment("Callback definitions", cppgen::Base::CommentType::FillTo80Light);

		for (int i = 1; i < (int)CallbackId::numCallbacks; i++)
		{
			auto id = (CallbackId)i;

			if (functionBodies[id] == "omit")
				continue;

			builder << getPrototype(id);
			cppgen::StatementBlock sb(builder, true);
			addCode(id, functionBodies[id]);
			builder.addEmptyLine();
		}

		if (!parameters.empty())
		{
			builder.addEmptyLine();

			builder.addComment("Parameter callback", cppgen::Base::CommentType::FillTo80Light);

			if (wrapNodeTemplate)
			{
				String sig = "template <int P> void setParameter(double newValue)";
				builder << sig;

				cppgen::StatementBlock sb(builder, true);
				for (int i = 0; i < parameters.size(); i++)
				{
					String cond;
					cond << "if (P == " << String(i) << ") // " << parameters[i].first.getId();
					builder << cond;
					cppgen::StatementBlock sb(builder, true);
					addCode(CallbackId::unknown, parameters[i].second);
				}
			}
			else
			{
				for (int i = 0; i < parameters.size(); i++)
				{
					String sig = "void setParameter" + String(i) + "(double newValue)";
					builder << sig;
					cppgen::StatementBlock sb(builder, true);
					builder.addComment(parameters[i].first.getId(), cppgen::Base::CommentType::RawWithNewLine);
					addCode(CallbackId::unknown, parameters[i].second);
				}
			}
		}

		if (wrapNodeTemplate)
			builder << "};";

		flushed = true;
	}

	static bool isOptional(CallbackId id)
	{
		return id == CallbackId::setExternalData ||
			id == CallbackId::handleModulation;
	}

	static String getPrototype(CallbackId id)
	{
		switch (id)
		{
		case CallbackId::prepare:		  return "void prepare(PrepareSpecs ps)";
		case CallbackId::handleHiseEvent: return "void handleHiseEvent(HiseEvent& e)";
		case CallbackId::reset:			  return "void reset()";
		case CallbackId::handleModulation:return "int handleModulation(double& value)";
		case CallbackId::process1:		  return "void process(ProcessData<1>& pd)";
		case CallbackId::process2:		  return "void process(ProcessData<2>& pd)";
		case CallbackId::processDyn:	  return "void process(ProcessDataDyn& pd)";
		case CallbackId::processFrame1:	  return "void processFrame(span<float, 1>& fd)";
		case CallbackId::processFrame2:	  return "void processFrame(span<float, 2>& fd)";
		case CallbackId::processFrameDyn: return "void processFrame(dyn<float>& fd)";
		case CallbackId::setExternalData: return "void setExternalData(const ExternalData& ed, int index)";
		}
	}

	std::map<CallbackId, String> functionBodies;

	UriLocation::WithExpression url;
	std::vector<std::pair<scriptnode::parameter::pod, String>> parameters;
	StringArray initCodeLines;
	cppgen::Base builder;
	bool flushed = false;

};

} // namespace cli
} // namespace snex