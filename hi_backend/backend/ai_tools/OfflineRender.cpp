// Included by hi_backend.cpp. This is the REST consumer of the standard HISE bounce engine.
namespace hise
{
namespace offline_replay
{
using namespace juce;

struct Specs
{
	explicit Specs(BackendProcessor* bp)
	{
		auto* chain = bp->getMainSynthChain();
		rate = chain->getSampleRate();
		block = chain->getLargestBlockSize();
		channels = chain->getMatrix().getNumSourceChannels();
	}

	bool valid() const
	{
		return std::isfinite(rate) && rate > 0 && block > 0 && block % HISE_EVENT_RASTER == 0
		       && channels > 0 && channels <= NUM_MAX_CHANNELS;
	}

	void write(DynamicObject& o) const
	{
		o.setProperty("SampleRate", rate);
		o.setProperty("BlockSize", block);
		o.setProperty("NumChannels", channels);
		o.setProperty("EventRaster", HISE_EVENT_RASTER);
	}

	bool matches(const var& data) const
	{
		return valid() && number(data["SampleRate"]) && (double)data["SampleRate"] == rate
		       && integer(data["BlockSize"], block, block) && integer(data["NumChannels"], channels, channels)
		       && integer(data["EventRaster"], HISE_EVENT_RASTER, HISE_EVENT_RASTER);
	}

	static bool number(const var& v)
	{
		return (v.isInt() || v.isInt64() || v.isDouble()) && std::isfinite((double)v);
	}

	static bool integer(const var& v, int lo, int hi)
	{
		return (v.isInt() || v.isInt64()) && (int64)v >= lo && (int64)v <= hi;
	}

	double rate;
	int block, channels;
};

struct Renderer final : public AudioRendererBase
{
	explicit Renderer(BackendProcessor* owner) : AudioRendererBase(owner), bp(owner), specs(owner) {}

	struct Binding
	{
		WeakReference<Processor> processor;
		Identifier id;
		int index = -1;
		float initial = 0.0f, original = 0.0f;

		bool valid() const
		{
			auto* p = processor.get();
			return p != nullptr && p->isOnAir() && isPositiveAndBelow(index, p->getNumParameters())
			       && p->getIdentifierForParameterIndex(index) == id;
		}

		bool write(float value) const
		{
			if (!valid())
				return false;
			// Direct module callbacks own the all-voice scope. No editor or timer dispatch.
			processor->setAttribute(index, value, dontSendNotification);
			return true;
		}
	};

	Result prepare(const var& request)
	{
		metadata = request["metadata"];
		if (!metadata.isObject() || !specs.matches(metadata))
			return Result::fail("metadata must match the current processing_specs");

		// Bound the padded allocation, not just the requested duration.
		const int maxFrames = (128 * 1024 * 1024) / (int)sizeof(float) / specs.channels;
		if (!Specs::integer(metadata["NumSamples"], 1, maxFrames - maxFrames % specs.block))
			return Result::fail("Expected positive NumSamples within the 128 MiB audio limit");
		frames = (int)metadata["NumSamples"];

		processorId = request["processorId"].toString();

		for (auto key : { "ParameterEvents", "HiseEvents" })
		{
			if (!metadata.hasProperty(key))
				continue;
			const auto& events = metadata[key];
			if (!events.isArray() || events.size() > 65536)
				return Result::fail(String(key) + " must be an array of at most 65536 events");

			int previous = 0;
			for (const auto& event : *events.getArray())
			{
				if (!event.isObject() || !Specs::integer(event["Timestamp"], previous, frames - 1)
				    || (int)event["Timestamp"] % HISE_EVENT_RASTER != 0)
					return Result::fail(String(key) + " requires ordered, in-range, raster-aligned timestamps");
				previous = (int)event["Timestamp"];
			}
		}
		if (auto r = prepareMidi(); r.failed())
			return r;

		Processor::Iterator<> it(bp->getMainSynthChain());
		while (auto* p = it.getNextProcessor())
		{
			auto inserted = targets.emplace(p->getId(), p);
			if (!inserted.second)
				inserted.first->second = nullptr;
		}
		if (processorId.isNotEmpty() && targets[processorId] == nullptr)
			return Result::fail("Unknown or ambiguous processor: " + processorId);

		if (auto* events = metadata["ParameterEvents"].getArray())
			for (const auto& event : *events)
				if (auto r = bind(event); r.failed())
					return r;
		return Result::ok();
	}

