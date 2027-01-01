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
	struct ValueEvent
	{
		String id;
		int eventIndex = -1;
		int targetIndex = -1;
		int timestamp = 0;
		double value = 0;
	};

	struct Event
	{
		// Declaration order is the dispatch order at a shared raster tick.
		enum class Kind { Parameter, GlobalCable, Midi };
		Kind kind = Kind::Midi;
		Event() = default;
		Event(Kind k, ValueEvent p) : kind(k), change(p) {}
		explicit Event(HiseEvent e) : hiseEvent(e) {}

		static ValidatedJSON createHiseEventsScheme();
		static ValidatedJSON createValueEventsScheme(const String& exampleId, Kind kind);
		static Result appendEvents(const ValidatedJSON& list, Array<Event>& events);

		ValueEvent change;
		HiseEvent hiseEvent;

		bool isParameterEvent() const { return kind == Kind::Parameter; }
		int getTimestamp() const { return kind == Kind::Midi ? hiseEvent.getTimeStamp() : change.timestamp; }
	};

	using Ptr = ReferenceCountedObjectPtr<AudioCallbackSimulator>;

	juce::File projectRoot; // Empty for standalone runs.
	
	AudioCallbackSimulator(UriErrorLogger& logger_, const UriLocation& fileUri_,
	                       const AudioSampleBuffer& testSignal_, double sampleRate_, int oversampling_);
	String getMessagePrefix() const override { return "audio-process"; }

	PrepareSpecs getPrepareSpecs(int maxBlockSize);
	void forEachBlock(int requestedSize, const std::function<void(ProcessDataDyn&)>& audioCallback);
	void setSeed(int64 seed) { random.setSeed(seed); }
	const AudioSampleBuffer& getSignal() const { return testSignal; }
	double getSampleRate() const { return sampleRate; }
	double getUptime() const { return (double)processPosition / sampleRate; }
	bool resolveParameters(const scriptnode::ParameterDataList& parameters);

	var createResult(double oversampleFactor, bool includeAudio) const;
	var createReplayMetadata() const;
	Result writeOutputSignal(const File& outputFile, bool jsonOutput, double overSampleFactor, bool exportMetadata);

	void setEnableProfiling(bool shouldBeEnabled, const File& trace);
	Result setEvents(const Array<Event>& eventList, const var& runtimeTargets);
	bool hasModulation() const { return !modulators.isEmpty(); }
	void connectRuntimeTargets(scriptnode::SnexCallableObjectNode& node, bool add);

	void setEventFunction(const std::function<void(Event)>& f);
	void setPolyHandler(PolyHandler* p);

	static ValidatedJSON createExternalDataScheme();
	Result addExternalData(const NamedValueSet& properties, const File& root);

	int getNumDataObjects(ExternalData::DataType t) const override;
	Table* getTable(int index) override { return dynamic_cast<Table*>(tables[index].get()); };
	SliderPackData* getSliderPack(int index) override { return dynamic_cast<SliderPackData*>(sliderPacks[index].get()); };
	MultiChannelAudioBuffer* getAudioFile(int index) override { return dynamic_cast<MultiChannelAudioBuffer*>(audioFiles[index].get()); };
	FilterDataObject* getFilterData(int index) override { return dynamic_cast<FilterDataObject*>(filterObjects[index].get()); };
	SimpleRingBuffer* getDisplayBuffer(int index) override { return dynamic_cast<SimpleRingBuffer*>(displayBuffers[index].get()); };
	bool removeDataObject(ExternalData::DataType t, int index) override { return false; };

private:

	struct Cable : runtime_target::source_base
	{
		Cable(const String& name, double value) : id(name), initial(value), current(value) {}
		int getRuntimeHash() const override { return id.hashCode(); }
		runtime_target::RuntimeTarget getType() const override { return runtime_target::RuntimeTarget::GlobalCable; }
		runtime_target::connection createConnection() const override;
		void broadcast(double value);

		const String id;
		const double initial;
		double current;
		Array<runtime_target::typed_target<double>*> targets;
	};

	OwnedArray<Cable> cables;

	struct Modulator : runtime_target::source_base
	{
		using Signal = scriptnode::modulation::SignalSource;
		using Target = runtime_target::typed_target<Signal>;

		struct Slot : scriptnode::modulation::Host
		{
			VariantBuffer::Ptr timeline;
			std::vector<float> window;
			int count = 0;
		};

		explicit Modulator(int hash_) : hash(hash_) {}
		int getRuntimeHash() const override { return hash; }
		runtime_target::RuntimeTarget getType() const override;
		runtime_target::connection createConnection() const override;
		void loadWindow(int start, int length, int oversampling);

		const int hash;
		Signal signal {};
		OwnedArray<Slot> slots;
		Array<Target*> targets;
	};

	Result addModulation(const var& targets);
	OwnedArray<Modulator> modulators;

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

	Random random { 1 };

	ProcessDataDyn getNextBlock(int requestedBlockSize);
	void bumpChannelPointers(int processedBlockSize);

	struct Timing
	{
		bool host;
		int position, length;
		double elapsedUs;
	};

	void writeTrace(const std::vector<Timing>& timings);

	PolyHandler* polyHandler = nullptr;
	int blockSize = 0;


	float* channelPtrs[NUM_MAX_CHANNELS];
	int processPosition = 0;

	AudioSampleBuffer testSignal;
	const double sampleRate;
	const int oversampling;

	File traceFile;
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
struct AssertionResults
{
	void record(UriErrorLogger& logger, const String& description, const String& failure,
	            const UriLocation& location);
	int total = 0, failed = 0;
};

