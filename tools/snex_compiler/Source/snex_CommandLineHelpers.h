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
								public ReferenceCountedObject,
								public ExternalDataHolder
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

		explicit Event(const ValidatedJSON& eventData);

		explicit Event(ParameterEvent p) :
		  parameter(p),
		  hiseEvent(HiseEvent())
		{};

		explicit Event(HiseEvent e) :
		  parameter(ParameterEvent()),
		  hiseEvent(e)
		{}

		static ValidatedJSON createMetadata();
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

	void setEnableProfiling(bool shouldBeEnabled);
	void setEvents(const Array<Event>& eventList);

	void setEventFunction(const std::function<void(Event)>& f);
	void setPolyHandler(PolyHandler* p);

	static ValidatedJSON createExternalDataScheme();
	void addExternalData(const NamedValueSet& properties);

	int getNumDataObjects(ExternalData::DataType t) const override;
	Table* getTable(int index) override { return dynamic_cast<Table*>(tables[index].get()); };
	SliderPackData* getSliderPack(int index) override { return dynamic_cast<SliderPackData*>(sliderPacks[index].get()); };
	MultiChannelAudioBuffer* getAudioFile(int index) override { return dynamic_cast<MultiChannelAudioBuffer*>(audioFiles[index].get()); };
	FilterDataObject* getFilterData(int index) override { return dynamic_cast<FilterDataObject*>(filterObjects[index].get()); };
	SimpleRingBuffer* getDisplayBuffer(int index) override { return dynamic_cast<SimpleRingBuffer*>(displayBuffers[index].get()); };
	bool removeDataObject(ExternalData::DataType t, int index) override { return false; };

private:

	struct CommandLineDataProvider : public MultiChannelAudioBuffer::DataProvider
	{
		CommandLineDataProvider(const File& root);;

		MultiChannelAudioBuffer::SampleReference::Ptr loadFile(const String& referenceString) override;
		File parseFileReference(const String& b64) const override;
		File getRootDirectory() override;

		File rootDir;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CommandLineDataProvider);
	};

	ReferenceCountedArray<ComplexDataUIBase> tables;
	ReferenceCountedArray<ComplexDataUIBase> sliderPacks;
	ReferenceCountedArray<ComplexDataUIBase> audioFiles;
	ReferenceCountedArray<ComplexDataUIBase> filterObjects;
	ReferenceCountedArray<ComplexDataUIBase> displayBuffers;

	ReferenceCountedArray<ComplexDataUIBase>* slots[5] = { &tables, &sliderPacks, &audioFiles, &filterObjects, &displayBuffers };

	std::function<void(const Event&)> eventFunction;
	Array<Event> events;

	Range<int> getEventsInTimestampRange(Range<int> timestampRange) const;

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

/** A simulator for runtime callables using the stock juce::JavascriptEngine. */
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

	static Array<ValidatedJSON> registerMetadataScheme();
	void registerInbuiltFunctions();

	void parseTestData();
	void parseRuntimeCallables(const ValidatedJSON& runtimeData);
	void parseEventData(const ValidatedJSON& eventData);

	var call(const Identifier& className, const Identifier& methodName, const var::NativeFunctionArgs& a);

	void setIsPolyphonic(bool shouldBePolyphonic);
	int getNumChannels() const override;
	SnexCallableObjectBase::RuntimeCallableList getCallables() const override;

	void setInterpreter(snex::interpreter::Engine* e);
	void setTestNamesFromEnum(std::map<int, String>&& names);
	void logTestReport();

	Result getLastCompileResult() const override { return lastResult; }

private:

	void parseTests(const ValidatedJSON& testData);
	void parseTestSignal(const ValidatedJSON& testSignalData);
	static String getTestValue(double numericValue);
	void logTestSucess();
	void logTestFail(int testIndex, const String& message);

	Result lastResult;
	Array<AudioCallbackSimulator::Event> eventList;

	bool polyphonic = false;

	int failedTests = 0;
	int testCounter = 0;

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

	String getMessagePrefix() const override { return "compiler"; }

	bool compile(MetadataProviderBase& metadata);
	void onError(const UriError& e, int numOccurrences) override;
	void onClear(UriError::SourceType s) override {};

	SnexCallableObjectBase::Holder* holder;
	SnexCallableObjectBase::Ptr selectedBackend;
};


struct CommandLineCodeBuilder: public ProcessorBase
{
	using CallbackId = SnexCallableObjectBase::FunctionCollection::CallbackSlot;

	CommandLineCodeBuilder(UriErrorLogger& logger, const UriLocation::WithExpression& url_);

	String getMessagePrefix() const;

	void addParameter(const String& id, const String& code);
	void addInitCode(const String& initCode);
	void setBody(CallbackId id, const String& code);
	void setDisableBody(CallbackId id);
	void setWrapNodeTemplate(bool shouldWrap);

	SnexCallableObjectBase::CreateData makeCreateData();
	std::unique_ptr<SnexSession::CodeProvider> makeCodeProvider();

private:

	void addCode(CallbackId id, const String& code);
	void flush();
	static bool isOptional(CallbackId id);
	static String getPrototype(CallbackId id);

	std::map<CallbackId, String> comments;
	bool wrapNodeTemplate = false;
	std::map<CallbackId, String> functionBodies;
	UriLocation::WithExpression url;
	std::vector<std::pair<scriptnode::parameter::pod, String>> parameters;
	StringArray initCodeLines;
	cppgen::Base builder;
	bool flushed = false;

};

} // namespace cli
} // namespace snex