#pragma once

#include <optional>

namespace snex { namespace jit { namespace fft_binding
{
using namespace juce;
using namespace Types;

using ProcessorBase = scriptnode::wrap::fft_detail::Processor;
using Player = scriptnode::wrap::fft_detail::PlayerProcessor;
using Mode = ProcessorBase::ProcessingMode;

/** Inline native storage. Keep the player-only provider and transport state out of other modes. */
template <class Engine> struct EngineState final : Engine
{
	using State = EngineState<Engine>;
	static constexpr bool isPlayer = std::is_same_v<Engine, Player>;
	explicit EngineState(Mode m) : Engine(m) {}
	using Engine::setOutputFactor;

	// Child callbacks are emitted by the wrapper inliners, not dispatched through a native T.
	void prepareChild(PrepareSpecs ps) override
	{
		spectralSpecs = ps;
		changed = true;
	}

	// Native transport changes request the inlined child reset before the next spectral callback.
	void resetChild() override { resetRequested = true; }
	bool resetRequested = false;

	using Lock = hise::SimpleReadWriteLock;
	Lock callbacks;
	PrepareSpecs spectralSpecs;
	bool changed = false;

	/** Stack-only guard spanning the native operations and the inlined SNEX child callbacks.
	    Setters acquire the engine's own configuration lock internally, so use a separate outer lock. */
	struct Session
	{
		void start(State& s, int writing)
		{
			state = &s;
			if (writing)
			{
				writer.emplace(s.callbacks);
				s.changed = false;
				// Structural setters can reprepare the inlined child after the native setter returns.
				if (writing == 2 && s.spectralSpecs.voiceIndex != nullptr)
				{
					prepareScope.emplace(s.spectralSpecs.voiceIndex);
					detector.emplace(s.spectralSpecs);
				}
			}
			else
				reader.emplace(s.callbacks);
		}

		int reset()
		{
			if (!reader || !*reader)
				return 0;
			state->resetEngine();
			return 1;
		}

		int beginPlayback()
		{
			if (!reader || !*reader || state->channels == 0)
				return 0;

			if (state->externalData.obj != nullptr)
			{
				provider.emplace(state);
				if (!*provider)
					return 0;
			}

			state->resetRequested = false;
			ready = state->preparePlayback();
			return state->resetRequested;
		}

		int handleEvent(HiseEvent& e)
		{
			if (!reader || !*reader || !e.isNoteOn())
				return 0;
			state->resetRequested = false;
			state->startNote(e);
			return state->resetRequested;
		}

		int next(ProcessDataDyn& data)
		{
			if (!reader)
				return 0;

			const bool input = state->needsHostInput();
			if (!*reader || !ready || state->channels == 0 || state->channels != data.getNumChannels())
			{
				if (!input)
					for (int c = 0; c < data.getNumChannels(); ++c)
						FloatVectorOperations::clear(data.getRawDataPointers()[c], data.getNumSamples());
				return 0;
			}

			// Always finish the previous frame, even when it ended exactly at the block boundary.
			if (spectrum)
				state->endFrame();

			while (offset < data.getNumSamples())
			{
				if (state->remaining > 0)
					offset += state->transfer(data.getRawDataPointers(), offset, data.getNumSamples() - offset);

				// Consume complete input windows immediately. Only prime/generate on output demand.
				if (state->remaining == 0 && (input || offset < data.getNumSamples()))
				{
					if (!input)
						state->scheduleOutputFrame();
					state->beginFrame();
					// ProcessDataDyn is non-copyable. Borrow the plan's planes for this callback.
					auto planes = state->transform.spectrum();
					spectrum.emplace(planes.getRawDataPointers(), planes.getNumSamples(), planes.getNumChannels());
					return 1;
				}
			}
			return 0;
		}

		State* state = nullptr;
		std::optional<Lock::ScopedMultiWriteLock> writer;
		std::optional<snex::Types::PolyHandler::ScopedPrepareError> prepareScope;
		std::optional<scriptnode::ScopedErrorDetector> detector;
		std::optional<Lock::ScopedTryReadLock> reader;
		// Release the provider before the outer configuration guard.
		std::conditional_t<isPlayer, std::optional<scriptnode::DataTryReadLock>, bool> provider {};
		bool ready = !isPlayer;
		std::optional<ProcessDataDyn> spectrum;
		int offset = 0;
	};

	static void prepare(State* s, PrepareSpecs* ps) { s->rebuild(*ps, false); }
	static FFTInfo* frame(State* s) { return &s->info; }
};

using State = EngineState<ProcessorBase>;
using PlayerState = EngineState<Player>;

/** Compiler and minimal loader share callback addresses but not compiler type descriptions. */
template <Mode M> struct NativeState
{
	using Engine = std::conditional_t<M == Mode::ExternalData, PlayerState, State>;
	using Session = typename Engine::Session;
	static void construct(void* p) { new (p) Engine(M); }
	static void destruct(void* p) { static_cast<Engine*>(p)->~Engine(); }
	static void setFFTSize(Engine* s, double v) { s->setFFTSize(v); }
	static void setWindowType(Engine* s, double v) { s->setWindowType(v); }
	static void setOverlap(Engine* s, double v) { s->setOverlap(v); }
	static void setDataFormat(Engine* s, double v) { s->setDataFormat(v); }
	static int getFFTSize(Engine* s) { return s->getFFTSize(); }
	static int getHopSize(Engine* s) { return s->getHopSize(); }
	static int getLatency(Engine* s) { return s->getLatency(); }
	static int changed(Engine* s) { return s->changed; }
	static void setOutputHopSize(Engine* s, double v) { s->setOutputFactor(v); }
	static void setPosition(Engine* s, double v) { s->setPosition(v); }
	static void setInputHopSize(Engine* s, double v) { s->setInputHopSize(v); }
	static void setLoopEnabled(Engine* s, double v) { s->setLoopEnabled(v); }
	static void setPositionMode(Engine* s, double v) { s->setPositionMode(v); }
	static double getPosition(Engine* s) { return s->getPosition(); }
	static auto* getCurrentSample(Engine* s) { return &s->getCurrentSample(); }
	static int setExternalData(Engine* s, const snex::ExternalData* d, int index)
	{
		s->resetRequested = false;
		s->setExternalData(*d, index);
		return s->resetRequested;
	}
	static PrepareSpecs* specs(Engine* s) { return &s->spectralSpecs; }
	static void start(Engine* s, Session* p, int w) { p->start(*s, w); }
};

template <class Engine> struct NativeSession
{
	using Session = typename Engine::Session;
	static void construct(void* p) { new (p) Session(); }
	static void destruct(void* p) { static_cast<Session*>(p)->~Session(); }
	static int next(Session* p, ProcessDataDyn* d) { return p->next(*d); }
	static int reset(Session* p) { return p->reset(); }
	static int childPrepared(Session* p) { return !p->detector || p->detector->isOk(); }
	static ProcessDataDyn* spectrum(Session* p) { return &*p->spectrum; }
	static int handleEvent(Session* p, HiseEvent* e) { return p->handleEvent(*e); }
	static int beginPlayback(Session* p) { return p->beginPlayback(); }
};

}}} // namespace snex::jit::fft_binding
