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

AudioCallbackSimulator::AudioCallbackSimulator(UriErrorLogger& logger_, const UriLocation& fileUri_, const AudioSampleBuffer& testSignal_, const var& eventData_, double sampleRate_, bool polyphonic) :
	ProcessorBase(logger_, fileUri_),
	sampleRate(sampleRate_),
	testSignal(testSignal_),
	eventData(eventData_),
	polyHandler(polyphonic)
{}

PrepareSpecs AudioCallbackSimulator::getPrepareSpecs(int maxBlockSize) const
{
	if (maxBlockSize == -1)
		maxBlockSize = 400;

	PrepareSpecs ps;
	ps.sampleRate = sampleRate;
	ps.numChannels = testSignal.getNumChannels();
	ps.blockSize = maxBlockSize;
	ps.voiceIndex = const_cast<PolyHandler*>(&polyHandler);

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

				eventFunction(events[i]);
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
	ProcessorBase(logger_, fileUri_)
{
	currentState = UriError::SourceType::Include;

	auto code = logger.getUriContent(fileUri.uri);

	if (!code.first)
	{
		logError("Can't load file " + fileUri.uri);
		return;
	}

	currentState = UriError::SourceType::Compilation;

	engine.registerNativeObject("Signal", TestSignalGenerator::create());
	auto r = engine.execute(code.second);

	if (r.failed())
	{
		logError(r.getErrorMessage());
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
		currentSimulator = new AudioCallbackSimulator(logger, fileUri, testSignal, var(), sampleRate, polyphonic);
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

CommandLineSession::CommandLineSession(UriErrorLogger& logger_, UriLocation& fileUri_, const String& backend, const StringArray& optimizations) :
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

bool CommandLineSession::compile(MetadataProviderBase& metadata)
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

	if (auto runner = dynamic_cast<CommandLineRunner*>(&logger))
		cd.rootDirectory = runner->getFile("");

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

} // namespace cli
} // namespace snex