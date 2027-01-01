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

ValidatedJSON AudioCallbackSimulator::Event::createHiseEventsScheme()
{
	using K = ValidatedJSON::MetadataItem::Key;
	ValidatedJSON av({
		{ K::id, "HiseEvents" },
		{ K::optional, true },
		{ K::type, "Array[JSON]" },
		{ K::description, "MIDI events, in declaration order after parameter changes at the same sample" }
		});

	auto e = av.addProperty({
		{ K::id, "HiseEvent" },
		{ K::optional, true },
		{ K::type, "JSON" },
		{ K::description, "A JSON object that defines the event to be sequenced" }
		});

	e.addProperty({
		{ K::id, "Type" },
		{ K::type, "enum:NoteOn,NoteOff,Controller" },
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
		{ K::description, "The note (or controller) number from 0-127" },
		{ K::defaultValue, 64 },
		{ K::optional, false }
		});

	e.addProperty({
		{ K::id, "Value" },
		{ K::type, "int" },
		{ K::description, "The velocity or controller value from 0-127" },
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
		{ K::defaultValue, 0 },
		{ K::optional, true }
		});

	return av;
}

ValidatedJSON AudioCallbackSimulator::Event::createValueEventsScheme(const String& exampleId, Kind kind)
{
	using K = ValidatedJSON::MetadataItem::Key;
	const bool cable = kind == Kind::GlobalCable;
	ValidatedJSON av({
		{ K::id, cable ? "GlobalCableEvents" : "ParameterEvents" },
		{ K::optional, true },
		{ K::type, "Array[JSON]" },
		{ K::description, cable ? "Cable changes after parameters and before MIDI at the same tick"
		                        : "Parameter changes before cables and MIDI at the same tick" }
	});

	auto pe = av.addProperty({
		{ K::id, cable ? "GlobalCableEvent" : "ParameterEvent" },
		{ K::type, "JSON" },
		{ K::description, "A value change at an absolute sample position" }
	});

	pe.addProperty({
		{ K::id, "ID" },
		{ K::type, "String" },
		{ K::description, cable ? "Cable ID; undeclared cables start at zero." : "Parameter ID from #parameters." },
		{ K::defaultValue, exampleId },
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
		{ K::type, "int|double" },
		{ K::description, "The value that will be sent." },
		{ K::optional, false },
		{ K::defaultValue, 1.0 }
		});

	return av;
}

static bool isMetadataInteger(const var& value, int minimum, int maximum)
{
	if (!value.isInt() && !value.isInt64() && !value.isDouble())
		return false;
	auto number = (double)value;
	return number >= minimum && number <= maximum && std::floor(number) == number;
}