	Result prepareMidi()
	{
		const auto& events = metadata["HiseEvents"];
		if (events.size() == 0)
			return Result::ok();
		if (events.size() >= HISE_EVENT_BUFFER_SIZE)
			return Result::fail("HiseEvents exceeds offline MIDI buffer capacity");

		auto* buffer = eventBuffers.add(new HiseEventBuffer());
		for (const auto& event : *events.getArray())
		{
			auto type = event["Type"].toString();
			auto transpose = event.getProperty("TransposeAmount", 0);
			if ((type != "NoteOn" && type != "NoteOff" && type != "Controller")
			    || !Specs::integer(event.getProperty("Channel", 1), 1, 16)
			    || !Specs::integer(event["Number"], 0, 127) || !Specs::integer(event["Value"], 0, 127)
			    || !Specs::integer(transpose, -128, 127) || (bool)event["Ignored"] || (int)event["EventId"] != 0)
				return Result::fail("Unsupported or invalid HiseEvent");

			if (type != "Controller" && !isPositiveAndBelow((int)event["Number"] + (int)transpose, 128))
				return Result::fail("Transposed MIDI note is out of range");
			auto e = HiseEvent::createFromJSON(event);
			e.setTransposeAmount((int)transpose);
			buffer->addEvent(e);
		}
		return Result::ok();
	}

	Result bind(const var& event)
	{
		const auto id = event["ID"].toString();
		const auto module = id.containsChar('.') ? id.upToFirstOccurrenceOf(".", false, false) : processorId;
		const auto parameter = id.containsChar('.') ? id.fromFirstOccurrenceOf(".", false, false) : id;
		if (!event["ID"].isString() || parameter.isEmpty() || !Specs::number(event["Value"])
		    || !std::isfinite((float)event["Value"]))
			return Result::fail("Invalid parameter ID or value");
		auto* p = targets[module].get();
		if (p == nullptr)
			return Result::fail("Unknown or ambiguous processor for " + id);

		auto key = std::make_pair(module, parameter);
		auto& binding = bindings[key];
		if (binding.index < 0)
		{
			auto info = p->getMetadata();
			for (const auto& entry : info.parameters)
			{
				if (entry.id.toString() != parameter)
					continue;
				if (binding.index >= 0)
					return Result::fail("Ambiguous parameter: " + id);
				binding.processor = p;
				binding.id = entry.id;
				binding.index = entry.parameterIndex;
				binding.initial = info.getDefaultValue(p, binding.index);
			}
			if (!binding.valid())
				return Result::fail("Unknown or inactive parameter: " + id);
		}
		automation.push_back({ (int)event["Timestamp"], [target = &binding, value = (float)event["Value"]]()
		{
			return target->write(value);
		} });
		return Result::ok();
	}

	bool beginOfflineReplay() override
	{
		if (!Specs(bp).matches(metadata))
			return false;
		for (auto& pair : bindings)
		{
			auto& b = pair.second;
			if (!b.valid())
				return false;
			b.original = b.processor->getAttribute(b.index);
		}
		restore = true;
		for (auto& pair : bindings)
			if (!pair.second.write(pair.second.initial))
				return false;
		return true;
	}

	void endOfflineReplay() override
	{
		if (restore)
			for (auto& pair : bindings)
				if (!pair.second.write(pair.second.original))
					restoreFailed = true;
	}

	void callUpdateCallback(bool finished, double) override
	{
		if (finished && !restoreFailed)
			output = channels;
	}

	Result startRender() { return initAfterFillingEventBuffer(frames, std::move(automation)); }

