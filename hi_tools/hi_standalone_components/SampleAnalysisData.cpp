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

static bool validOffsets(const int32* offsets, const Header& h) noexcept
{
	if (offsets[0] != 0 || offsets[h.numSegments] != h.numElements)
		return false;

	for (int i = 1; i <= h.numSegments; ++i)
		if (offsets[i] < offsets[i - 1])
			return false;

	return true;
}

static uint8* allocateEntry(MemoryBlock& bytes, const Extent& extent)
{
	// The allocation itself need not be 16-byte aligned. The logical entry starts at the aligned header.
	bytes.setSize(extent.payloadStart + extent.payloadBytes + kAlignment - 1);
	return snapPointerToAlignment(static_cast<uint8*>(bytes.getData()), kAlignment);
}

static bool copyEntry(MemoryBlock& bytes, const Layout& layout, const View& source)
{
	const Header h { layout.segmented, layout.elementSize, layout.elementAlignment,
	                 source.numElements, source.numSegments };
	Extent extent;
	if (!extent.calculate(h) || (h.numElements != 0 && source.elements == nullptr)
	    || (source.offsets != nullptr) != (h.segmented != 0))
		return false;

	if (h.segmented && !validOffsets(source.offsets, h))
		return false;

	auto base = allocateEntry(bytes, extent);
	if (base == nullptr)
		return false;
	memcpy(base, &h, sizeof(h));
	if (extent.offsetBytes != 0)
		memcpy(base + sizeof(h), source.offsets, extent.offsetBytes);
	const auto prefix = sizeof(h) + extent.offsetBytes;
	zeromem(base + prefix, extent.payloadStart - prefix);
	if (extent.payloadBytes != 0)
		memcpy(base + extent.payloadStart, source.elements, extent.payloadBytes);
	return true;
}

// Native endian numerical payloads. A different byte order fails the magic check, not a byte swap of unknown T.
static constexpr uint32 kMagic = 0x48415343;
static constexpr uint32 kVersion = 1;

/** Detect accidental corruption of the complete snapshot, including keys and counts. Not a schema hash. */
struct Snapshot
{
	void update(const uint8* data, size_t length) noexcept
	{
		for (size_t i = 0; i < length; ++i)
			checksum = (checksum ^ data[i]) * 16777619u;
	}

	bool write(OutputStream& output, const void* data, size_t length)
	{
		update(static_cast<const uint8*>(data), length);
		return output.write(data, length);
	}

	bool read(InputStream& input, void* data, size_t length)
	{
		auto dst = static_cast<uint8*>(data);
		while (length != 0)
		{
			const int n = input.read(dst, (int)jmin(length, (size_t)INT_MAX));
			if (n <= 0)
				return false;

			update(dst, (size_t)n);
			dst += n;
			length -= (size_t)n;
		}

		return true;
	}

	uint32 checksum = 2166136261u;
};
}

bool MultiChannelAudioBuffer::AnalysisData::writeToStream(OutputStream& output) const
{
	using namespace sample_cache;
	uint32 count = 0;
	for (const auto& pair : metadata)
		if (pair.second.policy == Persistent)
			++count;

	Snapshot snapshot;
	const uint32 prefix[] = { kMagic, kVersion, count };
	if (!snapshot.write(output, prefix, sizeof(prefix)))
		return false;

	for (const auto& pair : metadata)
	{
		if (pair.second.policy != Persistent)
			continue;

		const auto& bytes = pair.second.bytes;
		auto base = snapPointerToAlignment(static_cast<const uint8*>(bytes.getData()), kAlignment);
		// Exclude allocation slack on both sides, independent of the address chosen by the allocator.
		if (!snapshot.write(output, &pair.first, sizeof(pair.first))
		    || !snapshot.write(output, base, bytes.getSize() - (kAlignment - 1)))
			return false;
	}

	return output.write(&snapshot.checksum, sizeof(snapshot.checksum));
}