Result AudioCallbackSimulator::Event::appendEvents(const ValidatedJSON& list, Array<Event>& eventList)
{
	const bool parameters = list.getRootId() == Identifier("ParameterEvents");
	const bool cable = list.getRootId() == Identifier("GlobalCableEvents");
	for (int i = 0; i < list.size(); ++i)
	{
		const auto prefix = list.getRootId().toString() + "[" + String(i) + "]: ";
		auto entry = list[i];
		if (!entry.wasOk())
			return Result::fail(prefix + entry.getResult().getErrorMessage());

		const auto& obj = entry.getVarValue();
		auto timestamp = obj.getProperty("Timestamp", 0);
		auto value = obj["Value"];
		if (!isMetadataInteger(timestamp, 0, 0x0fffffff))
			return Result::fail(prefix + "Invalid sample timestamp");
		if (!(value.isInt() || value.isInt64() || value.isDouble()) || !std::isfinite((double)value))
			return Result::fail(prefix + "Expected a numeric Value");

		if (parameters || cable)
		{
			if (!obj["ID"].isString() || obj["ID"].toString().trim().isEmpty())
				return Result::fail(prefix + (cable ? "Expected a non-empty cable ID" : "Expected a non-empty parameter ID"));
			eventList.add(Event(cable ? Kind::GlobalCable : Kind::Parameter,
				ValueEvent{ obj["ID"].toString(), i, -1, (int)timestamp, (double)value }));
		}
		else
		{
			auto number = obj["Number"];
			auto channel = obj.getProperty("Channel", 1);
			auto transpose = obj.getProperty("TransposeAmount", 0);
			if (!isMetadataInteger(number, 0, 127) || !isMetadataInteger(value, 0, 127)
			    || !isMetadataInteger(channel, 1, 16) || !isMetadataInteger(transpose, -128, 127))
				return Result::fail(prefix + "Invalid MIDI number, value, channel or transpose");
			auto he = HiseEvent::createFromJSON(obj);
			he.setTransposeAmount((int)transpose);
			eventList.add(Event(he));
		}
	}

	return Result::ok();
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

AudioCallbackSimulator::AudioCallbackSimulator(UriErrorLogger& logger_, const UriLocation& fileUri_,
                                               const AudioSampleBuffer& testSignal_, double sampleRate_, int oversampling_) :
	ProcessorBase(logger_, fileUri_),
	testSignal(testSignal_),
	sampleRate(sampleRate_),
	oversampling(oversampling_)
{}

PrepareSpecs AudioCallbackSimulator::getPrepareSpecs(int maxBlockSize)
{
	if (maxBlockSize == -1)
		maxBlockSize = 400;

	PrepareSpecs ps;
	ps.sampleRate = sampleRate;
	ps.numChannels = testSignal.getNumChannels();
	blockSize = maxBlockSize;
	ps.blockSize = maxBlockSize;
	ps.voiceIndex = polyHandler;

	return ps;
}

void AudioCallbackSimulator::forEachBlock(int requestedSize, const std::function<void(ProcessDataDyn&)>& audioCallback)
{
	const int length = testSignal.getNumSamples();
	jassert(blockSize > 0);
	int nextEvent = 0;
	int chunks = 0;
	double total = 0.0, peak = 0.0;
	const bool tracing = traceFile != File();
	std::vector<Timing> timings;
	if (tracing)
	{
		// Frame mode batches 512 samples. Random blocks have at least 16 samples.
		const int minimum = requestedSize == 1 ? 512 : requestedSize == -1 ? 16 : requestedSize;
		timings.reserve(2 * (size_t(length / minimum) + 1) + events.size());
	}

	while (processPosition < length)
	{
		int numSamples = requestedSize == 1 ? 512 : requestedSize;
		if (requestedSize == -1)
		{
			constexpr int first = (16 + HISE_EVENT_RASTER - 1) / HISE_EVENT_RASTER;
			constexpr int last = 400 / HISE_EVENT_RASTER;
			numSamples = random.nextInt({ first, last + 1 }) * HISE_EVENT_RASTER;
		}
		const int end = processPosition + jmin(numSamples, length - processPosition);

		const auto hostIndex = timings.size();
		if (tracing)
			timings.push_back({ true, processPosition, end - processPosition, 0.0 });
		const double hostStart = tracing ? Time::getMillisecondCounterHiRes() : 0.0;

		auto processChunk = [&](int num)
		{
			for (auto provider : modulators)
				provider->loadWindow(processPosition, num, oversampling);
			auto pd = getNextBlock(num);

			const double start = enableProfiling ? Time::getMillisecondCounterHiRes() : 0.0;
			{
				PolyHandler::ScopedVoiceSetter svs(*polyHandler, 0);
				audioCallback(pd);
			}
			if (enableProfiling)
			{
				const double us = (Time::getMillisecondCounterHiRes() - start) * 1000.0;
				const double load = us * sampleRate / (1.0e6 * num);
				total += load;
				peak = jmax(peak, load);
				++chunks;
				if (tracing)
					timings.push_back({ false, processPosition, num, us });
			}

			bumpChannelPointers(pd.getNumSamples());
		};

		// Keep the host block end fixed while splitting at absolute event positions.
		while (nextEvent < events.size() && events.getReference(nextEvent).getTimestamp() < end)
		{
			auto event = events.getReference(nextEvent++);
			const auto count = event.getTimestamp() - processPosition;
			if (count > 0)
				processChunk(count);

			// Note-on reads the first control sample synchronously, before the next process call.
			if (event.kind == Event::Kind::Midi && event.hiseEvent.isNoteOn())
				for (auto provider : modulators)
					provider->loadWindow(processPosition, 1, oversampling);

			if (event.kind != Event::Kind::Midi)
			{
				PolyHandler::ScopedAllVoiceSetter svs(*polyHandler);
				if (event.kind == Event::Kind::GlobalCable)
					cables[event.change.targetIndex]->broadcast(event.change.value);
				else
					eventFunction(event);
			}
			else
			{
				PolyHandler::ScopedVoiceSetter svs(*polyHandler, 0);
				event.hiseEvent.setTimeStamp(0); // Already split at the event.
				eventFunction(event);
			}
		}
		processChunk(end - processPosition);
		if (tracing)
			timings[hostIndex].elapsedUs = (Time::getMillisecondCounterHiRes() - hostStart) * 1000.0;
	}

	if (tracing)
		writeTrace(timings);

	if (chunks > 0)
	{
		String msg;
		msg << "profiling result: " << String(chunks) << " blocks processed. ";
		msg << "Avg: " + String(total / chunks * 100.0, 2) << "%, ";
		msg << "Peak: " + String(peak * 100.0, 2) << "%";
		logMessage(msg);
	}
}

var AudioCallbackSimulator::createReplayMetadata() const
{
	DynamicObject::Ptr data = new DynamicObject();
	data->setProperty("SampleRate", sampleRate);
	data->setProperty("BlockSize", blockSize);
	data->setProperty("NumChannels", testSignal.getNumChannels());
	data->setProperty("NumSamples", testSignal.getNumSamples());
	data->setProperty("EventRaster", HISE_EVENT_RASTER);

	Array<var> parameters, midi, cableEvents;
	for (const auto& event : events)
	{
		if (event.getTimestamp() >= testSignal.getNumSamples())
			break;

		DynamicObject::Ptr item = new DynamicObject();
		item->setProperty("Timestamp", event.getTimestamp());
		if (event.kind != Event::Kind::Midi)
		{
			item->setProperty("ID", event.change.id);
			item->setProperty("Value", event.change.value);
			(event.isParameterEvent() ? parameters : cableEvents).add(var(item.get()));
		}
		else
		{
			const auto& e = event.hiseEvent;
			item->setProperty("Type", e.getTypeAsString());
			item->setProperty("Channel", e.getChannel());
			item->setProperty("Number", e.getNoteNumber());
			item->setProperty("Value", e.getControllerValue());
			item->setProperty("TransposeAmount", e.getTransposeAmount());
			midi.add(var(item.get()));
		}
	}
	DynamicObject::Ptr providers = new DynamicObject();
	if (!cables.isEmpty())
	{
		DynamicObject::Ptr initial = new DynamicObject();
		for (auto cable : cables)
			initial->setProperty(Identifier(cable->id), cable->initial);
		providers->setProperty("GlobalCables", var(initial.get()));
		data->setProperty("GlobalCableEvents", var(cableEvents));
	}
	for (auto provider : modulators)
	{
		const bool pitch = provider->hash == scriptnode::modulation::config::PitchModulation;
		Array<var> entries;
		int index = -1;
		for (const auto& query : provider->signal.modValueFunctions)
		{
			++index;
			if (query.first == nullptr) continue;
			auto& timeline = *static_cast<Modulator::Slot*>(query.first)->timeline;
			Array<var> samples;
			samples.ensureStorageAllocated(timeline.size);
			for (int i = 0; i < timeline.size; ++i)
				samples.add((double)timeline.begin()[i]);
			if (pitch)
				providers->setProperty("PitchModulation", var(std::move(samples)));
			else
			{
				DynamicObject::Ptr entry = new DynamicObject();
				entry->setProperty("index", index);
				entry->setProperty("signal", var(std::move(samples)));
				entries.add(var(entry.get()));
			}
		}
		if (!pitch)
			providers->setProperty(provider->hash == 1 ? "GlobalModulators" : "ExtraModulators", var(std::move(entries)));
	}
	if (hasModulation() || !cables.isEmpty())
		data->setProperty("RuntimeTargets", var(providers.get()));
	data->setProperty("ParameterEvents", var(parameters));
	data->setProperty("HiseEvents", var(midi));
	return var(data.get());
}

Result AudioCallbackSimulator::writeOutputSignal(const File& outputFile, bool jsonOutput,
                                                double oversampleFactor, bool exportMetadata)
{
	if (auto ok = outputFile.getParentDirectory().createDirectory(); ok.failed())
		return ok;

	auto realFile = outputFile.getNonexistentSibling();

	auto result = createResult(oversampleFactor, false);
	if (exportMetadata)
	{
		if (!realFile.hasFileExtension("wav"))
			return Result::fail("--export-metadata requires a WAV output");

		auto sidecar = realFile.withFileExtension("json");
		if (projectRoot != File())
			sidecar = ProjectContext(projectRoot).resolve(sidecar.getFileName(), ProjectContext::Resource::Replay);
		if (auto ok = sidecar.getParentDirectory().createDirectory(); ok.failed())
			return ok;
		if (sidecar.exists())
			return Result::fail("Metadata destination already exists: " + sidecar.getFullPathName());

		TemporaryFile audio(realFile);
		{
			WavAudioFormat wav;
			auto stream = audio.getFile().createOutputStream();
			if (!stream || !stream->openedOk())
				return Result::fail("Cannot open WAV: " + realFile.getFullPathName());

			std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(), sampleRate,
			                                         testSignal.getNumChannels(), 32, {}, 0));
			if (!writer)
				return Result::fail("Cannot create float WAV writer");
			stream.release();
			if (!writer->writeFromAudioSampleBuffer(testSignal, 0, testSignal.getNumSamples()) || !writer->flush())
				return Result::fail("Cannot write WAV: " + realFile.getFullPathName());
		}
		if (!audio.overwriteTargetFileWithTemporary())
			return Result::fail("Cannot publish WAV: " + realFile.getFullPathName());
		if (!sidecar.replaceWithText(JSON::toString(createReplayMetadata(), false, 17)))
		{
			realFile.deleteFile();
			return Result::fail("Cannot write metadata: " + sidecar.getFullPathName());
		}
		result.getDynamicObject()->setProperty("metadataFile", sidecar.getFullPathName());
	}
	else
		hlac::CompressionHelpers::dump(testSignal, realFile.getFullPathName(), sampleRate, 24);

	result.getDynamicObject()->setProperty("outputFile", realFile.getFullPathName());

	if (jsonOutput)
	{
		auto info = UriError::info(getMessagePrefix() + ": output signal");
		info.metadata = result;
		logger.logUriError(UriError::SourceType::Diagnostics, info);
	}
	else
		logMessage("processed signal properties: \n" + JSON::toString(result));
	return Result::ok();
}

var AudioCallbackSimulator::createResult(double oversampleFactor, bool includeAudio) const
{
	DynamicObject::Ptr obj = new DynamicObject();
	obj->setProperty("numChannels", testSignal.getNumChannels());
	obj->setProperty("numSamples", testSignal.getNumSamples());
	obj->setProperty("sampleRate", sampleRate);
	
	obj->setProperty("processingRate", sampleRate * oversampleFactor);
	obj->setProperty("blockSize", includeAudio ? blockSize : roundToInt(blockSize * oversampleFactor));
	obj->setProperty("processingBlockSize", roundToInt(blockSize * oversampleFactor));

	Array<var> channelData, audio;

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
		auto magnitude = testSignal.getMagnitude(i, 0, ns);
		auto rms = testSignal.getRMSLevel(i, 0, ns);
		ch->setProperty("magnitude", includeAudio ? var(magnitude) : var(gain2db(magnitude)));
		ch->setProperty("rms", includeAudio ? var(rms) : var(gain2db(rms)));
		ch->setProperty(includeAudio ? "peakRange" : "peak-range", range2var(testSignal.findMinMax(i, 0, ns)));
		channelData.add(var(ch.get()));
		if (includeAudio)
		{
			auto* buffer = new VariantBuffer(ns);
			FloatVectorOperations::copy(buffer->begin(), testSignal.getReadPointer(i), ns);
			audio.add(buffer);
		}
	}

	obj->setProperty("channels", var(channelData));

	if (includeAudio)
		obj->setProperty("data", var(audio));
	return var(obj.get());
}

void AudioCallbackSimulator::setEnableProfiling(bool shouldBeEnabled, const File& trace)
{
	traceFile = trace;
	enableProfiling = shouldBeEnabled || trace != File();
}

