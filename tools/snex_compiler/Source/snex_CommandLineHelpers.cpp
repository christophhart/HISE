#include "snex_CommandLineHelpers.h"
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

struct MetadataItem : public ReferenceCountedObject
{
	using Ptr = ReferenceCountedObjectPtr<MetadataItem>;
	using List = ReferenceCountedArray<MetadataItem>;

	enum class Key
	{
		id,
		defaultValue,
		type,
		description,
		example,
		optional
	};

	enum class DataType
	{
		Unknown,
		Integer,
		Double,
		String,
		Enum,
		Array,
		Signal,
		Nested
	};

	using InitList = std::initializer_list<std::pair<Key, var>>;

	MetadataItem(InitList&& initValues)
	{
		for (const auto& iv : initValues)
			parse(iv);
	}

	static Ptr create(InitList&& initValues)
	{
		return new MetadataItem(std::move(initValues));
	}

	void parse(const std::pair<Key, var>& keyvalue)
	{
		switch (keyvalue.first)
		{
		case Key::id:			id = Identifier(keyvalue.second.toString()); break;
		case Key::defaultValue: defaultValue = keyvalue.second;				 break;
		case Key::type:			parseType(keyvalue.second, &type);			 break;
		case Key::example:		example = keyvalue.second.toString();		 break;
		case Key::description:  description = keyvalue.second.toString().trim(); 
								if (!description.endsWithChar('.'))
									description << '.';
								break;
		case Key::optional:		optional = (bool)keyvalue.second; break;
		}
	}

	void parseType(const String& typeValue, DataType* target)
	{
		if (target == &type)
			typeString = typeValue;

		if (typeValue == "int")    *target = DataType::Integer;
		if (typeValue == "double") *target = DataType::Double;
		if (typeValue == "String") *target = DataType::String;
		if (typeValue == "Signal") *target = DataType::Signal;
		if (typeValue == "JSON")   *target = DataType::Nested;

		if (typeValue.startsWith("enum"))
		{
			*target = DataType::Enum;
			options = StringArray::fromTokens(typeValue.fromFirstOccurrenceOf("enum:", false, false), ",");
		};

		if (typeValue.startsWith("Array"))
		{
			*target = DataType::Array;
			auto elementValue = typeValue.fromFirstOccurrenceOf("[", false, false).upToLastOccurrenceOf("]", false, false);
			parseType(elementValue, &elementType);
		}
	}

	Result evaluate(const JavascriptEngine& engine)
	{
		auto value = engine.getRootObjectProperties()[id];

		if (value.isUndefined() || value.isVoid())
		{
			if (optional)
			{
				if (type == DataType::Array)
					evaluatedValue = var(Array<var>());
				if (type == DataType::Nested)
				{
					evaluatedValue = var(new DynamicObject());

					for (auto c : children)
						evaluatedValue.getDynamicObject()->setProperty(c->id, c->defaultValue);
				}
			}
			else
			{
				return Result::fail("required property " + id.toString());
			}
		}

		auto ok = evaluateType(value, type);

		if (ok.wasOk())
		{
			if (type == DataType::Nested)
			{

			}
			else
			{
				evaluatedValue = value;
			}
		}

		return Result::ok();
	}

	NamedValueSet& getProperties() const
	{
		jassert(type == DataType::Nested);
		return evaluatedValue.getDynamicObject()->getProperties();
	}

	Array<var>& getArray() const
	{
		jassert(type == DataType::Array);
		return *evaluatedValue.getArray();
	}

	Result checkIfType(DataType expected, DataType valueType) const
	{
		if (valueType != expected)
			return Result::fail("wrong type. Expected: " + typeString);
		else
			return Result::ok();
	}