	Result save(const File& file) const
	{
		if (output.size() != specs.channels || !Specs(bp).matches(metadata))
			return Result::fail("Render failed: context changed, target unavailable or restoration failed");
		const float* data[NUM_MAX_CHANNELS] = {};
		for (int i = 0; i < specs.channels; ++i)
		{
			if (output[i]->size != frames)
				return Result::fail("Unexpected render length");
			data[i] = output[i]->buffer.getReadPointer(0);
			for (int j = 0; j < frames; ++j)
				if (!std::isfinite(data[i][j]))
					return Result::fail("Non-finite audio at channel " + String(i) + ", frame " + String(j));
		}

		TemporaryFile temp(file);
		{
			WavAudioFormat wav;
			auto stream = temp.getFile().createOutputStream();
			if (!stream || !stream->openedOk())
				return Result::fail("Cannot open WAV destination");
			std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(), specs.rate,
			                                         specs.channels, 32, {}, 0));
			if (!writer)
				return Result::fail("Cannot create float WAV writer");
			stream.release();
			if (!writer->writeFromFloatArrays(data, specs.channels, frames) || !writer->flush())
				return Result::fail("Cannot write WAV");
		}
		return temp.overwriteTargetFileWithTemporary() ? Result::ok() : Result::fail("Cannot publish WAV");
	}

	BackendProcessor* bp;
	Specs specs;
	var metadata;
	int frames = 0;
	String processorId;
	std::map<String, WeakReference<Processor>> targets;
	std::map<std::pair<String, String>, Binding> bindings;
	std::vector<ParameterEvent> automation;
	Array<VariantBuffer::Ptr> output;
	bool restore = false, restoreFailed = false;
};
}

RestServer::Response RestHelpers::handleProcessingSpecs(BackendProcessor* bp, RestServer::AsyncRequest::Ptr req)
{
	offline_replay::Specs specs(bp);
	if (!specs.valid())
		return req->fail(503, "No prepared audio context");
	DynamicObject::Ptr result = new DynamicObject();
	result->setProperty("success", true);
	result->setProperty("logs", Array<var>());
	result->setProperty("errors", Array<var>());
	specs.write(*result);
	return RestServer::Response::ok(var(result.get()));
}

RestServer::Response RestHelpers::handleOfflineRender(BackendProcessor* bp, RestServer::AsyncRequest::Ptr req)
{
	if (MessageManager::getInstance()->isThisTheMessageThread())
		return req->fail(503, "Offline rendering requires a REST worker thread");
	const auto request = req->getRequest().getJsonBody();
	const auto path = request["output"].toString();
	if (!File::isAbsolutePath(path) || !File(path).hasFileExtension("wav")
	    || !File(path).getParentDirectory().isDirectory() || File(path).isDirectory())
		return req->fail(400, "Expected absolute output WAV path in an existing directory");

	offline_replay::Renderer renderer(bp);
	if (!renderer.specs.valid())
		return req->fail(503, "No prepared audio context");
	if (auto r = renderer.prepare(request); r.failed())
		return req->fail(400, r.getErrorMessage());
	if (auto r = renderer.startRender(); r.failed())
		return req->fail(409, r.getErrorMessage());
	if (!renderer.waitForThreadToExit(30000))
	{
		renderer.signalThreadShouldExit();
		renderer.notify();
		renderer.waitForThreadToExit(-1); // Never destroy the worker while it owns suspended audio.
		return req->fail(504, "Offline render timed out");
	}
	if (auto r = renderer.save(File(path)); r.failed())
		return req->fail(500, r.getErrorMessage());

	DynamicObject::Ptr result = new DynamicObject();
	result->setProperty("success", true);
	result->setProperty("logs", Array<var>());
	result->setProperty("errors", Array<var>());
	result->setProperty("output", path);
	result->setProperty("metadata", renderer.metadata);
	result->setProperty("processorId", renderer.processorId);
	return RestServer::Response::ok(var(result.get()));
}
} // namespace hise