struct StockJavascriptRuntimeCallable : public ProcessorBase,
										public MetadataProviderBase
{
	static constexpr int ApiVersion = 3;

	juce::File projectRoot; // Needed before the constructor executes the script.

	StockJavascriptRuntimeCallable(const UriLocation& fileUri_, UriErrorLogger& logger_,
	                               const File& root, const String& code,
	                               std::map<int, String> names, const var& definitions, int oversampling_ = 1,
	                               const juce::File& projectRoot_ = {});
	~StockJavascriptRuntimeCallable() {
		logTestReport();
	}

	AudioCallbackSimulator::Ptr createAudioCallbackSimulator();
	int getOversamplingFactor() const { return oversampling; }

	void notifyPrepared(const PrepareSpecs& specs, int factor);
	void callListener(const Identifier& name, std::initializer_list<var> args);
	void notifyFinished(double oversampleFactor, bool debugCallsEnabled);
	String getMessagePrefix() const override;

	static Array<ValidatedJSON> registerMetadataScheme(bool monoExample = false, const String& exampleId = "Gain");
	static Array<ValidatedJSON> registerJavascriptApi(StockJavascriptRuntimeCallable* runtime = nullptr);

	void parseTestData();
	void parseRuntimeCallables(const var& runtimeData);

	var call(const Identifier& className, const Identifier& methodName, const var::NativeFunctionArgs& a);

	void setIsPolyphonic(bool shouldBePolyphonic);
	int getNumChannels() const override;
	SnexCallableObjectBase::RuntimeCallableList getCallables() const override;

	void setInterpreter(snex::interpreter::Engine* e);
	void logTestReport();

	Result getLastCompileResult() const override { return lastResult; }

private:

	using Args = var::NativeFunctionArgs;
	void parseListeners(ValidatedJSON& schema, const var& object);
	var::NativeFunction bindJavascript(const var& object, const var& function);
	var loadAudioFile(const File& file);
	void dumpAudioFile(const File& file, const VariantBuffer& buffer);
	var writeSignal(const Args& args, bool csv);
	var consoleExpect(const Args& args);
	var consoleDump(const Args& args);
	void parseTestSignal(const ValidatedJSON& testSignalData);
	void recordTest(const String& description, const String& failure);
	void logTestFail(const String& description, const String& message);

	const File resourceRoot;
	const int oversampling;
	AudioFormatManager formats;
	std::vector<std::pair<File, VariantBuffer::Ptr>> pendingWavs;

	Result lastResult;
	Array<AudioCallbackSimulator::Event> eventList;

	bool polyphonic = false;

	AssertionResults assertions;

	const std::map<int, String> testNamesFromEnum;

	WeakReference<snex::interpreter::Engine> currentEngine;
	AudioCallbackSimulator::Ptr currentSimulator;

	double sampleRate = 0.0;
	AudioSampleBuffer testSignal;

	JavascriptEngine engine;
	DynamicObject::Ptr listeners = new DynamicObject();
	SnexCallableObjectBase::RuntimeCallableList internals;
	SnexCallableObjectBase::RuntimeCallableList callables;
};

struct CommandLineSession : public ProcessorBase,
							public UriErrorLogger::Listener
{
	CommandLineSession(UriErrorLogger& logger_, const UriLocation& fileUri, SnexCallableObjectBase::Ptr backend);
	~CommandLineSession();

	String getMessagePrefix() const override { return "compiler"; }

	bool compile(MetadataProviderBase& metadata) { return compile(metadata.getCallables()); }
	bool compile(const SnexCallableObjectBase::RuntimeCallableList& callbacks);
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
	void setVerbose(bool enabled) { verbose = enabled; }

	SnexCallableObjectBase::CreateData makeCreateData();
	std::unique_ptr<SnexSession::CodeProvider> makeCodeProvider();

private:

	void addCode(CallbackId id, const String& code);
	void flush();
	static bool isOptional(CallbackId id);
	static String getPrototype(CallbackId id);

	std::map<CallbackId, String> comments;
	bool verbose = false;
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