	Result evaluateType(const var& value, DataType expected) const
	{
		if (value.isString())
		{
			if (expected == DataType::String)
				return Result::ok();
			if (expected == DataType::Enum)
			{
				if (options.contains(value.toString()))
					return Result::ok();
				else
					return Result::fail("invalid option: " + value.toString() + ". Available: " + options.joinIntoString(","));
			}
		}

		if (value.getDynamicObject() != nullptr)
			return checkIfType(expected, DataType::Nested);

		if (value.isArray())
		{
			if (expected == DataType::Array)
				return Result::ok();
			if (expected == DataType::Signal)
			{
				for (const auto& v : *value.getArray())
				{
					auto ok = evaluateType(v, DataType::Double);

					if (!ok.wasOk())
						return ok;
				}

				return Result::ok();
			}
		}

		if (value.isBuffer())
			return checkIfType(expected, DataType::Signal);
		if (value.isDouble())
			return checkIfType(expected, DataType::Double);
		if (value.isBool() || value.isInt() || value.isInt64())
			return checkIfType(expected, DataType::Integer);

		return checkIfType(expected, DataType::Unknown);
	}

	MetadataItem* addProperty(InitList&& d)
	{
		jassert(type == DataType::Nested || elementType == DataType::Nested);
		children.add(new MetadataItem(std::move(d)));
		return children.getLast();
	}

	struct FormattingOptions
	{
		int intendLevel = 0;
		bool printComments = true;
		DataType elementType = DataType::Nested;

		bool isRoot() const { return intendLevel == 0; }

		FormattingOptions nested() const
		{
			auto copy = *this;
			copy.intendLevel += 2;
			return copy;
		}

		FormattingOptions withElementType(DataType et)
		{
			auto copy = *this;
			copy.elementType = et;
			return copy;
		}
	};

	String toHelpString(FormattingOptions o)
	{
		String s;
		String nl = "\n";

		for (int i = 0; i < o.intendLevel; i++)
			nl << " ";

		s << nl;
		

		if (o.isRoot())
		{
			if (o.printComments)
			{
				s << "/** " << description << nl;
				s << "    " << "type: " << typeString;
				if (optional)
					s << ", [optional]";
				s << nl << "*/" << nl;
			}

			s << "var " << id << " = ";
		}
		else if (o.elementType != DataType::Nested)
		{
			if (o.printComments)
			{
				s << "// " << description;
				s << " (" << typeString << ")";

				if (optional)
					s << " [optional]";
				s << nl;
			}
				
			
			
			s << id.toString() << ": ";
			
			if (example.isNotEmpty())
				s << example;
			else
				s << (defaultValue.isString() ? defaultValue.toString().quoted() : defaultValue.toString());
		}

		if (type == DataType::Nested || elementType == DataType::Nested)
		{
			auto nestedElement = elementType == DataType::Nested;

			s << (!nestedElement ? "{" : "[");

			int idx = 0;

			for (auto c : children)
			{
				s << c->toHelpString(o.nested().withElementType(elementType));
				
				if(children.getLast().get() != c)
					s << ",";
			}
				
			s << nl << (!nestedElement ? "}" : "]");
		}
		else if (type == DataType::Array)
		{
			s << "[]";
		}

		if (o.isRoot())
			s << ";";
		
		return s;
	}

	Identifier id;
	var defaultValue;

	String description;
	String example;
	DataType type;
	String typeString;
	DataType elementType;
	StringArray options;
	bool optional;

	List children;

