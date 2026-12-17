// Debug-only DLL diagnostic. HISE owns the buffer and the lock throughout each call.
namespace scriptnode
{
namespace dll
{
namespace analysis_probe
{
using Buffer = hise::MultiChannelAudioBuffer;
using Descriptor = snex::ExternalData;
static constexpr int kKey = 1240;
static constexpr Buffer::AnalysisLayout kLayout { sizeof(float), alignof(float), 1 };

#if HI_EXPORT_AS_PROJECT_DLL
DLL_EXPORT bool publishAnalysisProbe(const Descriptor* ed, bool seeded)
{
	// First exercise lazy host allocation. On the second call read and erase a host-created entry.
	Buffer::AnalysisView view;
	if (seeded)
	{
		if (!ed->lookupAnalysisData(kKey, kLayout, view) || view.numElements != 0)
			return false;
		ed->clearAnalysisData(kKey);
	}

	if (ed->hasAnalysisData(kKey, kLayout))
		return false;

	snex::Types::heap<float> scratch;
	scratch.setSize(2);
	if (scratch.size() != 2)
		return false;
	scratch[0] = 0.25f;
	scratch[1] = 0.75f;
	int32 offsets[] = { 0, 1, 1, 2 };
	if (!ed->storeAnalysisData(kKey, Buffer::Persistent, kLayout, { scratch.begin(), offsets, 2, 3 }))
		return false;

	return ed->lookupAnalysisData(kKey, kLayout, view) && view.elements != scratch.begin() && view.offsets != offsets;
}
#elif USE_BACKEND
static bool verify(const Descriptor& ed)
{
	Buffer::AnalysisView view;
	if (!ed.lookupAnalysisData(kKey, kLayout, view) || view.numElements != 2 || view.numSegments != 3
	    || view.elements == nullptr || view.offsets == nullptr)
		return false;

	const auto data = static_cast<const float*>(view.elements);
	return data[0] == 0.25f && data[1] == 0.75f && view.offsets[0] == 0 && view.offsets[1] == 1
	       && view.offsets[2] == 1 && view.offsets[3] == 2;
}

static void start(DynamicLibrary& library, std::unique_ptr<Buffer>& buffer)
{
	using Publish = bool (*)(const Descriptor*, bool);
	auto publish = reinterpret_cast<Publish>(library.getFunction("publishAnalysisProbe"));
	if (publish == nullptr)
	{
		DBG("Analysis storage probe skipped: load a Debug project DLL");
		return;
	}

	buffer = std::make_unique<Buffer>();
	const Descriptor ed(buffer.get(), 0);
	SimpleReadWriteLock::ScopedWriteLock lock(buffer->getDataLock());
	const int32 zero = 0;
	if (!publish(&ed, false) || !verify(ed)
	    || !ed.storeAnalysisData(kKey, Buffer::Persistent, kLayout, { nullptr, &zero, 0, 0 })
	    || !publish(&ed, true) || !verify(ed))
	{
		DBG("Analysis storage probe FAILED during DLL publication");
		jassertfalse;
		return;
	}
	DBG("Analysis storage probe passed: DLL publication");
}

static void finish(Buffer& buffer)
{
	const Descriptor ed(&buffer, 0);
	SimpleReadWriteLock::ScopedWriteLock lock(buffer.getDataLock());
	const auto ok = verify(ed);
	ed.clearAllAnalysisData();
	if (!ok || ed.hasAnalysisData(kKey, kLayout))
	{
		DBG("Analysis storage probe FAILED after DLL close");
		jassertfalse;
		return;
	}
	DBG("Analysis storage probe passed: host lookup and clear after DLL close");
}
#endif
}
}
}
