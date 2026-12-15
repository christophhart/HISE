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


namespace snex {
namespace cli {
using namespace juce;
using namespace hise;


ProcessorBase::ProcessorBase(UriErrorLogger& logger_, const UriLocation& fileUri_) :
	logger(logger_),
	fileUri(fileUri_)
{}

void ProcessorBase::logMessage(const String & m)
{
	auto e = UriError::info(getMessagePrefix() + ": " + m);
	e.uri = fileUri.uri;
	e.processorId = fileUri.processorId;

	logger.logUriError(currentState, e, dontSendNotification);
}

void ProcessorBase::logError(const String& m)
{
	auto e = UriError::fail(getMessagePrefix() + ": " + m);
	e.uri = fileUri.uri;
	e.processorId = fileUri.processorId;

	logger.logUriError(currentState, e, dontSendNotification);
}

AudioCallbackSimulator::Event::Event(const ValidatedJSON& eventData)
{
	auto type = (int)eventData["Type"];

	if (type == 0)
	{
		parameter.parameterIndex = (int)eventData["Index"];
		parameter.timestamp = (int)eventData["Timestamp"];
		parameter.value = (int)eventData["Value"];
	}
	else
	{
		hiseEvent.setType((HiseEvent::Type)type);
		hiseEvent.setChannel((int)eventData["Channel"]);
		hiseEvent.setVelocity((int)eventData["Velocity"]);
	}
}

ValidatedJSON AudioCallbackSimulator::Event::createMetadata()
{
	using K = ValidatedJSON::MetadataItem::Key;
	ValidatedJSON av({
		{ K::id, "EventList" },
		{ K::type, "Array[JSON]" },
		{ K::description, "A list of events that will be injected into the processing stream" }
		});

	auto e = av.addProperty({
		{ K::id, "HiseEvent" },
		{ K::optional, true },
		{ K::type, "JSON" },
		{ K::description, "A JSON object that defines the event to be sequenced" }
		});

	String options = "enum:Parameter,NoteOn,NoteOff,Controller";

	e.addProperty({
		{ K::id, "Type" },
		{ K::type, options },
		{ K::description, "The event type of the MIDI message" },
		{ K::defaultValue, "NoteOn" },
		{ K::optional, false }
		});

	e.addProperty({
		{ K::id, "Channel" },
		{ K::type, "int" },
		{ K::description, "The MIDI channel (1-based!)" },
		{ K::defaultValue, 1 },
		{ K::optional, true }
		});

	e.addProperty({
		{ K::id, "Number" },
		{ K::type, "int" },
		{ K::description, "The note (or controller) number from 1-127" },
		{ K::defaultValue, 64 },
		{ K::optional, false }
		});

	e.addProperty({
		{ K::id, "Value" },
		{ K::type, "int" },
		{ K::description, "The velocity or controller value from 1-127" },
		{ K::defaultValue, 64 },
		{ K::optional, false }
		});

	e.addProperty({
		{ K::id, "TransposeAmount" },
		{ K::type, "int" },
		{ K::description, "Additional note transpose for note on messages" },
		{ K::defaultValue, 0 },
		{ K::optional, true }
		});

	e.addProperty({
		{ K::id, "Timestamp" },
		{ K::type, "int" },
		{ K::description, "the sample position where the event will be injected. This is sample accurate." },
		{ K::defaultValue, 512 },
		{ K::optional, true }
		});

	auto pe = av.addProperty({
		{ K::id, "ParameterEvent" },
		{ K::optional, true },
		{ K::type, "JSON" },
		{ K::description, "A JSON object that defines the event to be sequenced" }
		});

	pe.addProperty({
		{ K::id, "Type" },
		{ K::type, options },
		{ K::description, "The event type either `Parameter` or one of the HiseEvent type names." },
		{ K::optional, true },
		{ K::defaultValue, "Parameter" }
		});

	pe.addProperty({
		{ K::id, "Index" },
		{ K::type, "int" },
		{ K::description, "The parameter index that is called." },
		{ K::defaultValue, 0 },
		{ K::optional, false }
		});

	pe.addProperty({
		{ K::id, "Timestamp" },
		{ K::type, "int" },
		{ K::description, "the sample position where the event will be injected. This is sample accurate." },
		{ K::defaultValue, 512 },
		{ K::optional, false }
		});

	pe.addProperty({
		{ K::id, "Value" },
		{ K::type, "double" },
		{ K::description, "The value that will be sent." },
		{ K::optional, false },
		{ K::defaultValue, 1.0 }
		});

	return ValidatedJSON(av);
}

Array<AudioCallbackSimulator::Event> AudioCallbackSimulator::Event::fromJSON(const var& list)
{
	Array<Event> eventList;

	if (list.isArray())
	{
		for (const auto obj : *list.getArray())
		{
			auto isParameter = obj["Type"].toString() == "Parameter";

			if (isParameter)
			{
				ParameterEvent p;
				p.parameterIndex = (int)obj["Index"];
				p.timestamp = (int)obj["Timestamp"];
				p.value = (double)obj["Value"];

				eventList.add(Event(p));
			}
			else
			{
				auto he = HiseEvent::createFromJSON(obj);
				eventList.add(Event(he));
			}
		}
	}


	return eventList;
}

AudioCallbackSimulator::CommandLineDataProvider::CommandLineDataProvider(const File& root) :
	rootDir(root)
{
	afm.registerBasicFormats();
}

MultiChannelAudioBuffer::SampleReference::Ptr AudioCallbackSimulator::CommandLineDataProvider::loadFile(const String& referenceString)
{
	auto file = parseFileReference(referenceString);
	return loadAbsoluteFile(file, referenceString);
}

File AudioCallbackSimulator::CommandLineDataProvider::parseFileReference(const String& b64) const
{
	if (File::isAbsolutePath(b64))
		return File(b64);
	else
		return rootDir.getChildFile(b64);
}

File AudioCallbackSimulator::CommandLineDataProvider::getRootDirectory()
{
	return rootDir;
}

AudioCallbackSimulator::AudioCallbackSimulator(UriErrorLogger& logger_, const UriLocation& fileUri_, const AudioSampleBuffer& testSignal_, const var& eventData_, double sampleRate_) :
	ProcessorBase(logger_, fileUri_),
	sampleRate(sampleRate_),
	testSignal(testSignal_),
	eventData(eventData_)
{}

PrepareSpecs AudioCallbackSimulator::getPrepareSpecs(int maxBlockSize) const
{
	if (maxBlockSize == -1)
		maxBlockSize = 400;

	PrepareSpecs ps;
	ps.sampleRate = sampleRate;
	ps.numChannels = testSignal.getNumChannels();
	ps.blockSize = maxBlockSize;
	ps.voiceIndex = const_cast<PolyHandler*>(polyHandler);

	return ps;
}

void AudioCallbackSimulator::forEachBlock(int requestedSize, const std::function<void(ProcessDataDyn&)>& audioCallback)
{
	if (testSignal.getNumSamples() == 0)
		logError("no test signal");

	// fruity loops style!
	if (requestedSize == -1)
	{
		requestedSize = Random::getSystemRandom().nextInt({ 19, 400 });
		requestedSize -= requestedSize % HISE_EVENT_RASTER;
		blockSize = requestedSize;
	}
	else if (requestedSize == 1)
	{
		blockSize = 1;
		requestedSize = 512;
	}
	
	auto numLeft = testSignal.getNumSamples() - processPosition;

	while (numLeft > 0)
	{
		auto eventRange = getEventsInTimestampRange({ processPosition, processPosition + requestedSize });

		auto processChunk = [&](int num)
		{
			auto pd = getNextBlock(num);

			{
				ScopedProfiler ss(enableProfiling, pd.getNumSamples(), sampleRate, profileRuns);
				PolyHandler::ScopedVoiceSetter svs(*polyHandler, 0);
				audioCallback(pd);
			}

			bumpChannelPointers(pd.getNumSamples());
		};

		if (eventRange.isEmpty())
		{
			processChunk(requestedSize);
		}
		else
		{
			auto lastPos = processPosition;

			for (int i = eventRange.getStart(); i < eventRange.getEnd(); i++)
			{
				auto ts = events[i].getTimestamp();
				auto thisTime = ts - lastPos;

				if (thisTime > 0)
					processChunk(thisTime);


				if(events[i].isParameterEvent())
				{
					PolyHandler::ScopedAllVoiceSetter svs(*polyHandler);
					eventFunction(events[i]);
				}
				else
				{
					PolyHandler::ScopedVoiceSetter svs(*polyHandler, 0);
					eventFunction(events[i]);
				}
				

				
				lastPos = ts;
			}

			auto after = requestedSize - lastPos;

			if (after > 0)
				processChunk(after);
		}

		numLeft = testSignal.getNumSamples() - processPosition;
	}

	if (enableProfiling)
	{
		double max = *std::max_element(profileRuns.begin(), profileRuns.end());
		double avg = std::accumulate(profileRuns.begin(), profileRuns.end(), 0.0)
			/ profileRuns.size();

		String msg;
		msg << "profiling result: " << String(profileRuns.size()) << " blocks processed. ";
		msg << "Avg: " + String(avg * 100.0, 2) << "%, ";
		msg << "Peak: " + String(max * 100.0, 2) << "%";
		logMessage(msg);
	}
}

void AudioCallbackSimulator::writeOutputSignal(const File& outputFile, bool jsonOutput, double oversampleFactor)
{
	if (!outputFile.getParentDirectory().isDirectory())
		 outputFile.getParentDirectory().createDirectory();

	auto realFile = outputFile.getNonexistentSibling();

	hlac::CompressionHelpers::dump(testSignal, realFile.getFullPathName(), sampleRate, 24);

	DynamicObject::Ptr obj = new DynamicObject();

	obj->setProperty("outputFile", realFile.getFullPathName());
	obj->setProperty("numSamples", testSignal.getNumSamples());
	obj->setProperty("sampleRate", sampleRate);
	
	obj->setProperty("processingRate", sampleRate * oversampleFactor);
	obj->setProperty("blockSize", roundToInt(blockSize * oversampleFactor));

	Array<var> channelData;

	auto gain2db = [](float db)->String
	{
		return String(Decibels::gainToDecibels(db), 2) + " dB";
	};

	auto range2var = [](Range<float> r)
	{
		Array<var> ra;
		ra.add(r.getStart());
		ra.add(r.getEnd());
		return ra;
	};
	
	auto ns = testSignal.getNumSamples();

	for (int i = 0; i < testSignal.getNumChannels(); i++)
	{
		DynamicObject::Ptr ch = new DynamicObject();
		ch->setProperty("channelIndex", i);
		ch->setProperty("magnitude", gain2db(testSignal.getMagnitude(i, 0, ns)));
		ch->setProperty("rms", gain2db(testSignal.getRMSLevel(i, 0, ns)));
		ch->setProperty("peak-range", range2var(testSignal.findMinMax(i, 0, ns)));
		channelData.add(var(ch.get()));
	}

	obj->setProperty("channels", var(channelData));

	if (jsonOutput)
	{
		auto info = UriError::info(getMessagePrefix() + ": output signal");

		info.metadata = var(obj.get());
		logger.logUriError(UriError::SourceType::Diagnostics, info);
	}
	else
	{
		logMessage("processed signal properties: \n"  + JSON::toString(var(obj.get())));
	}
}

void AudioCallbackSimulator::setEnableProfiling(bool shouldBeEnabled)
{
	enableProfiling = shouldBeEnabled;
}

Range<int> AudioCallbackSimulator::getEventsInTimestampRange(Range<int> timestampRange) const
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

ProcessDataDyn AudioCallbackSimulator::getNextBlock(int requestedBlockSize)
{
	if (processPosition == 0)
	{
		memset(channelPtrs, 0, sizeof(float*) * NUM_MAX_CHANNELS);
		memcpy(channelPtrs, testSignal.getArrayOfWritePointers(), sizeof(float*) * testSignal.getNumChannels());
	}

	auto numThisTime = jmin(requestedBlockSize, testSignal.getNumSamples() - processPosition);
	return ProcessDataDyn(channelPtrs, numThisTime, testSignal.getNumChannels());
}

void AudioCallbackSimulator::bumpChannelPointers(int processedBlockSize)
{
	processPosition += processedBlockSize;

	for (int i = 0; i < testSignal.getNumChannels(); i++)
		channelPtrs[i] += processedBlockSize;
}

void AudioCallbackSimulator::setEvents(const Array<Event>& eventList)
{
	events = eventList;
}

void AudioCallbackSimulator::setEventFunction(const std::function<void(Event)>& f)
{
	eventFunction = f;
}

void AudioCallbackSimulator::setPolyHandler(PolyHandler* p)
{
	polyHandler = p;
}

ValidatedJSON AudioCallbackSimulator::createExternalDataScheme()
{
	using K = ValidatedJSON::MetadataItem::Key;

	ValidatedJSON externalData({
		{ K::id, "ExternalData" },
		{ K::description, "A list of external data objects that are registered before processing" },
		{ K::type, "Array[JSON]" }
	});

	{
		auto ed = externalData.addProperty({
			{ K::id, "ExternalData" },
			{ K::type, "JSON" }
		});

		String edTypeOptions = "enum:";
		ExternalData::forEachType([&](ExternalData::DataType dt)
		{
			edTypeOptions << ExternalData::getDataTypeName(dt, false) << ",";
		});

		edTypeOptions = edTypeOptions.upToLastOccurrenceOf(",", false, false);

		ed.addProperty({
			{ K::id, "DataType" },
			{ K::type, edTypeOptions },
			{ K::description, "The HISE complex data type to create." },
			{ K::defaultValue, "AudioFile" },
			{ K::optional, false }
		});

		ed.addProperty({
			{ K::id, "index" },
			{ K::type, "int" },
			{ K::description, "The slot within the data type to send this to." },
			{ K::defaultValue, 0 },
			{ K::optional, true }
		});

		ed.addProperty({
			{ K::id, "file" },
			{ K::type, "String" },
			{ K::description, "The audio file (requires type AudioFile). Mutually exclusive with `data`." },
			{ K::optional, true }
		});

		ed.addProperty({
			{ K::id, "data" },
			{ K::type, "Array[Signal]" },
			{ K::description, "The actual float array data - interpreted depending on the data type. Mutually exclusive with `file`." },
			{ K::defaultValue, TestSignalGenerator::defaultSignal() },
			{ K::example, "[Signal.sine(44100, 440, 0.5, 0, 44100), Signal.sine(44100, 440, 0.5, 0, 44100)]"},
			{ K::optional, true }
		});

		ed.addProperty({
			{ K::id, "sampleRate" },
			{ K::type, "int|double" },
			{ K::description, "The samplerate for the synthesised signal (requires AudioFile mode). File samplerate takes precedence." },
			{ K::defaultValue, 44100.0 },
			{ K::optional, true }
		});
	}

	return externalData;
}

void AudioCallbackSimulator::addExternalData(const NamedValueSet& properties)
{
	auto list = createExternalDataScheme();
	
	auto ok = list.evaluate(properties);
	
	if (ok.wasOk())
	{
		for (int i = 0; i < list.size(); i++)
		{
			auto ed = list[i];
			auto idx = (int)ed["index"];

			auto dt = (ExternalData::DataType)(int)ed["DataType"];
			ComplexDataUIBase::Ptr ptr = ExternalData::create(dt);

			if (auto sp = dynamic_cast<SliderPackData*>(ptr.get()))
			{
				auto bf = ed["data"][0].getBuffer();
				Array<float> data;
				data.ensureStorageAllocated(bf->size);
				for (int i = 0; i < bf->size; i++)
					data.add(bf->getSample(i));

				sp->setFromFloatArray(data, dontSendNotification);
			}
			else if (auto af = dynamic_cast<MultiChannelAudioBuffer*>(ptr.get()))
			{
				auto file = ed["file"].toString();

				if (file.isNotEmpty())
				{
					auto root = dynamic_cast<CommandLineRunner*>(&logger)->getFile("");
					af->setProvider(new CommandLineDataProvider(root));
					af->fromBase64String(file);
				}
				else
				{
					auto data = ed["data"];
					
					AudioSampleBuffer buffer;
					auto numSamples = data[0].getBuffer()->size;

					buffer.setSize(data.size(), numSamples);

					for (int c = 0; c < data.size(); c++)
					{
						auto b = data[c].getBuffer();
						auto dst = buffer.getWritePointer(c);

						if (b != nullptr)
							FloatVectorOperations::copy(dst, b->begin(), jmin(numSamples, b->size));
					}

					af->loadBuffer(buffer, (double)ed["sampleRate"], {});
				}

				
			}

			slots[(int)dt]->add(ptr);
			jassert(getComplexBaseType(dt, idx) == ptr.get());
		}
	}

}

int AudioCallbackSimulator::getNumDataObjects(ExternalData::DataType t) const
{
	switch (t)
	{
	case ExternalData::DataType::Table: return tables.size();
	case ExternalData::DataType::SliderPack: return sliderPacks.size();
	case ExternalData::DataType::AudioFile: return audioFiles.size();
	case ExternalData::DataType::FilterCoefficients: return filterObjects.size();
	case ExternalData::DataType::DisplayBuffer: return displayBuffers.size();
	}

	jassertfalse;
	return 0;
}

AudioCallbackSimulator::ScopedProfiler::ScopedProfiler(bool enabled, int blockSize, double sampleRate, std::vector<double>& runs_) :
	start(enabled ? Time::getMillisecondCounterHiRes() : -1.0),
	blockDuration(enabled ? (double)blockSize / sampleRate : -1.0),
	runs(runs_)
{}

AudioCallbackSimulator::ScopedProfiler::~ScopedProfiler()
{
	if (start > 0.0)
	{
		auto delta = Time::getMillisecondCounterHiRes() - start;
		delta *= 0.001;
		runs.push_back(delta / blockDuration);
	}
}



StockJavascriptRuntimeCallable::StockJavascriptRuntimeCallable(const UriLocation& fileUri_, UriErrorLogger& logger_) :
	ProcessorBase(logger_, fileUri_),
	lastResult(Result::ok())
{
	currentState = UriError::SourceType::Include;

	auto code = logger.getUriContent(fileUri.uri);

	if (!code.first)
	{
		lastResult = Result::fail("Can't load file " + fileUri.uri);
		logError(lastResult.getErrorMessage());
		return;
	}

	currentState = UriError::SourceType::Compilation;

	engine.registerNativeObject("Signal", TestSignalGenerator::create());
	lastResult = engine.execute(code.second);

	if (lastResult.failed())
	{
		logError(lastResult.getErrorMessage());
		return;
	}

	currentState = UriError::SourceType::Diagnostics;

	parseTestData();
	registerInbuiltFunctions();

#define DUMP_EXPORT 0

// enable this to rebuild the internal functions. Make sure to bump the ApiVersion 
// BEFORE exporting!
#if DUMP_EXPORT
	MemoryOutputStream mos;
	SnexCallableObjectBase::RuntimeCallable::writeList(internals, mos, ApiVersion);
	auto b64 = mos.getMemoryBlock().toBase64Encoding();
	DBG(b64);
#endif

	currentState = UriError::SourceType::Runtime;
}

AudioCallbackSimulator::Ptr StockJavascriptRuntimeCallable::createAudioCallbackSimulator()
{
	if (testSignal.getNumSamples() > 0)
	{
		currentSimulator = new AudioCallbackSimulator(logger, fileUri, testSignal, var(), sampleRate);
		currentSimulator->setEvents(eventList);
		currentSimulator->addExternalData(engine.getRootObjectProperties());
		return currentSimulator;
	}

	return nullptr;
}

String StockJavascriptRuntimeCallable::getMessagePrefix() const
{
	String prefix = "JS(";

	switch (currentState)
	{
	case UriError::SourceType::Include:	    prefix << "include" << ")"; break;
	case UriError::SourceType::Compilation: prefix << "compile" << ")"; break;
	case UriError::SourceType::Diagnostics: prefix << "analyse" << ")"; break;
	case UriError::SourceType::Runtime:	    prefix << "runtime" << ")"; break;
	}

	return prefix;
}

Array<ValidatedJSON> StockJavascriptRuntimeCallable::registerMetadataScheme()
{
	Array<ValidatedJSON> metadataScheme;

	using K = ValidatedJSON::MetadataItem::Key;

	metadataScheme.add(ValidatedJSON({
		{ K::id, "Tests" },
		{ K::type, "Array[String]" },
		{ K::optional, true },
		{ K::description, "A list of test names that are resolved when using Console.expect(index)" }
	}));

	ValidatedJSON testSignal({
		{ K::id, "TestSignal" },
		{ K::type, "JSON" },
		{ K::optional, false },
		{ K::description, "The input signal that will be processed" }
	});

	{
		testSignal.addProperty({
			{ K::id, "file" },
			{ K::type, "String" },
			{ K::defaultValue, "" },
			{ K::optional, true },
			{ K::description, "the filename to load. Either absolute path or relative to this file." }
		});

		testSignal.addProperty({
			{ K::id, "sampleRate" },
			{ K::type, "int|double" },
			{ K::defaultValue, 44100.0 },
			{ K::optional, true },
			{ K::description, "The sample rate to use for the test signal (will also be the processing sample rate)."
		}});

		testSignal.addProperty({
			{ K::id, "data" },
			{ K::type, "Array[Signal]" },
			{ K::defaultValue, TestSignalGenerator::defaultSignal() },
			{ K::example, "[Signal.sine(44100, 440, 0.5, 0, 44100), Signal.sine(44100, 440, 0.5, 0, 44100)]" },
			{ K::description, "A list of channels with audio data" }
		});
	}

	ValidatedJSON runtimeCallable({ 
		{ K::id, "RuntimeCallables" },
		{ K::type, "Array[JSON]" },
		{ K::optional, true },
		{ K::description, "A list of Javascript functions that will be registered as callables in SNEX" } 
	});

	auto funcItem = runtimeCallable.addProperty({
		{ K::id, "FunctionObject" },
		{ K::type, "JSON" },
		{ K::optional, false },
		{ K::description, "One JSON object per registered callable function" }
	});

	funcItem.addProperty({ 
		{ K::id, "signature" },
		{ K::optional, false },
		{ K::type, "String" },
		{ K::example, String("void Custom.addValues(double, int)").quoted() },
		{ K::description, "The SNEX typed function signature with Class.methodName" } 
	});

	funcItem.addProperty({ 
		{ K::id, "callback" },
		{ K::optional, false },
		{ K::type, "Function" },
		{ K::example, "function(value1, value2) { return value1 + value2; }" },
		{ K::description, "The Javascript function that is executed with the given signature" }
	});

	metadataScheme.add(ValidatedJSON(AudioCallbackSimulator::Event::createMetadata()));
	metadataScheme.add(runtimeCallable);
	metadataScheme.add(testSignal);
	metadataScheme.add(AudioCallbackSimulator::createExternalDataScheme());

	return metadataScheme;
}

void StockJavascriptRuntimeCallable::registerInbuiltFunctions()
{
	using RB = SnexCallableObjectBase::RuntimeCallable;

	DynamicObject::Ptr classObjects = new DynamicObject();

	auto registerInternalFunction = [&](bool isDebugCall, const Identifier& classId, const Identifier& methodName, const String& signature, const var::NativeFunction& f)
	{
		RB rb;
		rb.classId = classId;
		rb.methodName = methodName;
		rb.callback.fillSignature(Callable::parseSignature(signature));
		rb.callback.callback = f;
		rb.isDebugCall = isDebugCall;

		internals.push_back(rb);

		auto classObject = classObjects->getProperty(classId);

		if (classObject.getDynamicObject() == nullptr)
		{
			classObjects->setProperty(classId, new DynamicObject());
			classObject = classObjects->getProperty(classId);
		}

		classObject.getDynamicObject()->setProperty(methodName, var(f));
	};

	registerInternalFunction(false, "Engine", "getUptime", "double()", [](const var::NativeFunctionArgs& a) -> var
	{
		return 12;
	});

	registerInternalFunction(true, "Console", "print", "void(double)", [this](const var::NativeFunctionArgs & a) -> var
	{
		if (a.numArguments > 0)
			this->logMessage(a.arguments[0].toString());

		return var();
	});

	registerInternalFunction(true, "Console", "print", "void(int)", [this](const var::NativeFunctionArgs& a) -> var
	{
		if (a.numArguments > 0)
			this->logMessage(a.arguments[0].toString());

		return var();
	});

	registerInternalFunction(true, "Console", "print", "void(float)", [this](const var::NativeFunctionArgs& a) -> var
	{
		if (a.numArguments > 0)
			this->logMessage(a.arguments[0].toString());

		return var();
	});

	registerInternalFunction(true, "Console", "expectEquals", "void(double, double, int)", [this](const var::NativeFunctionArgs& a) -> var
	{
		if (a.numArguments == 3)
		{
			auto testName = (int)a.arguments[2];
			auto e = (double)a.arguments[0];
			auto ac = (double)a.arguments[1];

			if (std::abs(e - ac) > 0.0001)
			{
				String msg;
				msg << "expected: " << getTestValue(ac);
				msg << ", actual: " << getTestValue(e);

				logTestFail(testName, msg);
			}
			else
				logTestSucess();
		}
			
		return var();
	});

	registerInternalFunction(true, "Console", "expect", "void(int, int)", [this](const var::NativeFunctionArgs& a) -> var
	{
		if (a.numArguments == 2)
		{
			auto testName = (int)a.arguments[1];
			auto value = (bool)a.arguments[0];

			if (!value)
				logTestFail(testName, "condition is false");
			else
				logTestSucess();
		}

		return var();
	});

	registerInternalFunction(true, "Console", "dump", "void()", [this](const var::NativeFunctionArgs& a) -> var
	{
		if (currentEngine != nullptr)
		{
			auto info = currentEngine->dumpAtDebugLocation();
			logger.logUriError(UriError::SourceType::Runtime, info);
		}

		return var();
	});

	for (const auto& co : classObjects->getProperties())
		engine.registerNativeObject(co.name, co.value.getDynamicObject());
}

void StockJavascriptRuntimeCallable::parseTestData()
{
	const auto& rv = engine.getRootObjectProperties();
	auto metadataScheme = registerMetadataScheme();

	for (auto& mv : metadataScheme)
	{
		auto ok = mv.evaluate(rv);

		if (ok)
		{
			auto id = mv.getRootId();

			if (id == Identifier("Tests"))
				parseTests(mv);
			else if (id == Identifier("TestSignal"))
				parseTestSignal(mv);
			else if (id == Identifier("RuntimeCallables"))
				parseRuntimeCallables(mv);
			else if (id == Identifier("Events"))
				parseEventData(mv);
		}
	}
}

void StockJavascriptRuntimeCallable::parseRuntimeCallables(const ValidatedJSON& runtimeData)
{
	for (int i = 0; i < runtimeData.size(); i++)
	{
		auto funcData = runtimeData[i];

		auto sig = funcData["signature"].toString();
		auto cb = funcData["callback"].getNativeFunction();
		auto rb = SnexCallableObjectBase::RuntimeCallable::createClassDotMethod(sig, cb);
		rb.realtimeSafe = (bool)funcData["realtimeSafe"];
		rb.isDebugCall = (bool)funcData["isDebugCall"];
		logMessage("Added runtime callable " + rb.getFunctionSignature());
		callables.push_back(rb);
	}

	logMessage(String(callables.size()) + " runtime callable(s) created");
}

void StockJavascriptRuntimeCallable::parseEventData(const ValidatedJSON& eventData)
{
	for (int i = 0; i < eventData.size(); i++)
	{
		eventList.add(AudioCallbackSimulator::Event(eventList[i]));
	}

	struct Sorter
	{
		static int compareElements(const AudioCallbackSimulator::Event& e1, 
								   const AudioCallbackSimulator::Event& e2)
		{
			auto ts = e1.getTimestamp();
			auto ts2 = e2.getTimestamp();

			if (ts < ts2)
				return -1;
			else if (ts > ts2)
				return 1;
			else
				return 0;
		}
	} sorter;

	eventList.sort(sorter);
}

var StockJavascriptRuntimeCallable::call(const Identifier& className, const Identifier& methodName, const var::NativeFunctionArgs& a)
{
	for (const auto& rb : internals)
	{
		if (rb.classId == className && rb.methodName == methodName)
			return rb.callback.call(a);
	}

	for (const auto& rb : callables)
	{
		if (rb.classId == className && rb.methodName == methodName)
			return rb.callback.call(a);
	}

	logError("can't find method " + className.toString() + "." + methodName.toString() + "()");
	return var();
}

void StockJavascriptRuntimeCallable::setIsPolyphonic(bool shouldBePolyphonic)
{
	polyphonic = shouldBePolyphonic;
}

int StockJavascriptRuntimeCallable::getNumChannels() const
{
	auto nc = testSignal.getNumChannels();

	if (nc == 0)
		return 2;

	return nc;
}

SnexCallableObjectBase::RuntimeCallableList StockJavascriptRuntimeCallable::getCallables() const
{
	SnexCallableObjectBase::RuntimeCallableList all;

	all.insert(all.end(), internals.begin(), internals.end());
	all.insert(all.end(), callables.begin(), callables.end());
	return all;
}

void StockJavascriptRuntimeCallable::setInterpreter(snex::interpreter::Engine* e)
{
	currentEngine = e;
}

void StockJavascriptRuntimeCallable::setTestNamesFromEnum(std::map<int, String>&& names)
{
	testNamesFromEnum = std::move(names);
}

void StockJavascriptRuntimeCallable::logTestReport()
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

void StockJavascriptRuntimeCallable::parseTests(const ValidatedJSON& testData)
{
	for (int i = 0; i < testData.size(); i++)
		testNames.add(testData[i].toString());

	logMessage("found " + String(testNames.size()) + " test definitions");
}

void StockJavascriptRuntimeCallable::parseTestSignal(const ValidatedJSON& testSignalData)
{
	auto filePath = testSignalData["file"].toString();

	if (filePath.isNotEmpty())
	{
		auto f = File(fileUri.uri).getSiblingFile(filePath);

		double unused;
		testSignal = hlac::CompressionHelpers::loadFile(File(f), unused, &sampleRate);
		logMessage("loaded " + f.getFullPathName() + " as test signal");
		return;
	}

	sampleRate = testSignalData["sampleRate"];
	
	auto channelData = testSignalData["data"];

	ReferenceCountedArray<VariantBuffer> channelList;

	for (int i = 0; i < channelData.size(); i++)
		channelList.add(channelData[i].getBuffer());

	auto numChannels = channelList.size();
	auto numSamples = -1;

	for (auto c : channelList)
	{
		auto thisNumSamples = c->size;

		if (numSamples != -1)
		{
			if (thisNumSamples != numSamples)
			{
				logError("channel length mismatch: " + String(thisNumSamples) + " vs. " + String(numSamples));
				return;
			}
		}

		numSamples = thisNumSamples;
	}

	testSignal.setSize(numChannels, numSamples);

	for (int c = 0; c < numChannels; c++)
		FloatVectorOperations::copy(testSignal.getWritePointer(c), channelList[c]->begin(), numSamples);
	
	logMessage("created synthesised test signal. numChannels: " + String(numChannels) + " numSamples: " + String(numSamples) + " sampleRate: " + String(sampleRate));
}

String StockJavascriptRuntimeCallable::getTestValue(double numericValue)
{
	if (hmath::fmod(numericValue, 1.0) == 0.0)
		return String(roundToInt(numericValue));
	else
		return Types::Helpers::getCppValueString(numericValue, Types::ID::Double);
}

void StockJavascriptRuntimeCallable::logTestSucess()
{
	testCounter++;
}

void StockJavascriptRuntimeCallable::logTestFail(int testIndex, const String& message)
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


static const char exportedCallables[] = "187.RFf.....BF..E41Yo4VY.3xYkQWUvQWZsUF.5P1a0IFakgRJ.LnfADvPu41buwVY.3BbxklazAfN18VZjgBYuUmXrUVJ.LnfADvPu41buwVY.3RY3AWYiQWQwUWXrMG.5X2aoQFJj8VchwVYr.BYuUmXrUFKfjlazkB.CJX.ALzatM2arUF.tTFdvU1XzAfN18VZjgRZtQGKfjlazkB.CJX.ALzatM2arUF.tPVcsAG.5X2aoQFJo.vfSB";

ExportedMetadataProvider::ExportedMetadataProvider(int numChannels_) :
	numChannels(numChannels_),
	r(Result::ok())
{
	MemoryBlock mb;
	mb.fromBase64Encoding(exportedCallables);
	MemoryInputStream mis(std::move(mb));
	callables = std::move(SnexCallableObjectBase::RuntimeCallable::createList(mis, StockJavascriptRuntimeCallable::ApiVersion, &r));
}

CommandLineSession::CommandLineSession(UriErrorLogger& logger_, const UriLocation& fileUri, SnexCallableObjectBase::Ptr backend):
	ProcessorBase(logger_, fileUri),
	holder(dynamic_cast<SnexCallableObjectBase::Holder*>(&logger)),
	selectedBackend(backend)
{
	if (auto sn = dynamic_cast<SnexSession*>(selectedBackend.get()))
		sn->errorProvider.addListener(this, true);
}

CommandLineSession::~CommandLineSession()
{
	if (auto sn = dynamic_cast<SnexSession*>(selectedBackend.get()))
		sn->errorProvider.removeListener(this);
}

bool CommandLineSession::compile(MetadataProviderBase& metadata)
{
	for (auto rb : metadata.getCallables())
		selectedBackend->addRuntimeCallable(rb);

	try
	{
		selectedBackend->finaliseRuntimeCallables();
		return selectedBackend->getLastCompileResult().wasOk();

	}
	catch (UriError& e)
	{
		onError(e, 1);
		return false;
	}
}

void CommandLineSession::onError(const UriError& e, int numOccurrences)
{
	auto copy = e;
	copy.processorId = logger.getUriProcessorId();
	auto s = e.sourceType;
	copy.sourceType = UriError::SourceType::None;
	logger.logUriError(s, copy);
}


CommandLineCodeBuilder::CommandLineCodeBuilder(UriErrorLogger& logger, const UriLocation::WithExpression& url_) :
	ProcessorBase(logger, url_.second),
	url(url_),
	builder(cppgen::Base::OutputType::AddTabs)
{
	jassert(Types::Helpers::getValidCppVariableName(url.first) == url.first);
}

String CommandLineCodeBuilder::getMessagePrefix() const
{
	return "codegen";
}

void CommandLineCodeBuilder::addParameter(const String& id, const String& code)
{
	jassert(!flushed);
	scriptnode::parameter::pod data;
	data.setId(id);
	data.index = parameters.size();
	data.ok = true;
	parameters.push_back({ data, code });
}

void CommandLineCodeBuilder::addInitCode(const String& initCode)
{
	jassert(!flushed);
	initCodeLines.add(initCode);
}

void CommandLineCodeBuilder::setBody(CallbackId id, const String& code)
{
	jassert(!flushed);
	functionBodies[id] = code;
}

void CommandLineCodeBuilder::setDisableBody(CallbackId id)
{
	jassert(!flushed);
	functionBodies[id] = "omit";
}

void CommandLineCodeBuilder::setWrapNodeTemplate(bool shouldWrap)
{
	wrapNodeTemplate = shouldWrap;
}

SnexCallableObjectBase::CreateData CommandLineCodeBuilder::makeCreateData()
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

std::unique_ptr<SnexSession::CodeProvider> CommandLineCodeBuilder::makeCodeProvider()
{
	flush();
	auto code = builder.toString();

	std::unique_ptr<SnexSession::CodeProvider> cp;
	cp.reset(new SnexSession::RawStringProvider(code, url.second.uri, url.first));
	return std::move(cp);
}

void CommandLineCodeBuilder::addCode(CallbackId id, const String& code)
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

void CommandLineCodeBuilder::flush()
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

bool CommandLineCodeBuilder::isOptional(CallbackId id)
{
	return id == CallbackId::setExternalData ||
		id == CallbackId::handleModulation;
}

String CommandLineCodeBuilder::getPrototype(CallbackId id)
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

} // namespace cli
} // namespace snex