	var evaluatedValue;
};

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

	parseRuntimeCallables();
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
	using K = MetadataItem::Key;

	auto ar = MetadataItem::create({{ K::id, "Tests" },{ K::type, "Array[String]" }, { K::optional, true },
		{ K::description, "A list of test names that are resolved when using Console.expect(index)" }});

	auto ts = MetadataItem::create({ { K::id, "TestSignal" }, { K::type, "JSON" },{ K::optional, false },
		{ K::description, "The input signal that will be processed" } });
	{
		ts->addProperty({ { K::id, "file" },{ K::type, "String" },{ K::defaultValue, "" },
		{ K::description, "the filename to load. Either absolute path or relative to this file." }});

		ts->addProperty({ { K::id, "sampleRate" },{ K::type, "double" },{ K::defaultValue, 44100.0 },
		{ K::description, "The sample rate to use for the test signal (will also be the processing sample rate)." }});

		ts->addProperty({ { K::id, "data" },{ K::type, "Array[Signal]" },
		{ K::defaultValue, TestSignalGenerator::defaultSignal() },
		{ K::example, "[Signal.sine(44100, 440, 0.5, 0, 44100), Signal.sine(44100, 440, 0.5, 0, 44100)]" },
		{ K::description, "A list of channels with audio data" } });
	}

	metadataScheme.add(ar.get());
	metadataScheme.add(ts.get());

	auto ok = ar->evaluate(engine);
	ok = ts->evaluate(engine);

	DBG(ar->toHelpString({}));

	DBG(ts->toHelpString({}));

	metadataScheme.add(AudioCallbackSimulator::Event::createMetadata());

	auto sr = (double)ts->getProperties()["sampleRate"];

	const auto& rv = engine.getRootObjectProperties();

	if (auto ts = rv["Tests"].getArray())
	{
		for (auto& v : *ts)
		{
			testNames.add(v.toString());
		}

		logMessage("found " + String(testNames.size()) + " test definitions");
	}

	eventList = AudioCallbackSimulator::Event::fromJSON(rv["Events"]);

	if (auto ts = rv["TestSignal"].getDynamicObject())
	{
		auto filePath = ts->getProperty("file").toString();

		if (filePath.isNotEmpty())
		{
			auto f = File(fileUri.uri).getSiblingFile(filePath);

			double unused;
			testSignal = hlac::CompressionHelpers::loadFile(File(f), unused, &sampleRate);
			logMessage("loaded " + f.getFullPathName() + " as test signal");
			return;
		}

		sampleRate = ts->getProperty("sampleRate");

		if (sampleRate == 0.0)
		{
			logError("TestSignal needs `sampleRate` property");
		}

		auto channels = ts->getProperty("data");

		auto numChannels = channels.size();

		if (numChannels == 0)
		{
			logError("TestSignal.data needs to be an array of channels");
			return;
		}

		auto channelArray = channels.getArray();

		int numSamples = -1;

		for (auto& ch : *channelArray)
		{
			auto* buffer = ch.getBuffer();
			if (buffer == nullptr && ch.getArray() == nullptr)
			{
				logError("TestSignal.data channels must be arrays or VariantBuffers");
				return;
			}

			auto thisNumSamples = buffer != nullptr ? buffer->size : ch.size();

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
		{
			for (int i = 0; i < numSamples; i++)
			{
				const auto& channel = (*channelArray)[c];
				auto* buffer = channel.getBuffer();
				testSignal.setSample(c, i, buffer != nullptr ? (*buffer)[i] : (float)channel[i]);
			}
		}

		logMessage("created synthesised test signal. numChannels: " + String(numChannels) + " numSamples: " + String(numSamples) + " sampleRate: " + String(sampleRate));
		return;
	}

	logMessage("no test signal found");
}