bool AudioCallbackSimulator::resolveParameters(const scriptnode::ParameterDataList& parameters)
{
	StringArray ids;
	for (const auto& p : parameters)
		ids.add(p.info.getId());

	for (auto& event : events)
	{
		if (!event.isParameterEvent())
			continue;

		auto& p = event.change;
		p.targetIndex = ids.indexOf(p.id);
		if (p.targetIndex < 0 || ids.indexOf(p.id, false, p.targetIndex + 1) >= 0)
		{
			logError("ParameterEvents[" + String(p.eventIndex) + "]: " +
			         (p.targetIndex < 0 ? "Unknown" : "Ambiguous") + " parameter ID " + p.id.quoted() +
			         ". Available parameters: " + ids.joinIntoString(", "));
			return false;
		}
	}
	return true;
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

runtime_target::connection AudioCallbackSimulator::Cable::createConnection() const
{
	using namespace runtime_target;
	auto c = source_base::createConnection();
	c.connectFunction = [](source_base* source, target_base* target)
	{
		auto& cable = *static_cast<Cable*>(source);
		auto receiver = dynamic_cast<typed_target<double>*>(target);
		if (receiver == nullptr || !cable.targets.addIfNotAlreadyThere(receiver))
			return false;
		receiver->onValue(cable.current);
		return true;
	};
	c.disconnectFunction = [](source_base* source, target_base* target)
	{
		auto& list = static_cast<Cable*>(source)->targets;
		auto index = list.indexOf(dynamic_cast<typed_target<double>*>(target));
		if (index < 0) return false;
		list.remove(index);
		return true;
	};
	c.sendBackFunction = reinterpret_cast<void*>(+[](source_base* source, double value)
	{
		static_cast<Cable*>(source)->broadcast(value);
	});
	return c;
}

void AudioCallbackSimulator::Cable::broadcast(double value)
{
	current = value;
	for (auto target : targets)
		target->onValue(value); // Native senders suppress their own feedback.
}

runtime_target::RuntimeTarget AudioCallbackSimulator::Modulator::getType() const
{
	return hash == 1 ? runtime_target::RuntimeTarget::GlobalModulator
	                 : runtime_target::RuntimeTarget::ExternalModulatorChain;
}

runtime_target::connection AudioCallbackSimulator::Modulator::createConnection() const
{
	using namespace runtime_target;
	auto c = source_base::createConnection();
	c.connectFunction = [](source_base* source, target_base* target)
	{
		auto& m = *static_cast<Modulator*>(source);
		auto receiver = dynamic_cast<Target*>(target);
		if (!receiver || !m.targets.addIfNotAlreadyThere(receiver))
			return false;
		receiver->onValue(m.signal);
		return true;
	};
	c.disconnectFunction = [](source_base* source, target_base* target)
	{
		auto& m = *static_cast<Modulator*>(source);
		auto receiver = dynamic_cast<Target*>(target);
		if (!receiver || !m.targets.contains(receiver))
			return false;
		m.targets.removeFirstMatchingValue(receiver);
		receiver->onValue({});
		return true;
	};
	return c;
}

void AudioCallbackSimulator::Modulator::loadWindow(int start, int length, int oversampling)
{
	constexpr int factor = HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
	// Native nodes cache EventData pointers and wrap their cursor at *thisBlockSize.
	// For a raster that can split a control interval, keep the full continuous timeline instead.
	if (HISE_EVENT_RASTER * oversampling % factor == 0)
	{
		const auto offset = (int64)start * oversampling / factor;
		const int count = TestSignalGenerator::controlLength(length, oversampling);
		for (auto slot : slots)
		{
			slot->count = count;
			jassert(count <= (int)slot->window.size() && offset + count <= slot->timeline->size);
			FloatVectorOperations::copy(slot->window.data(), slot->timeline->begin() + offset, count);
		}
	}
}

Result AudioCallbackSimulator::addModulation(const var& targets)
{
	using namespace scriptnode::modulation;
	using K = ValidatedJSON::MetadataItem::Key;
	constexpr int factor = HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
	const int expected = TestSignalGenerator::controlLength(testSignal.getNumSamples(), oversampling);
	for (auto id : { "GlobalModulators", "ExtraModulators", "PitchModulation" })
	{
		const auto& entries = targets[id];
		const bool pitch = String(id) == "PitchModulation";
		if (!targets.hasProperty(id) || (!pitch && entries.size() == 0))
			continue;

		const int hash = pitch ? config::PitchModulation : String(id) == "ExtraModulators" ? config::CustomOffset : 1;
		auto provider = modulators.add(new Modulator(hash));
		provider->signal.sampleRate_cr = sampleRate * oversampling / factor;
		for (int i = 0; i < (pitch ? 1 : entries.size()); ++i)
		{
			auto prefix = String("RuntimeTargets.") + id + (pitch ? String() : "[" + String(i) + "]");
			const var index = pitch ? var(0) : entries[i]["index"];
			if (!isMetadataInteger(index, 0, NumMaxModulationSources - 1))
				return Result::fail(prefix + ": Invalid modulation index");
			auto& query = provider->signal.modValueFunctions[(int)index];
			if (query.first != nullptr)
				return Result::fail(prefix + ": Duplicate modulation index " + index.toString());

			ValidatedJSON buffer({ { K::id, "signal" }, { K::type, "Signal" } });
			buffer = pitch ? entries : entries[i]["signal"];
			if (!buffer.wasOk()) return Result::fail(prefix + ": Expected a control-rate signal");
			auto slot = provider->slots.add(new Modulator::Slot());
			slot->timeline = buffer.getBuffer();
			slot->count = slot->timeline->size;
			if (slot->count != expected)
				return Result::fail(prefix + ": Expected " + String(expected)
					+ " control samples, got " + String(slot->count));
			query.first = slot;
			query.second = [](Host* host, const HiseEvent&, bool)
			{
				auto& s = *static_cast<Modulator::Slot*>(host);
				EventData data;
				data.type = SourceType::TimeVariant;
				data.signal = s.window.empty() ? s.timeline->begin() : s.window.data();
				data.thisBlockSize = &s.count;
				return data;
			};
		}
	}
	return Result::ok();
}

void AudioCallbackSimulator::connectRuntimeTargets(scriptnode::SnexCallableObjectNode& node, bool add)
{
	for (auto provider : modulators)
	{
		if (add)
		{
			constexpr int factor = HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
			const int size = jmin(testSignal.getNumSamples(), blockSize == 1 ? 512 : blockSize);
			provider->signal.numSamples_cr = TestSignalGenerator::controlLength(size, oversampling);
			if (HISE_EVENT_RASTER * oversampling % factor == 0)
				for (auto slot : provider->slots)
					slot->window.resize((size_t)provider->signal.numSamples_cr);
			provider->loadWindow(0, size, oversampling);
		}
		node.connectToRuntimeTarget(add, provider->createConnection());
		jassert(add || provider->targets.isEmpty());
	}
	for (auto cable : cables)
	{
		node.connectToRuntimeTarget(add, cable->createConnection());
		jassert(add || cable->targets.isEmpty());
	}
}

Result AudioCallbackSimulator::setEvents(const Array<Event>& eventList, const var& runtimeTargets)
{
	events = eventList;
	auto ensureCable = [&](const String& id, double initial)
	{
		for (int i = 0; i < cables.size(); ++i)
			if (cables[i]->getRuntimeHash() == id.hashCode())
				return cables[i]->id == id ? i : -1;
		cables.add(new Cable(id, initial));
		return cables.size() - 1;
	};
	if (auto declarations = runtimeTargets["GlobalCables"].getDynamicObject())
	{
		for (const auto& entry : declarations->getProperties())
		{
			auto id = entry.name.toString();
			if (id.trim().isEmpty() || !std::isfinite((double)entry.value))
				return Result::fail("Invalid RuntimeTargets.GlobalCables entry: " + id);
			if (ensureCable(id, (double)entry.value) < 0)
				return Result::fail("Global cable hash collision: " + id);
		}
	}
	for (auto& event : events)
	{
		if (event.kind != Event::Kind::GlobalCable)
			continue;
		auto& p = event.change;
		p.targetIndex = ensureCable(p.id, 0.0);
		if (p.targetIndex < 0)
			return Result::fail("Global cable hash collision: " + p.id);
	}
	return addModulation(runtimeTargets);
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
		{ K::optional, true },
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
			{ K::description, "Slot index within this type (0-255). Sparse slots are allowed." },
			{ K::defaultValue, 0 },
			{ K::optional, true }
		});

		ed.addProperty({
			{ K::id, "file" },
			{ K::type, "String" },
			{ K::description, "AudioFile path relative to the metadata file or absolute. Omit data when set." },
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

static Result readSignalChannels(const ValidatedJSON& signal, AudioSampleBuffer& output, double& rate)
{
	rate = (double)signal["sampleRate"];
	if (!std::isfinite(rate) || rate <= 0.0)
		return Result::fail("Expected a positive sampleRate");

	auto data = signal["data"];
	if (data.size() == 0 || data.size() > NUM_MAX_CHANNELS)
		return Result::fail("Invalid channel count: " + String(data.size()));
	for (int c = 0; c < data.size(); ++c)
	{
		auto channel = data[c].getBuffer();
		if (channel == nullptr || channel->size == 0)
			return Result::fail("Empty channel: " + String(c));
		if (c == 0)
			output.setSize(data.size(), channel->size);
		else if (channel->size != output.getNumSamples())
			return Result::fail("Channel length mismatch at channel " + String(c));
		output.copyFrom(c, 0, channel->begin(), channel->size);
	}
	return Result::ok();
}

static File resolveMetadataAudio(const File& projectRoot, const File& root, const String& path)
{
	if (path.startsWith("{PROJECT_FOLDER}"))
		return ProjectContext(projectRoot).resolve(path, ProjectContext::Resource::Audio);

	return root.getChildFile(path);
}

Result AudioCallbackSimulator::addExternalData(const NamedValueSet& properties, const File& root)
{
	auto list = createExternalDataScheme();
	if (auto ok = list.evaluate(properties); ok.failed())
		return ok;

	for (int i = 0; i < list.size(); ++i)
	{
		auto ed = list[i];
		auto prefix = "ExternalData[" + String(i) + "]: ";

		if (!ed.wasOk())
			return Result::fail(prefix + ed.getResult().getErrorMessage());

		auto dt = (ExternalData::DataType)(int)ed["DataType"];
		auto index = properties["ExternalData"][i].getProperty("index", 0);
		if (!isMetadataInteger(index, 0, 255))
			return Result::fail(prefix + "Expected a slot index between 0 and 255");
		auto idx = (int)index;
		auto& entries = *slots[(int)dt];
		if (entries[idx] != nullptr)
			return Result::fail(prefix + "Duplicate slot " + String(idx));

		// The headless CLI starts without a message manager. Display buffer properties require
		// one at construction; the CLI entry point already drains and releases it on shutdown.
		if (dt == ExternalData::DataType::DisplayBuffer)
			MessageManager::getInstance();
		ComplexDataUIBase::Ptr ptr = ExternalData::create(dt);
		if (ptr == nullptr)
			return Result::fail(prefix + "Unsupported data type");
		auto file = ed["file"].toString();
		if (file.isNotEmpty() && (dt != ExternalData::DataType::AudioFile || ed["data"].size() != 0))
			return Result::fail(prefix + "file requires AudioFile and cannot be combined with data");
		if (auto sp = dynamic_cast<SliderPackData*>(ptr.get()))
		{
			auto bf = ed["data"][0].getBuffer();
			if (bf == nullptr || bf->size == 0)
				return Result::fail(prefix + "Missing slider pack data");
			Array<float> values;
			values.addArray(bf->begin(), bf->size);
			sp->setNumSliders(values.size());
			sp->setFromFloatArray(values, dontSendNotification);
		}
		else if (auto af = dynamic_cast<MultiChannelAudioBuffer*>(ptr.get()))
		{
			if (file.isNotEmpty())
			{
				auto path = resolveMetadataAudio(projectRoot, root, file);
				af->setProvider(new CommandLineDataProvider(root));
				if (!path.existsAsFile() || !af->fromBase64String(path.getFullPathName()) || af->isEmpty())
					return Result::fail(prefix + "Cannot load " + path.getFullPathName());
			}
			else
			{
				AudioSampleBuffer buffer;
				double rate = 0.0;
				if (auto ok = readSignalChannels(ed, buffer, rate); ok.failed())
					return Result::fail(prefix + ok.getErrorMessage());
				af->loadBuffer(buffer, rate, {});
			}
			if (!std::isfinite(af->sampleRate) || af->sampleRate <= 0.0)
				return Result::fail(prefix + "Invalid source sample rate");
			logMessage(prefix + "AudioFile slot " + String(idx) + ": " + String(af->getBuffer().getNumSamples())
			           + " samples at " + String(af->sampleRate) + " Hz");
		}
		while (entries.size() < idx)
			entries.add(nullptr);
		entries.set(idx, ptr);
	}
	return Result::ok();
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

void AudioCallbackSimulator::writeTrace(const std::vector<Timing>& timings)
{
	FileOutputStream stream(traceFile);
	if (stream.openedOk())
	{
		stream << "kind,position,length,elapsed_us\n";
		for (const auto& t : timings)
		{
			stream << (t.host ? "host," : "chunk,") << String(t.position) << "," << String(t.length)
			       << "," << String(t.elapsedUs, 6) << "\n";
		}
		stream.flush();
	}
	if (stream.getStatus().failed())
		logError("Cannot write profiling trace: " + traceFile.getFullPathName());
}



// Generated by RuntimeCallable::writeList. Check the fallback used without Javascript against live bindings.
static const char exportedCallables[] =
	"291.RFv.....BF..E41Yo4VY.3xYkQWUvQWZsUF.5P1a0IFakgRJ.LnfADvPu41buwVY.3BbxklazAfN18VZjgBYuUmXrUVJ.Lnf"
	"ADvPu41buwVY.3BbxklazAfN18VZjgRZtQWJ.LnfADvPu41buwVY.3BbxklazAfN18VZjghYr8VXzkB.CJX.ALzatM2arUF.tTFd"
	"vU1XzUTb0EFayAfN18VZjgBYuUmXrUFKfP1a0IFakwBHo4Fco.vfBFP.C8lay8FakAfKkgGbkMFc.nicukFYnjlazwBHo4Fco.vf"
	"BFP.C8lay8FakAfKjUWavAfN18VZjgRJ.LnfADvPu41buwVY.3BY00FbBUmYlUlb.nicukFYnjlazwBHhw1aisVJ.L3j";

StockJavascriptRuntimeCallable::StockJavascriptRuntimeCallable(const UriLocation& fileUri_, UriErrorLogger& logger_,
                                                             const File& root, const String& code,
                                                             std::map<int, String> names, const var& definitions,
                                                             int oversampling_, const File& projectRoot_) :
	ProcessorBase(logger_, fileUri_),
	projectRoot(projectRoot_),
	resourceRoot(root),
	oversampling(oversampling_),
	lastResult(Result::ok()),
	testNamesFromEnum(std::move(names))
{
	currentState = UriError::SourceType::Compilation;

	formats.registerBasicFormats();
	engine.registerNativeObject("Preprocessors", definitions.getDynamicObject());
	for (auto api : registerJavascriptApi(this))
	{
		auto object = api.createNativeObject();
		if (object == nullptr)
		{
			lastResult = Result::fail("Invalid Javascript API: " + api.getRootId().toString());
			logError(lastResult.getErrorMessage());
			return;
		}
		engine.registerNativeObject(api.getRootId(), object.get());
	}
	lastResult = engine.execute(code);

	if (lastResult.failed())
	{
		logError(lastResult.getErrorMessage());
		return;
	}

	currentState = UriError::SourceType::Diagnostics;

	parseTestData();
	for (const auto& pending : pendingWavs)
		dumpAudioFile(pending.first, *pending.second);
	pendingWavs.clear();

#if JUCE_DEBUG
	MemoryOutputStream mos;
	SnexCallableObjectBase::RuntimeCallable::writeList(internals, mos, ApiVersion);
	auto b64 = mos.getMemoryBlock().toBase64Encoding();
	if (b64 != exportedCallables)
		logError("Stale exportedCallables. Check ApiVersion and update the table: " + b64);
#endif

	currentState = UriError::SourceType::Runtime;
}

AudioCallbackSimulator::Ptr StockJavascriptRuntimeCallable::createAudioCallbackSimulator()
{
	UriErrorLogger::SimpleProfiler sp("create audio callback simulator");

	if (testSignal.getNumSamples() > 0)
	{
		currentSimulator = new AudioCallbackSimulator(logger, fileUri, testSignal, sampleRate, oversampling);
		currentSimulator->projectRoot = projectRoot;
		const auto& properties = engine.getRootObjectProperties();
		auto result = currentSimulator->setEvents(eventList, properties["RuntimeTargets"]);
		if (result.wasOk())
			result = currentSimulator->addExternalData(properties, resourceRoot);
		if (result.wasOk())
			return currentSimulator;
		logError(result.getErrorMessage());
	}
	else
		logError("Processing requires a non-empty TestSignal");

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

static void addAudioProperties(ValidatedJSON audio)
{
	using K = ValidatedJSON::MetadataItem::Key;
	audio.addProperty({ { K::id, "sampleRate" }, { K::type, "double" }, { K::description, "Sample rate in Hz" } });
	audio.addProperty({ { K::id, "numSamples" }, { K::type, "int" }, { K::description, "Samples per channel" } });
	audio.addProperty({ { K::id, "numChannels" }, { K::type, "int" }, { K::description, "Channel count" } });
	audio.addProperty({ { K::id, "data" }, { K::type, "Array[Signal]" },
		{ K::description, "Owned channel buffers in source order" } });
}

static ValidatedJSON createListenersScheme()
{
	using K = ValidatedJSON::MetadataItem::Key;
	ValidatedJSON listeners({ { K::id, "Listeners" }, { K::type, "JSON" }, { K::optional, true },
		{ K::description, "Optional simulator callbacks. Omit unused methods" } });
	auto listener = [&](const char* name, const char* description)
	{
		auto f = listeners.addProperty({ { K::id, name }, { K::type, "function" },
			{ K::optional, true }, { K::description, description } });
		f.setReturnType({ { K::type, "void" } });
		return f;
	};
	auto prepare = listener("onPrepare", "Called after preparation with the DSP processing specs");
	auto specs = prepare.addArgs({ { K::id, "specs" }, { K::type, "JSON" } });
	specs.addProperty({ { K::id, "sampleRate" }, { K::type, "double" }, { K::description, "Processing rate in Hz" } });
	specs.addProperty({ { K::id, "blockSize" }, { K::type, "int" }, { K::description, "Maximum DSP block size" } });
	specs.addProperty({ { K::id, "numChannels" }, { K::type, "int" }, { K::description, "Channel count" } });
	listener("onReset", "Reports the initial node reset after onPrepare");
	auto change = listener("onParameterChange", "Called after each scheduled parameter change");
	change.addArgs({ { K::id, "parameterId" }, { K::type, "String" }, { K::description, "Parameter ID" } });
	change.addArgs({ { K::id, "value" }, { K::type, "double" }, { K::description, "Scheduled value" } });
	auto dump = listener("onDumpBuffer", "Called synchronously by Console.dumpBuffer unless stripped");
	dump.addArgs({ { K::id, "id" }, { K::type, "int" }, { K::description, "User-defined buffer identifier" } });
	dump.addArgs({ { K::id, "buffer" }, { K::type, "Signal" },
		{ K::description, "Borrowed until return. Use Signal.toArray to retain a snapshot" } });
	auto finish = listener("onFinish", "Called after rendering and profiling, even without --output");
	auto result = finish.addArgs({ { K::id, "result" }, { K::type, "JSON" },
		{ K::description, "Rendered audio at the host rate and per-channel statistics" } });
	addAudioProperties(result);
	result.addProperty({ { K::id, "blockSize" }, { K::type, "int" }, { K::description, "Maximum host block size" } });
	result.addProperty({ { K::id, "processingRate" }, { K::type, "double" },
		{ K::description, "DSP rate including oversampling, in Hz" } });
	result.addProperty({ { K::id, "processingBlockSize" }, { K::type, "int" },
		{ K::description, "Maximum DSP block size including oversampling" } });
	result.addProperty({ { K::id, "debugCallsEnabled" }, { K::type, "int" },
		{ K::description, "True if SNEX debug instrumentation is enabled" } });
	auto channels = result.addProperty({ { K::id, "channels" }, { K::type, "Array[JSON]" },
		{ K::description, "Linear amplitude statistics for each channel" } });
	auto channel = channels.addProperty({ { K::id, "channel" }, { K::type, "JSON" } });
	channel.addProperty({ { K::id, "channelIndex" }, { K::type, "int" }, { K::description, "Zero-based index" } });
	channel.addProperty({ { K::id, "magnitude" }, { K::type, "double" }, { K::description, "Absolute peak" } });
	channel.addProperty({ { K::id, "rms" }, { K::type, "double" }, { K::description, "Root mean square" } });
	channel.addProperty({ { K::id, "peakRange" }, { K::type, "Array[double]" },
		{ K::description, "Minimum and maximum sample values" } });
	return listeners;
}

Array<ValidatedJSON> StockJavascriptRuntimeCallable::registerMetadataScheme(bool monoExample, const String& exampleId)
{
	Array<ValidatedJSON> metadataScheme;

	using K = ValidatedJSON::MetadataItem::Key;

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

		const String sine = "Signal.sine(44100, 440, 0.5, 0, 44100)";
		testSignal.addProperty({
			{ K::id, "data" },
			{ K::type, "Array[Signal]" },
			{ K::defaultValue, TestSignalGenerator::defaultSignal() },
			{ K::example, "[" + (monoExample ? sine : sine + ", " + sine) + "]" },
			{ K::optional, true },
			{ K::description, "A list of channels with audio data (required unless file is set)" }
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
		{ K::example, String("double Custom.addValues(double, int)").quoted() },
		{ K::description, "The SNEX typed function signature with Class.methodName" } 
	});

	funcItem.addProperty({ 
		{ K::id, "callback" },
		{ K::optional, false },
		{ K::type, "function" },
		{ K::example, "function(value1, value2) { return value1 + value2; }" },
		{ K::description, "The Javascript function that is executed with the given signature" }
	});

	funcItem.addProperty({
		{ K::id, "isDebugCall" }, { K::type, "int" }, { K::optional, true }, { K::defaultValue, false },
		{ K::description, "Strip this void callback when NoDebugCalls is enabled" }
	});
	funcItem.addProperty({
		{ K::id, "realtimeSafe" }, { K::type, "int" }, { K::optional, true }, { K::defaultValue, false },
		{ K::description, "Explicitly declare the callback safe for realtime use" }
	});

	metadataScheme.add(AudioCallbackSimulator::Event::createHiseEventsScheme());
	using Event = AudioCallbackSimulator::Event;
	metadataScheme.add(Event::createValueEventsScheme(exampleId, Event::Kind::Parameter));
	metadataScheme.add(Event::createValueEventsScheme("Volume", Event::Kind::GlobalCable));
	ValidatedJSON targets({ { K::id, "RuntimeTargets" }, { K::type, "JSON" }, { K::optional, true },
		{ K::description, "Runtime providers connected before prepare" } });
	targets.addProperty({ { K::id, "GlobalCables" }, { K::type, "JSON" }, { K::optional, true },
		{ K::description, "Cable IDs mapped to numeric initial values, e.g. { Volume: 0.5 }" } });
	for (auto name : { "GlobalModulators", "ExtraModulators" })
	{
		auto list = targets.addProperty({ { K::id, name }, { K::type, "Array[JSON]" }, { K::optional, true },
			{ K::description, "Time-variant control-rate modulation slots" } });
		auto slot = list.addProperty({ { K::id, "Modulator" }, { K::type, "JSON" } });
		slot.addProperty({ { K::id, "index" }, { K::type, "int" }, { K::description, "Zero-based slot" } });
		slot.addProperty({ { K::id, "signal" }, { K::type, "Signal" }, { K::description, "Control-rate signal" } });
	}
	targets.addProperty({ { K::id, "PitchModulation" }, { K::type, "Signal" }, { K::optional, true },
		{ K::description, "Control-rate pitch signal" } });
	metadataScheme.add(targets);
	metadataScheme.add(runtimeCallable);
	metadataScheme.add(testSignal);
	metadataScheme.add(AudioCallbackSimulator::createExternalDataScheme());
	metadataScheme.add(createListenersScheme());

	return metadataScheme;
}

var::NativeFunction StockJavascriptRuntimeCallable::bindJavascript(const var& object, const var& function)
{
	if (auto native = function.getNativeFunction())
		return native;

	return [this, object, function](const Args& args)
	{
		auto result = Result::ok();
		Args jsArgs(object, args.arguments, args.numArguments);
		auto value = engine.callFunctionObject(object.getDynamicObject(), function, jsArgs, &result);
		if (result.failed())
			logError(result.getErrorMessage());
		return value;
	};
}

void StockJavascriptRuntimeCallable::parseListeners(ValidatedJSON& schema, const var& object)
{
	for (const auto& member : object.getDynamicObject()->getProperties())
	{
		auto method = schema[member.name];
		method.clearEvaluation();
		method.setCallback(bindJavascript(object, member.value));
		if (!method.registerAsMethod(listeners.get()))
			logError("Invalid listener signature: " + member.name.toString());
	}
}

void StockJavascriptRuntimeCallable::callListener(const Identifier& name, std::initializer_list<var> args)
{
	if (!listeners->hasMethod(name))
		return;
	try
	{
		listeners->invokeMethod(name, { var(listeners.get()), args.begin(), (int)args.size() });
	}
	catch (const String& message)
	{
		logError("Listeners." + name.toString() + ": " + message);
	}
}

void StockJavascriptRuntimeCallable::notifyPrepared(const PrepareSpecs& specs, int factor)
{
	if (listeners->hasMethod("onPrepare"))
	{
		auto* obj = new DynamicObject();
		obj->setProperty("sampleRate", specs.sampleRate * factor);
		obj->setProperty("blockSize", specs.blockSize * factor);
		obj->setProperty("numChannels", specs.numChannels);
		callListener("onPrepare", { var(obj) });
	}
	// SnexCallableObjectNode::prepare already performs the reset.
	callListener("onReset", {});
}

void StockJavascriptRuntimeCallable::notifyFinished(double oversampleFactor, bool debugCallsEnabled)
{
	if (!listeners->hasMethod("onFinish"))
		return;

	auto result = currentSimulator->createResult(oversampleFactor, true);
	result.getDynamicObject()->setProperty("debugCallsEnabled", debugCallsEnabled);
	callListener("onFinish", { result });
}

var StockJavascriptRuntimeCallable::loadAudioFile(const File& file)
{
	std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
	if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0
	    || reader->numChannels > NUM_MAX_CHANNELS || reader->lengthInSamples > std::numeric_limits<int>::max()
	    || !std::isfinite(reader->sampleRate) || reader->sampleRate <= 0.0)
	{
		auto message = "Invalid or unreadable audio: " + file.getFullPathName();
		logTestFail("File.loadAudioFile", message);
		throw message;
	}

	const int length = (int)reader->lengthInSamples;
	const int channels = (int)reader->numChannels;
	Array<var> audio;
	float* pointers[NUM_MAX_CHANNELS];
	for (int i = 0; i < channels; ++i)
	{
		auto* buffer = new VariantBuffer(length);
		audio.add(buffer);
		pointers[i] = buffer->begin();
	}

	if (!reader->read(pointers, channels, 0, length))
	{
		auto message = "Decode failed: " + file.getFullPathName();
		logTestFail("File.loadAudioFile", message);
		throw message;
	}

	auto* result = new DynamicObject();
	result->setProperty("sampleRate", reader->sampleRate);
	result->setProperty("numChannels", channels);
	result->setProperty("numSamples", length);
	result->setProperty("data", var(audio));
	return var(result);
}

void StockJavascriptRuntimeCallable::dumpAudioFile(const File& file, const VariantBuffer& buffer)
{
	// Close the writer (and finalise the WAV header) before replacing any existing reference.
	TemporaryFile temp(file);
	auto stream = temp.getFile().createOutputStream();
	if (stream && sampleRate > 0.0 && std::isfinite(sampleRate))
	{
		WavAudioFormat wav;
		std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(), sampleRate, 1, 32, {}, 0));
		if (writer)
		{
			auto* output = stream.release(); // Owned by writer.
			bool ok = writer->writeFromAudioSampleBuffer(buffer.buffer, 0, buffer.size);
			output->flush();
			ok = ok && output->getStatus().wasOk();
			writer.reset();
			if (ok && temp.overwriteTargetFileWithTemporary())
				return;
		}
	}
	logTestFail("File.dumpBuffer", "Cannot write WAV at TestSignal rate: " + file.getFullPathName());
}

static bool isTestNumber(const var& v)
{
	return (v.isInt() || v.isInt64() || v.isDouble()) && std::isfinite((double)v);
}

static String compareTestValues(const var& actual, const var& expected, double tolerance)
{
	if (isTestNumber(actual) && isTestNumber(expected) && std::abs((double)actual - (double)expected) <= tolerance)
		return {};
	return "expected " + expected.toString() + ", actual " + actual.toString() + ", tolerance " + String(tolerance);
}

static String compareTestBuffers(const var& actual, const var& expected, double tolerance)
{
	auto* a = actual.getBuffer();
	auto* b = expected.getBuffer();
	if (!a || !b || a->size <= 0 || b->size <= 0)
		return "Expected two live, non-empty buffers";
	if (a->size != b->size)
		return "expected " + String(b->size) + " samples, actual " + String(a->size);

	for (int i = 0; i < a->size; ++i)
	{
		const double x = a->begin()[i], y = b->begin()[i];
		if (!(std::abs(x - y) <= tolerance))
			return "sample " + String(i) + ": " + compareTestValues(x, y, tolerance);
	}
	return {};
}

var StockJavascriptRuntimeCallable::writeSignal(const Args& args, bool csv)
{
	auto* b = args.arguments[0].getBuffer();
	if (b->size <= 0 || args.arguments[1].toString().isEmpty())
	{
		logTestFail(csv ? "File.dumpCSV" : "File.dumpBuffer", "Expected a live buffer and path");
		return {};
	}
	auto path = args.arguments[1].toString();
	if (csv && projectRoot != File() && !path.startsWith("{PROJECT_FOLDER}")
	    && !File::isAbsolutePath(path) && !path.containsAnyOf("/\\"))
		path = "{PROJECT_FOLDER}" + path;

	const auto mapped = path.startsWith("{PROJECT_FOLDER}");
	const auto type = csv ? ProjectContext::Resource::Dump : ProjectContext::Resource::Render;
	const auto file = mapped ? ProjectContext(projectRoot).resolve(path, type) : resourceRoot.getChildFile(path);

	if (mapped)
	{
		if (auto ok = file.getParentDirectory().createDirectory(); ok.failed())
		{
			logTestFail(csv ? "File.dumpCSV" : "File.dumpBuffer", ok.getErrorMessage());
			return {};
		}
	}
	if (csv)
	{
		String row;
		for (int i = 0; i < b->size; ++i)
			row << (i == 0 ? "" : ",") << var((double)b->begin()[i]).toString();
		row << "\n";
		if (!file.appendData(row.toRawUTF8(), row.getNumBytesAsUTF8()))
			logTestFail("File.dumpCSV", "Cannot append to " + file.getFullPathName());
	}
	else if (currentState == UriError::SourceType::Compilation)
	{
		// TestSignal may not have been declared yet. Snapshot the samples now, not at flush time.
		VariantBuffer::Ptr copy = new VariantBuffer(b->size);
		FloatVectorOperations::copy(copy->begin(), b->begin(), b->size);
		pendingWavs.emplace_back(file, copy);
	}
	else
		dumpAudioFile(file, *b);
	return {};
}

var StockJavascriptRuntimeCallable::consoleExpect(const Args& args)
{
	const int index = (int)args.arguments[args.numArguments - 1];
	auto name = testNamesFromEnum.find(index);
	if (name == testNamesFromEnum.end())
		logTestFail("Console assertion", "No unit_tests enum member for index " + String(index));
	else if (args.numArguments == 2)
		recordTest(name->second, (bool)args.arguments[0] ? "" : "condition is false");
	else
		recordTest(name->second, compareTestValues(args.arguments[0], args.arguments[1], 0.0001));
	return {};
}

var StockJavascriptRuntimeCallable::consoleDump(const Args& args)
{
	if (args.numArguments == 2)
		callListener("onDumpBuffer", { args.arguments[0], args.arguments[1] });
	else if (currentEngine != nullptr)
		logger.logUriError(UriError::SourceType::Runtime, currentEngine->dumpAtDebugLocation());
	return {};
}

Array<ValidatedJSON> StockJavascriptRuntimeCallable::registerJavascriptApi(StockJavascriptRuntimeCallable* runtime)
{
	using Self = StockJavascriptRuntimeCallable;
	using K = ValidatedJSON::MetadataItem::Key;
	// --help --js needs the same signatures without constructing a Javascript runtime or loading user files.
	auto bind = [runtime](auto fn) -> var::NativeFunction
	{
		if (runtime == nullptr)
			return [](const Args&) { return var(); };
		return [runtime, fn](const Args& args) -> var { return std::invoke(fn, *runtime, args); };
	};
	auto method = [](ValidatedJSON& api, const char* name, const char* description, var::NativeFunction fn,
	                 const char* result = "void")
	{
		auto f = api.addProperty({ { K::id, name }, { K::type, "function" }, { K::description, description } });
		f.setReturnType({ { K::type, result } });
		f.setCallback(fn);
		return f;
	};
	auto argument = [](ValidatedJSON& f, const char* name, const char* type, const char* description)
	{
		f.addArgs({ { K::id, name }, { K::type, type }, { K::description, description } });
	};

	ValidatedJSON test({ { K::id, "Test" }, { K::type, "JSON" } });
	auto assertion = [&](const char* name, const char* description, auto check)
	{
		return method(test, name, description, bind([check](Self& self, const Args& a)
		{
			self.recordTest(a.arguments[a.numArguments - 1].toString(), check(a.arguments));
			return var();
		}));
	};
	auto label = [&](ValidatedJSON& f) { argument(f, "description", "String", "Test description"); };
	auto fail = assertion("fail", "Report an unconditional failure",
		[](const var*) { return String("explicit failure"); });
	label(fail);
	auto expect = assertion("expect", "Require a true condition", [](const var* v)
	{
		return String((bool)v[0] ? "" : "condition is false");
	});
	argument(expect, "condition", "int", "Boolean or integer condition");
	label(expect);
	auto equal = assertion("expectEquals", "Compare numbers, strings or booleans exactly", [](const var* v) -> String
	{
		if ((v[0].isString() && v[1].isString()) || (v[0].isBool() && v[1].isBool()))
			return v[0] == v[1] ? String() : "expected " + v[1].toString() + ", actual " + v[0].toString();
		return compareTestValues(v[0], v[1], 0.0);
	});
	argument(equal, "actual", "int|double|String", "Observed value");
	argument(equal, "expected", "int|double|String", "Reference value");
	label(equal);
	for (bool signals : { false, true })
	{
		auto f = assertion(signals ? "expectSignalEquals" : "expectAlmostEquals",
			signals ? "Compare equal-length signals and report the first mismatch" : "Compare two numbers",
			[signals](const var* v) -> String
			{
				if (!isTestNumber(v[2]) || (double)v[2] < 0.0)
					return "Expected finite non-negative tolerance";
				if (signals)
					return compareTestBuffers(v[0], v[1], (double)v[2]);
				return compareTestValues(v[0], v[1], (double)v[2]);
			});
		argument(f, "actual", signals ? "Signal" : "int|double", "Observed value");
		argument(f, "expected", signals ? "Signal" : "int|double", "Reference value");
		argument(f, "tolerance", "int|double", "Maximum absolute error");
		label(f);
	}

	ValidatedJSON files({ { K::id, "File" }, { K::type, "JSON" } });
	auto path = [&](ValidatedJSON& f) { argument(f, "filename", "String", "Absolute or relative to metadata"); };
	auto load = files.addProperty({ { K::id, "loadAudioFile" }, { K::type, "function" },
		{ K::description, "Decode an audio file without resampling" },
		{ K::example, "var reference = File.loadAudioFile(\"reference.wav\");" } });
	addAudioProperties(load.setReturnType({ { K::type, "JSON" }, { K::description, "Decoded audio" } }));
	path(load);
	load.setCallback(bind([](Self& self, const Args& args)
	{
		auto path = args.arguments[0].toString();
		if (path.isEmpty())
			throw String("File.loadAudioFile requires a filename");
		return self.loadAudioFile(resolveMetadataAudio(self.projectRoot, self.resourceRoot, path));
	}));
	for (bool csv : { false, true })
	{
		auto f = method(files, csv ? "dumpCSV" : "dumpBuffer",
			csv ? "Append one CSV row" : "Overwrite a mono float WAV at the host rate after TestSignal is known",
			bind([csv](Self& self, const Args& args) { return self.writeSignal(args, csv); }));
		argument(f, "buffer", "Signal", "Samples to write");
		path(f);
	}

	ValidatedJSON host({ { K::id, "Engine" }, { K::type, "JSON" } });
	auto uptime = method(host, "getUptime", "Host render position in seconds at the current block boundary",
		bind([](Self& self, const Args&) { return self.currentSimulator ? self.currentSimulator->getUptime() : 0.0; }),
		"double");
	ValidatedJSON console({ { K::id, "Console" }, { K::type, "JSON" } });
	auto print = method(console, "print", "Write a value to the CLI log", bind([](Self& self, const Args& a)
	{
		self.logMessage(a.arguments[0].toString());
		return var();
	}));
	argument(print, "value", "int|double|String", "Value to print");
	auto equals = method(console, "expectEquals", "Check absolute error up to 0.0001", bind(&Self::consoleExpect));
	argument(equals, "actual", "int|double", "Observed value");
	argument(equals, "expected", "int|double", "Reference value");
	argument(equals, "index", "int", "SNEX unit_tests enum value");
	auto condition = method(console, "expect", "Check a named SNEX assertion", bind(&Self::consoleExpect));
	argument(condition, "condition", "int", "Boolean or integer condition");
	argument(condition, "index", "int", "SNEX unit_tests enum value");
	auto dump = method(console, "dump", "Dump interpreter state at the debug location", bind(&Self::consoleDump));
	auto buffer = method(console, "dumpBuffer", "Forward samples to Listeners.onDumpBuffer", bind(&Self::consoleDump));
	argument(buffer, "id", "int", "User-defined buffer identifier");
	argument(buffer, "buffer", "Signal", "Borrowed signal");

	// Only these methods cross the SNEX ABI. Preserve overload order for the exported callable table.
	if (runtime != nullptr)
	{
		auto expose = [&](const char* signature, const ValidatedJSON& f)
		{
			using RB = SnexCallableObjectBase::RuntimeCallable;
			runtime->internals.push_back(RB::createClassDotMethod(signature, f.getNativeFunction()));
		};
		expose("double Engine.getUptime()", uptime);
		expose("void Console.print(double)", print);
		expose("void Console.print(int)", print);
		expose("void Console.print(float)", print);
		expose("void Console.expectEquals(double, double, int)", equals);
		expose("void Console.expect(int, int)", condition);
		expose("void Console.dump()", dump);
		expose("void Console.dumpBuffer(int, block)", buffer);
	}
	return { TestSignalGenerator::create(runtime != nullptr ? runtime->oversampling : 1), test, files, console, host };
}

void StockJavascriptRuntimeCallable::parseTestData()
{
	const auto& rv = engine.getRootObjectProperties();
	auto metadataScheme = registerMetadataScheme();

	if (rv.contains("EventList"))
		logError("Replace EventList with HiseEvents and ParameterEvents (omit Type for parameter changes)");

	for (auto& mv : metadataScheme)
	{
		auto id = mv.getRootId();
		if (!rv.contains(id))
			continue; // run and compile do not require a render signal.
		if (id == Identifier("ParameterEvents"))
		{
			const auto& entries = rv[id];
			for (int i = 0; i < entries.size(); ++i)
			{
				if (entries[i].hasProperty("Index"))
				{
					logError("ParameterEvents[" + String(i) + "]: Replace Index with the parameter ID");
					return;
				}
			}
		}
		if (id == Identifier("RuntimeTargets"))
		{
			// The dictionary keys are authored cable IDs, not fixed schema fields.
			using K = ValidatedJSON::MetadataItem::Key;
			if (auto dict = rv[id]["GlobalCables"].getDynamicObject())
				for (const auto& entry : dict->getProperties())
					mv["GlobalCables"].addProperty({ { K::id, entry.name.toString() }, { K::type, "int|double" } });
		}
		auto ok = mv.evaluate(rv);
		if (ok.failed())
		{
			logError(ok.getErrorMessage());
			continue;
		}
		if (id == Identifier("Listeners"))
			parseListeners(mv, mv.getVarValue());
		else if (id == Identifier("TestSignal"))
			parseTestSignal(mv);
		else if (id == Identifier("RuntimeCallables"))
			parseRuntimeCallables(rv[id]);
		else if (id == Identifier("HiseEvents") || id == Identifier("ParameterEvents") || id == Identifier("GlobalCableEvents"))
		{
			if (auto result = AudioCallbackSimulator::Event::appendEvents(mv, eventList); result.failed())
				logError(result.getErrorMessage());
		}
	}

	// Align before sorting so events landing on the same tick retain declaration order.
	const int length = testSignal.getNumSamples();
	for (auto& event : eventList)
	{
		if (event.getTimestamp() >= length)
			continue; // Outside the render, as before. Never round these into the signal.

		auto& timing = event.hiseEvent;
		timing.setTimeStamp(event.getTimestamp());
		timing.alignToRaster<HISE_EVENT_RASTER>(length);
		if (event.kind != AudioCallbackSimulator::Event::Kind::Midi)
			event.change.timestamp = timing.getTimeStamp();
	}

	// Parameters, cable broadcasts, then MIDI, independent of Javascript root declaration order.
	using Event = AudioCallbackSimulator::Event;
	if (eventList.size() > 1)
	{
		std::stable_sort(eventList.begin(), eventList.end(), [](const Event& a, const Event& b)
		{
			if (a.getTimestamp() != b.getTimestamp())
				return a.getTimestamp() < b.getTimestamp();
			return a.kind < b.kind;
		});
	}
}

void StockJavascriptRuntimeCallable::parseRuntimeCallables(const var& runtimeData)
{
	for (int i = 0; i < runtimeData.size(); i++)
	{
		auto funcData = runtimeData[i];

		auto sig = funcData["signature"].toString().trim();
		auto method = sig.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf("(", false, false).trim();
		if (!method.containsChar('.') || !sig.containsChar('(') || !sig.endsWithChar(')')
		    || !Callable::parseSignature(sig.replace(method, "")))
		{
			logError("Invalid runtime callable signature: " + sig);
			continue;
		}
		for (auto flag : { "isDebugCall", "realtimeSafe" })
		{
			auto v = funcData.getProperty(flag, false);
			if (!v.isBool() && !isMetadataInteger(v, 0, 1))
			{
				logError("Expected a boolean for " + String(flag) + " in " + sig);
				return;
			}
		}
		auto cb = bindJavascript(funcData, funcData["callback"]);
		auto rb = SnexCallableObjectBase::RuntimeCallable::createClassDotMethod(sig, cb);
		rb.realtimeSafe = (bool)funcData["realtimeSafe"];
		rb.isDebugCall = (bool)funcData.getProperty("isDebugCall", rb.isDebugCall);
		if (rb.isDebugCall && rb.callback.returnType != Types::ID::Void)
		{
			logError("Debug runtime callable must return void: " + sig);
			continue;
		}
		logMessage("Added runtime callable " + rb.getFunctionSignature());
		callables.push_back(rb);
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

void StockJavascriptRuntimeCallable::logTestReport()
{
	if (assertions.total > 0)
	{
		String msg;
		msg << "Test summary: ";
		msg << String(assertions.total - assertions.failed) << " tests passed. ";
		msg << String(assertions.failed) << " tests failed";

		if (assertions.failed > 0)
			logError(msg);
		else
			logMessage(msg);
	}
}

void StockJavascriptRuntimeCallable::parseTestSignal(const ValidatedJSON& testSignalData)
{
	auto filePath = testSignalData["file"].toString();

	if (filePath.isNotEmpty())
	{
		auto f = resolveMetadataAudio(projectRoot, resourceRoot, filePath);

		try
		{
			double unused;
			testSignal = hlac::CompressionHelpers::loadFile(f, unused, &sampleRate);
		}
		catch (const String& message)
		{
			logError(message);
			return;
		}
		if (testSignal.getNumChannels() > NUM_MAX_CHANNELS || testSignal.getNumSamples() == 0
		    || !std::isfinite(sampleRate) || sampleRate <= 0.0)
		{
			logError("Invalid test signal: " + f.getFullPathName());
			return;
		}
		logMessage("loaded " + f.getFullPathName() + " as test signal");
	}
	else if (auto ok = readSignalChannels(testSignalData, testSignal, sampleRate); ok.failed())
	{
		logError("TestSignal: " + ok.getErrorMessage());
		return;
	}
	logMessage("TestSignal: numChannels: " + String(testSignal.getNumChannels())
	           + " numSamples: " + String(testSignal.getNumSamples()) + " sampleRate: " + String(sampleRate));
}

void StockJavascriptRuntimeCallable::recordTest(const String& description, const String& failure)
{
	assertions.record(logger, description, failure,
	                  currentEngine != nullptr && failure.isNotEmpty() ? currentEngine->getDebugLocation() : UriLocation());
}

void StockJavascriptRuntimeCallable::logTestFail(const String& description, const String& message)
{
	recordTest(description, message);
}

void AssertionResults::record(UriErrorLogger& logger, const String& description, const String& failure,
                              const UriLocation& location)
{
	++total;
	if (failure.isEmpty()) return;
	++failed;
	auto ue = UriError::fail("test failed: " + description + " - " + failure);
	ue.fillLocation(location);
	logger.logUriError(UriError::SourceType::Runtime, ue);
}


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

bool CommandLineSession::compile(const SnexCallableObjectBase::RuntimeCallableList& callbacks)
{
	const bool native = dynamic_cast<HardcodedSnexObject*>(selectedBackend.get()) != nullptr;
	UriErrorLogger::SimpleProfiler sp(native ? "binding native instance" : "compilation");

	for (const auto& rb : callbacks)
		selectedBackend->addRuntimeCallable(rb);

	try
	{
		selectedBackend->finaliseRuntimeCallables();
		const auto result = selectedBackend->getLastCompileResult();
		if (result.failed() && dynamic_cast<snex::snob::CallableObject*>(selectedBackend.get()))
			logError(result.getErrorMessage());
		return result.wasOk();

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

	if (!wrapNodeTemplate)
	{
		builder << "#pragma snexclusive";
		builder << "// Quick SNEX scratchpad. For production nodes, use snex_compiler create --wrap-node.";
		builder << "// Remove the pragma above to check C++ export compatibility on the next compilation.";
		builder.addEmptyLine();
	}

	if (wrapNodeTemplate)
	{
		if (verbose)
			builder.addComment("Polyphonic class template", cppgen::Base::CommentType::FillTo80);
		String classDefinition;
		classDefinition << "template <int NV> struct " << url.first;
		builder << classDefinition;
		builder << "{";
	}

	if (verbose)
		builder.addComment("Static node properties", cppgen::Base::CommentType::FillTo80Light);

	for (const auto& l : initCodeLines)
		builder.addWithSemicolon(l);

	builder.addEmptyLine();
	if (verbose)
		builder.addComment("Callback definitions", cppgen::Base::CommentType::FillTo80Light);

	for (int i = 1; i < (int)CallbackId::numCallbacks; i++)
	{
		auto id = (CallbackId)i;

		if (id == CallbackId::connectToRuntimeTarget && functionBodies.find(id) == functionBodies.end())
			continue;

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

		if (verbose)
			builder.addComment("Parameter callback", cppgen::Base::CommentType::FillTo80Light);

		if (wrapNodeTemplate)
		{
			String sig = "template <int P> void setParameter(double newValue)";
			builder << sig;

			cppgen::StatementBlock sb(builder, true);
			for (int i = 0; i < parameters.size(); i++)
			{
				String cond;
				const auto id = parameters[i].first.getId();
				cond << "if (P == Parameters::" << id.removeCharacters(" \t\r\n") << ") // " << id;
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
	return id == CallbackId::setExternalData || id == CallbackId::connectToRuntimeTarget ||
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
	case CallbackId::connectToRuntimeTarget:
		return "void connectToRuntimeTarget(bool add, const runtime_target::connection& c)";
	}
}

} // namespace cli
} // namespace snex