bool MultiChannelAudioBuffer::AnalysisData::readFromStream(InputStream& input)
{
	using namespace sample_cache;
	Snapshot snapshot;
	uint32 prefix[3];
	if (!snapshot.read(input, prefix, sizeof(prefix)) || prefix[0] != kMagic || prefix[1] != kVersion)
		return false;

	// Require a bounded stream. Never allocate from an unchecked count in a truncated cache.
	const auto available = input.getNumBytesRemaining();
	if (available < 4 || (int64)prefix[2] > (available - 4) / (int64)(sizeof(Header) + sizeof(int32)))
		return false;

	for (uint32 i = 0; i < prefix[2]; ++i)
	{
		int32 key;
		Header h;
		Extent extent;
		if (!snapshot.read(input, &key, sizeof(key)) || !snapshot.read(input, &h, sizeof(h))
		    || !extent.calculate(h) || metadata.count(key) != 0)
			return false;

		const auto length = extent.payloadStart + extent.payloadBytes - sizeof(h);
		if (input.getNumBytesRemaining() < (int64)length + 4)
			return false;

		Entry entry;
		auto base = allocateEntry(entry.bytes, extent);
		if (base == nullptr || !snapshot.read(input, base + sizeof(h), length))
			return false;

		memcpy(base, &h, sizeof(h));
		if (h.segmented && !validOffsets(reinterpret_cast<const int32*>(base + sizeof(h)), h))
			return false;

		metadata.emplace(key, std::move(entry));
	}

	const auto expected = snapshot.checksum;
	uint32 actual;
	return snapshot.read(input, &actual, sizeof(actual)) && expected == actual && input.getNumBytesRemaining() == 0;
}

void MultiChannelAudioBuffer::resetAnalysisForSourceChange() noexcept
{
	jassert(activeAnalysis == nullptr && getDataLock().writeAccessIsLocked());
	analysisData = nullptr;
	analysisRestoreAllowed = true;
}

bool MultiChannelAudioBuffer::restoreAnalysisData(InputStream& input, SampleReference* sample)
{
	jassert(getDataLock().writeAccessIsLocked());
	if (activeAnalysis != nullptr || (sample == nullptr && (isXYZ() || !analysisRestoreAllowed)))
		return false;

	auto& slot = sample != nullptr ? sample->analysisData : analysisData;
	if (slot != nullptr)
		return false;

	try
	{
		AnalysisData::Ptr next = new AnalysisData();
		if (!next->readFromStream(input))
			return false;

		slot = next;
		return true;
	}
	catch (const std::bad_alloc&)
	{
		return false;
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
		try
		{
			slot = new AnalysisData();
		}
		catch (const std::bad_alloc&)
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
	frame.detachWriter();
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
		auto& cache = **slot;
		const auto previous = cache.metadata.find(key);
		const bool changed = policy == Persistent
			|| (previous != cache.metadata.end() && previous->second.policy == Persistent);
		cache.metadata.insert_or_assign(key, std::move(next));
		cache.dirty |= changed;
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
	auto slot = getAnalysisSlot();
	if (slot == &analysisData)
		analysisRestoreAllowed = false;

	if (slot != nullptr && *slot != nullptr)
	{
		auto& cache = **slot;
		const auto it = cache.metadata.find(key);
		if (it != cache.metadata.end())
		{
			cache.dirty |= it->second.policy == Persistent;
			cache.metadata.erase(it);
		}
	}
}

void MultiChannelAudioBuffer::clearAllAnalysisData() noexcept
{
	jassert(getDataLock().writeAccessIsLocked());
	auto slot = getAnalysisSlot();
	if (slot == &analysisData)
		analysisRestoreAllowed = false;

	if (slot != nullptr && *slot != nullptr)
	{
		auto& cache = **slot;
		for (const auto& item : cache.metadata)
			cache.dirty |= item.second.policy == Persistent;
		cache.metadata.clear();
	}
}
}