void StockJavascriptRuntimeCallable::parseRuntimeCallables()
{
	const auto& rv = engine.getRootObjectProperties();

	using K = MetadataItem::Key;

	auto av = MetadataItem::create({ { K::id, "RuntimeCallables" },{ K::type, "Array[JSON]" },{ K::optional, true },
	{ K::description, "A list of Javascript functions that will be registered as callables in SNEX" }});

	auto funcItem = av->addProperty({ { K::id, "FunctionObject" }, { K::type, "JSON" }, { K::optional, false },
	{ K::description, "One JSON object per registered callable function" },
	});

	funcItem->addProperty({ { K::id, "signature" },{ K::optional, false },{ K::type, "String" },
		{ K::example, String("void Console.print(double, int)").quoted() },
		{ K::description, "The function signature with class and method name" }});

	funcItem->addProperty({ { K::id, "callback" },{ K::optional, false },{ K::type, "Function" },
		{ K::example, "function(value1, value2) { return value1 + value2; }"},
		{ K::description, "The Javascript function that is executed with the given signature" } });

	DBG(av->toHelpString({}));

	

	metadataScheme.add(av.get());

	

	if (auto fun = rv["RuntimeCallables"].getDynamicObject())
	{
		for (auto& classObject : fun->getProperties())
		{
			Identifier classId = classObject.name;

			if (auto methodList = classObject.value.getDynamicObject())
			{
				for (auto& method : methodList->getProperties())
				{
					Identifier methodName = method.name;

					auto sig = method.value["signature"].toString();
					auto cb = method.value["callback"];
					bool realtimeSafe = method.value.getProperty("realtimeSafe", true);

					auto classDotMethod = classId.toString() + "." + methodName.toString();

					if (sig.isEmpty())
					{
						logError(classDotMethod + "() requires `signature`");
						return;
					}

					if (auto ps = Callable::parseSignature(sig))
					{
						SnexCallableObjectBase::RuntimeCallable rb;
						rb.classId = classId;
						rb.methodName = methodName;
						rb.realtimeSafe = realtimeSafe;
						rb.callback.fillSignature(ps);

						rb.callback.callback = [this, cb](const var::NativeFunctionArgs& a) -> var
						{
							auto r = Result::ok();
							auto rv = engine.callFunctionObject(new DynamicObject(), cb, a, &r);

							if (!r.wasOk())
							{
								logError(r.getErrorMessage());
							}

							return rv;
						};

						logMessage("Added runtime callable " + rb.getFunctionSignature());
						callables.push_back(rb);
					}
					else
					{
						logError(classDotMethod + "(): can't parse signature " + sig.quoted('`'));
						return;
					}
				}
			}
		}
	}

	logMessage(String(callables.size()) + " runtime callable(s) created");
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



var AudioCallbackSimulator::Event::createMetadata()
{
	using K = MetadataItem::Key;
	auto av = MetadataItem::create({{ K::id, "EventList" }, { K::type, "Array[JSON]" },
		{ K::description, "A list of events that will be injected into the processing stream" }
	});

	auto e = av->addProperty({ { K::id, "HiseEvent" },{ K::optional, true },{ K::type, "JSON" },
	{ K::description, "A JSON object that defines the event to be sequenced" }});

	String options = "enum:Parameter,NoteOn,NoteOff,Controller";

	e->addProperty({ { K::id, "Type" },{ K::type, options },
		{ K::description, "The event type of the MIDI message"},
		{ K::optional, false },{ K::defaultValue, "NoteOn" } });


	auto pe = av->addProperty({ { K::id, "ParameterEvent" },{ K::optional, true },{ K::type, "JSON" },
	{ K::description, "A JSON object that defines the event to be sequenced" } });

	pe->addProperty({ { K::id, "Type" },{ K::type, options },
		{ K::description, "The event type either `Parameter` or one of the HiseEvent type names." },
		{ K::optional, true },{ K::defaultValue, "Parameter" }});
	pe->addProperty({ { K::id, "Index" },{ K::type, "int" },
		{ K::description, "The parameter index that is called."},
		{ K::defaultValue, 0 },
		{ K::optional, false } });
	pe->addProperty({ { K::id, "Timestamp" },{ K::type, "int" },
		{ K::description, "the sample position where the event will be injected. This is sample accurate."},
		{ K::optional, false },{ K::defaultValue, 512 } });
	pe->addProperty({ { K::id, "Value" },{ K::type, "double" },
		{ K::description, "The value that will be sent."},
		{ K::optional, false },{ K::defaultValue, 1.0 } });

	DBG(av->toHelpString({}));

	return var(av.get());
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

	struct Sorter
	{
		static int compareElements(const Event& e1, const Event& e2)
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
	return eventList;
}

} // namespace cli
} // namespace snex