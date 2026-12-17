namespace hise
{
namespace sample_cache
{
using Layout = MultiChannelAudioBuffer::AnalysisLayout;
using View = MultiChannelAudioBuffer::AnalysisView;

struct Header
{
	int32 segmented;
	int32 elementSize;
	int32 elementAlignment;
	int32 numElements;
	int32 numSegments;
};

static_assert(sizeof(Header) == 5 * sizeof(int32));
static constexpr size_t kAlignment = 16;

struct Extent
{
	size_t offsetBytes = 0;
	size_t payloadStart = 0;
	size_t payloadBytes = 0;

	bool calculate(const Header& h) noexcept
	{
		const auto a = h.elementAlignment;
		if (h.elementSize <= 0 || a <= 0 || a > (int)kAlignment || (a & (a - 1)) != 0 || h.elementSize % a != 0)
			return false;

		if (h.numElements < 0 || h.numElements > INT_MAX / h.elementSize || h.numSegments < 0
		    || h.numSegments >= INT_MAX / (int)sizeof(int32) || (h.segmented != 0 && h.segmented != 1)
		    || (!h.segmented && h.numSegments != 0))
			return false;

		offsetBytes = h.segmented ? (size_t)(h.numSegments + 1) * sizeof(int32) : 0;
		const auto prefix = sizeof(Header) + offsetBytes;
		payloadStart = (prefix + (size_t)a - 1) & ~((size_t)a - 1);
		payloadBytes = (size_t)h.numElements * (size_t)h.elementSize;
		return payloadStart <= SIZE_MAX - (kAlignment - 1) - payloadBytes;
	}
};

static bool copyEntry(MemoryBlock& bytes, const Layout& layout, const View& source)
{
	const Header h { layout.segmented, layout.elementSize, layout.elementAlignment,
	                 source.numElements, source.numSegments };
	Extent extent;
	if (!extent.calculate(h) || (h.numElements != 0 && source.elements == nullptr)
	    || (source.offsets != nullptr) != (h.segmented != 0))
		return false;

	if (h.segmented)
	{
		if (source.offsets[0] != 0 || source.offsets[h.numSegments] != h.numElements)
			return false;

		for (int i = 1; i <= h.numSegments; ++i)
			if (source.offsets[i] < source.offsets[i - 1])
				return false;
	}

	// The allocation itself need not be 16-byte aligned. The logical entry starts at the aligned header.
	bytes.setSize(extent.payloadStart + extent.payloadBytes + kAlignment - 1);
	if (bytes.getData() == nullptr)
		return false;

	auto base = snapPointerToAlignment(static_cast<uint8*>(bytes.getData()), kAlignment);
	memcpy(base, &h, sizeof(h));
	if (extent.offsetBytes != 0)
		memcpy(base + sizeof(h), source.offsets, extent.offsetBytes);
	const auto prefix = sizeof(h) + extent.offsetBytes;
	zeromem(base + prefix, extent.payloadStart - prefix);
	if (extent.payloadBytes != 0)
		memcpy(base + extent.payloadStart, source.elements, extent.payloadBytes);
	return true;
}
}

bool MultiChannelAudioBuffer::AnalysisData::lookup(int32 key, const AnalysisLayout& layout,
                                                   AnalysisView& result) const noexcept
{
	result = {};
	const auto it = metadata.find(key);
	if (it == metadata.end())
		return false;

	const auto& bytes = it->second.bytes;
	const auto raw = static_cast<const uint8*>(bytes.getData());
	if (raw == nullptr)
		return false;

	const auto base = snapPointerToAlignment(raw, sample_cache::kAlignment);
	const auto skip = (size_t)(base - raw);
	sample_cache::Header h;
	if (bytes.getSize() < skip + sizeof(h))
		return false;

	memcpy(&h, base, sizeof(h));
	sample_cache::Extent extent;
	if (h.segmented != layout.segmented || h.elementSize != layout.elementSize
	    || h.elementAlignment != layout.elementAlignment || !extent.calculate(h)
	    || extent.payloadStart + extent.payloadBytes > bytes.getSize() - skip)
		return false;

	// The complete offset table was checked before publication. No scan on note-on.
	result.numElements = h.numElements;
	result.numSegments = h.numSegments;
	if (h.numElements != 0)
		result.elements = base + extent.payloadStart;
	if (h.segmented)
		result.offsets = reinterpret_cast<const int32*>(base + sizeof(h));
	return true;
}

MultiChannelAudioBuffer::AnalysisData::Ptr* MultiChannelAudioBuffer::getAnalysisSlot() noexcept
{
	if (activeAnalysis != nullptr && activeAnalysis->sample != nullptr)
		return &activeAnalysis->sample->analysisData;

	return isXYZ() ? nullptr : &analysisData;
}

const MultiChannelAudioBuffer::AnalysisData* MultiChannelAudioBuffer::getAnalysisData() const noexcept
{
	if (auto slot = const_cast<MultiChannelAudioBuffer*>(this)->getAnalysisSlot())
		return slot->get();

	return nullptr;
}

bool MultiChannelAudioBuffer::beginAnalysis(AnalysisScope& frame, SampleReference* sample) noexcept
{
	jassert(getDataLock().writeAccessIsLocked());
	if (frame.owner != nullptr || frame.error != AnalysisScope::None)
		return false;

	if (activeAnalysis != nullptr)
	{
		if (activeAnalysis->error != AnalysisScope::None || sample != nullptr)
		{
			activeAnalysis->fail(AnalysisScope::InvalidWriter);
			frame.fail(activeAnalysis->error);
			return false;
		}

		sample = activeAnalysis->sample;
	}

	if (sample == nullptr && isXYZ())
	{
		frame.fail(AnalysisScope::InvalidWriter);
		return false;
	}

	auto& slot = sample != nullptr ? sample->analysisData : analysisData;
	if (slot == nullptr)
	{
		slot = new (std::nothrow) AnalysisData();
		if (slot == nullptr)
		{
			frame.fail(AnalysisScope::Allocation);
			return false;
		}
	}

	frame.owner = this;
	frame.sample = sample;
	frame.previous = activeAnalysis;
	activeAnalysis = &frame;
	++slot->sessionDepth;
	return true;
}

void MultiChannelAudioBuffer::endAnalysis(AnalysisScope& frame) noexcept
{
	jassert(activeAnalysis == &frame && getDataLock().writeAccessIsLocked());
	auto& cache = **getAnalysisSlot();
	if (--cache.sessionDepth == 0)
	{
		for (auto it = cache.metadata.begin(); it != cache.metadata.end();)
		{
			if (it->second.policy == Temporary)
				it = cache.metadata.erase(it);
			else
				++it;
		}
	}

	activeAnalysis = frame.previous;
	if (activeAnalysis != nullptr)
		activeAnalysis->fail(frame.error);

	frame.owner = nullptr;
	frame.sample = nullptr;
	frame.previous = nullptr;
	frame.accepting = frame.requested = false;
	frame.request = {};
}

bool MultiChannelAudioBuffer::storeAnalysisData(int32 key, int32 policy, const AnalysisLayout& layout,
                                               const AnalysisView& source) noexcept
{
	jassert(getDataLock().writeAccessIsLocked());
	auto slot = getAnalysisSlot();
	if (slot == nullptr || (policy == Temporary && activeAnalysis == nullptr)
	    || (policy != Temporary && policy != Resident && policy != Persistent))
		return false;

	try
	{
		AnalysisData::Entry next;
		next.policy = policy;
		if (!sample_cache::copyEntry(next.bytes, layout, source))
			return false;

		// Finish the copy before replacing anything: the input may borrow the previous entry.
		if (*slot == nullptr)
			*slot = new AnalysisData();
		(*slot)->metadata.insert_or_assign(key, std::move(next));
		return true;
	}
	catch (const std::bad_alloc&)
	{
		return false;
	}
}

void MultiChannelAudioBuffer::clearAnalysisData(int32 key) noexcept
{
	jassert(getDataLock().writeAccessIsLocked());
	if (auto slot = getAnalysisSlot(); slot != nullptr && *slot != nullptr)
		(*slot)->metadata.erase(key);
}

void MultiChannelAudioBuffer::clearAllAnalysisData() noexcept
{
	jassert(getDataLock().writeAccessIsLocked());
	if (auto slot = getAnalysisSlot(); slot != nullptr && *slot != nullptr)
		(*slot)->metadata.clear();
}
}
