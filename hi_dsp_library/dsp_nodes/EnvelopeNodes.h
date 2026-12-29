/*  ===========================================================================
 *
 *   This file is part of HISE.
 *   Copyright 2016 Christoph Hart
 *
 *   HISE is free software: you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, either version 3 of the License, or
 *   (at your option) any later version.
 *
 *   HISE is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
 *
 *   Commercial licenses for using HISE in an closed source project are
 *   available on request. Please visit the project's website to get more
 *   information about commercial licensing:
 *
 *   http://www.hise.audio/
 *
 *   HISE is based on the JUCE library,
 *   which also must be licensed for commercial applications:
 *
 *   http://www.juce.com
 *
 *   ===========================================================================
 */

#pragma once




namespace scriptnode {
using namespace juce;
using namespace hise;
using namespace snex;
using namespace snex::Types;

namespace envelope
{

namespace pimpl
{
template <typename ParameterType> struct envelope_base: public control::pimpl::parameter_node_base<ParameterType>,
														public polyphonic_base
{
    envelope_base(const Identifier& id_):
	  control::pimpl::parameter_node_base<ParameterType>(id_),
	  polyphonic_base(id_, true),
	  id(id_)
	{
		cppgen::CustomNodeProperties::addModOutput(id, modulationOutputNames());
	}

	static StringArray modulationOutputNames() { return { "CV", "Gate" }; }

	virtual ~envelope_base() {};

	template <typename BaseType> void postProcess(BaseType& t, bool wasActive, double lastValue)
	{
		static_assert(std::is_base_of<envelope_base, BaseType>(), "not a base class");

		auto thisActive = t.isActive();

		if (thisActive)
		{
			float mv = (float)t.getModValue();
			FloatSanitizers::sanitizeFloatNumber(mv);
			this->getParameter().template call<0>((double)mv);
		}

		if (thisActive != wasActive)
		{
			this->getParameter().template call<1>((double)(int)thisActive);
			this->getParameter().template call<0>(0.0);
		}
	}

	virtual void initialise(ObjectWithValueTree* n)
	{
		this->p.initialise(n);

		if constexpr (!ParameterType::isStaticList())
		{
			this->getParameter().numParameters.storeValue(2, nullptr);
			this->getParameter().updateParameterAmount({}, 2);
		}
	}

	static constexpr bool isProcessingHiseEvent() { return true; }

	void resetNoteCounter()
	{
		numKeys = 0;
	}

	void sendGateOffAtReset()
	{
		this->getParameter().template call<1>(0.0);
		this->getParameter().template call<0>(0.0);
	}

	bool handleKeyEvent(HiseEvent& e, bool& newValue)
	{
		if (e.isAllNotesOff())
		{
			numSustainedKeys = 0;
			numKeys = 0;
			newValue = false;
			return true;
		}

		if (e.isControllerOfType(64))
		{
			auto wasPedal = pedal;
			pedal = e.getControllerValue() > 64;

			if (!pedal && wasPedal)
			{
				numKeys = jmax(0, numKeys - numSustainedKeys);
				numSustainedKeys = 0;
				newValue = false;
				return numKeys == 0;
			}
		}

		if (e.isNoteOn())
		{
			numKeys++;
			newValue = true;
			return numKeys == 1;
		}
		if (e.isNoteOff())
		{
			if (pedal)
			{
				numSustainedKeys++;
				return false;
			}
			else
			{
				newValue = false;
				numKeys = jmax(0, numKeys - 1);
				return numKeys == 0;
			}
		}

		return false;
	}

	Identifier getId() { return id; }

private:

	Identifier id;
	bool pedal = false;
	int numKeys = 0;
	int numSustainedKeys = 0;

	JUCE_DECLARE_WEAK_REFERENCEABLE(envelope_base);
};

struct ahdsr_base: public mothernode,
				   public data::display_buffer_base<true>
{
	enum Parameters
	{
		Attack,
		AttackLevel,
		Hold,
		Decay,
		Sustain,
		Release,
		AttackCurve,
		Retrigger,
		Gate,
		numParameters
	};

	struct AhdsrRingBufferProperties : public SimpleRingBuffer::PropertyObject
	{
		static constexpr int PropertyIndex = 2002;

		int getClassIndex() const override { return PropertyIndex; }

		AhdsrRingBufferProperties(SimpleRingBuffer::WriterBase* b) :
			PropertyObject(b),
			base(getTypedBase<ahdsr_base>())
		{}

		RingBufferComponentBase* createComponent() { return new AhdsrGraph(); }

		bool validateInt(const Identifier& id, int& v) const override;

		Path createPath(Range<int> sampleRange, Range<float> valueRange, Rectangle<float> targetBounds, double) const override;

		void transformReadBuffer(AudioSampleBuffer& b) override
		{
			jassert(b.getNumChannels() == 1);
			jassert(b.getNumSamples() == 9);

			if (base != nullptr)
				FloatVectorOperations::copy(b.getWritePointer(0), base->uiValues, 9);
		}

		WeakReference<ahdsr_base> base;
	};

	enum InternalChains
	{
		AttackTimeChain = 0,
		AttackLevelChain,
		DecayTimeChain,
		SustainLevelChain,
		ReleaseTimeChain,
		numInternalChains
	};

	ahdsr_base();

	virtual ~ahdsr_base() {};

	/** @internal The container for the envelope state. */
	struct state_base
	{
		/** The internal states that this envelope has */
		enum EnvelopeState
		{
			ATTACK, ///< attack phase (isPlaying() returns \c true)
			HOLD, ///< hold phase
			DECAY, ///< decay phase
			SUSTAIN, ///< sustain phase (isPlaying() returns \c true)
			RETRIGGER, ///< retrigger phase (monophonic only)
			RELEASE, ///< attack phase (isPlaying() returns \c true)
			IDLE ///< idle state (isPlaying() returns \c false.
		};
		 
		state_base();;

		/** Calculate the attack rate for the state. If the modulation value is 1.0f, they are simply copied from the envelope. */
		void setAttackRate(float rate);;

		/** Calculate the decay rate for the state. If the modulation value is 1.0f, they are simply copied from the envelope. */
		void setDecayRate(float rate);;

		/** Calculate the release rate for the state. If the modulation value is 1.0f, they are simply copied from the envelope. */
		void setReleaseRate(float rate);;

		float tick();

		float getUIPosition(double delta);

		void refreshAttackTime();
		void refreshDecayTime();
		void refreshReleaseTime();

		void updateAfterSampleRateChange()
		{
			refreshAttackTime();
			refreshDecayTime();
			refreshReleaseTime();
		}

		const ahdsr_base* envelope = nullptr;

		/// the uptime
		int holdCounter;
		float current_value = 0.0f;

		int leftOverSamplesFromLastBuffer = 0;

		/** The ratio in which the attack time is altered. This is calculated by the internal ModulatorChain attackChain*/
		float modValues[5];

		float attackTime;

		float attackLevel = 0.5f;
		float attackCoef = 0.0f;
		float attackBase = 1.0f;

		float decayTime;
		float decayCoef = 0.0f;
		float decayBase = 1.0f;

		float releaseTime;
		float releaseCoef = 0.0f;
		float releaseBase = 1.0f;
		float release_delta;

		float lastSustainValue;
		bool active = false;

		EnvelopeState current_state;
	};

	void calculateCoefficients(float timeInMilliSeconds, float base, float maximum, float &stateBase, float &stateCoeff) const;

	void setBaseSampleRate(double sr)
	{
		sampleRate = sr;
	}

	void setDisplayValue(int index, float value, bool convertDbValues=true)
	{
		if (convertDbValues && (index == 1 || index == 4))
		{
			value = Decibels::gainToDecibels(jlimit(0.0f, 1.0f, value));
		}
			
		if(rb != nullptr)
			rb->getUpdater().sendContentChangeMessage(sendNotificationAsync, index);

		uiValues[index] = value;
	}

	float getSampleRateForCurrentMode() const;

	void refreshUIPath(Path& p, Point<float>& position);

	void registerPropertyObject(SimpleRingBuffer::Ptr rb) override
	{
		rb->registerPropertyObject<AhdsrRingBufferProperties>();
	}

	void setAttackRate(float rate);
	void setDecayRate(float rate);
	void setReleaseRate(float rate);
	void setSustainLevel(float level);
	void setHoldTime(float holdTimeMs);
	void setTargetRatioA(float targetRatio);
	void setTargetRatioDR(float targetRatio);

	float calcCoef(float rate, float targetRatio) const;

	void setAttackCurve(float newValue);
	void setDecayCurve(float newValue);

	double sampleRate = 44100.0;
	float inputValue;
	float attack;
	float attackLevel;
	float attackCurve;
	float decayCurve;
	float hold;
	float holdTimeSamples;
	float attackBase;
	float decay;
	float decayCoef;
	float decayBase;
	float targetRatioDR;
	float sustain;
	float release;
	float releaseCoef;
	float releaseBase;
	float release_delta;

	float uiValues[9];

	bool retrigger = false;

	JUCE_DECLARE_WEAK_REFERENCEABLE(ahdsr_base);
};

struct simple_ar_base : public mothernode,
					    public data::display_buffer_base<true>
{
	struct PropertyObject : public hise::SimpleRingBuffer::PropertyObject
	{
		static constexpr int PropertyIndex = 2001;
		PropertyObject(SimpleRingBuffer::WriterBase* p) :
			SimpleRingBuffer::PropertyObject(p),
			parent(getTypedBase<simple_ar_base>())
		{};

		int getClassIndex() const override { return PropertyIndex; }

		RingBufferComponentBase* createComponent() override { return nullptr; }

		bool validateInt(const Identifier& id, int& v) const override;;
		void transformReadBuffer(AudioSampleBuffer& b) override;

		WeakReference<simple_ar_base> parent;
	};

	virtual ~simple_ar_base() {};

	void registerPropertyObject(SimpleRingBuffer::Ptr rb) override
	{
		rb->registerPropertyObject<PropertyObject>();
	}

	void setDisplayValue(int index, double value);

protected:

	struct State
	{
		State() :
			env(10.0f, 10.0f)
		{};

		EnvelopeFollower::AttackRelease env;
		float targetValue = 0.0f;
		float lastValue = 0.0f;
		double linearRampValue = 0.0f;
		bool active = false;
		bool smoothing = false;
		double upRampDelta = 0.0f;
		double downRampDelta = 0.0f;
		float curve = 0.0f;
		
		float tick();

		void setAttack(double attackMs)
		{
			env.setAttackDouble(attackMs);
			recalculateLinearAttackTime();
		}

		void setRelease(double releaseMs)
		{
			env.setReleaseDouble(releaseMs);
			recalculateLinearAttackTime();
		}

		void setSampleRate(double sr)
		{
			env.setSampleRate(sr);
			recalculateLinearAttackTime();
		}

		void recalculateLinearAttackTime();

		void setAttackCurve(double newCurve)
		{
			curve = newCurve;
		}

		void setGate(bool on)
		{
			auto isOn = targetValue == 1.0;

			if (isOn != on)
			{
				targetValue = on ? 1.0f : 0.0f;
				smoothing = true;
			}
		}

		void reset()
		{
			active = false;
			smoothing = false;
			env.reset();
			targetValue = 0.0f;
			lastValue = targetValue;
			linearRampValue = 0.0f;
		}
	};

private:

	double uiValues[3];

	JUCE_DECLARE_WEAK_REFERENCEABLE(simple_ar_base);
};

}



/** @node envelope.simple_ar
 *  Applies an attack and release envelope that holds at full level while the gate is open.
 *  @param Attack: Time in milliseconds to reach full level.
 *  @param Release: Time in milliseconds to fade out after the gate closes.
 *  @param AttackCurve: Curvature of the rise to full level.
 *  @param Gate: Opens or releases the envelope manually.
 *  @output CV: Current envelope level.
 *  @output Gate: Activity signal that stays high through the release stage.
 *  @callback reset: Clears the held notes and envelope level and switches the gate output off.
 *  @callback handleHiseEvent: Note-on opens the gate and note-off releases it.
 *  @tags envelope, attack, release
 *  @see envelope.ahdsr
 *  @hint Use the Gate output rather than the note-off event to end a voice after its release.
 */
template <int NV, typename ParameterType> struct simple_ar: public pimpl::envelope_base<ParameterType>,
															     public pimpl::simple_ar_base
{
	static constexpr int NumVoices = NV;

	enum Parameters
	{
		Attack,
		Release,
		Gate,
		AttackCurve
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Attack, simple_ar);
		DEF_PARAMETER(Release, simple_ar);
		DEF_PARAMETER(Gate, simple_ar);
		DEF_PARAMETER(AttackCurve, simple_ar);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	static constexpr bool isPolyphonic() { return NumVoices > 1; }

	SN_NODE_ID("simple_ar");
	SN_GET_SELF_AS_OBJECT(simple_ar);

	simple_ar(): pimpl::envelope_base<ParameterType>(getStaticId()) {}

	void setAttack(double ms)
	{
		setDisplayValue(0, ms);

		for (auto& s : states)
			s.setAttack(ms);
	}

	void setRelease(double ms)
	{
		setDisplayValue(1, ms);

		for (auto& s : states)
			s.setRelease(ms);
	}

	void setAttackCurve(double curve)
	{
		curve = jlimit(0.0, 1.0, curve);
		setDisplayValue(2, curve);

		for (auto& s : states)
			s.setAttackCurve(curve);
	}

	void prepare(PrepareSpecs ps)
	{
		states.prepare(ps);

		for (auto& s : states)
			s.setSampleRate(ps.sampleRate);

		reset();
	}

	void reset()
	{
		this->resetNoteCounter();

		for (auto& s : states)
			s.reset();

		this->sendGateOffAtReset();
	}

	void handleHiseEvent(HiseEvent& e)
	{
		if constexpr (isPolyphonic())
		{
			if (e.isNoteOnOrOff())
				setGate(e.isNoteOn() ? 1.0 : 0.0);
		}
		else
		{
			bool value;

			if (this->handleKeyEvent(e, value))
				setGate(value ? 1.0 : 0.0);
		}
	}

	template <typename FrameDataType> void processFrame(FrameDataType& d)
	{
		auto& s = states.get();

		auto thisActive = s.active;
		auto& thisValue = s.lastValue;

        thisValue = s.tick();

		for (auto& v : d)
			v *= thisValue;

		this->postProcess(*this, thisActive, thisValue);
	}

	template <typename ProcessDataType> void process(ProcessDataType& d)
	{
		auto& s = states.get();

		auto thisActive = s.active;
		auto& thisValue = s.lastValue;

		if (d.getNumChannels() == 1)
		{
			for (auto& v : d[0])
            {
                thisValue = s.tick();
                v *= thisValue;
            }

		}
		else
		{
			auto fd = d.template as<ProcessData<2>>().toFrameData();

			while (fd.next())
			{
				auto thisValue = s.tick();
				for (auto& v : fd)
					v *= thisValue;
			}
		}

		this->postProcess(*this, thisActive, thisValue);
	}

	void setGate(double v)
	{
		setDisplayValue(3, v);

		auto a = v > 0.5;

		for (auto& s : states)
			s.setGate(a);
	}

	double getModValue() const
	{
		return states.get().lastValue;
	}

	bool isActive() const
	{
		return states.get().active;
	}

	void createParameters(ParameterDataList& data)
	{
		{
			DEFINE_PARAMETERDATA(simple_ar, Attack);
			p.setRange({ 0.0, 1000.0, 0.1 });
			p.info.textConverter = parameter::pod::Time;
			p.setSkewForCentre(100.0);
			p.setDefaultValue(10.0);
			data.add(std::move(p));
		}

		{
			DEFINE_PARAMETERDATA(simple_ar, Release);
			p.setRange({ 0.0, 1000.0, 0.1 });
			p.info.textConverter = parameter::pod::Time;
			p.setSkewForCentre(100.0);
			p.setDefaultValue(10.0);
			data.add(std::move(p));
		}

		{
			DEFINE_PARAMETERDATA(simple_ar, Gate);
			p.setRange({ 0.0, 1.0, 1.0 });
			p.setParameterValueNames({ "Off", "On" });
			p.setDefaultValue(0.0);
			data.add(std::move(p));
		}

		{
			DEFINE_PARAMETERDATA(simple_ar, AttackCurve);
			p.setRange({ 0.0, 1.0 });
			p.info.textConverter = parameter::pod::NormalizedPercentage;
			p.setDefaultValue(0.0);
			data.add(std::move(p));
		}
	}

	PolyData<State, NumVoices> states;
};

/** @node envelope.ahdsr
 *  Multiplies the audio signal by an attack, hold, decay, sustain and release envelope.
 *  @param Attack: Time to reach the attack level in milliseconds.
 *  @param AttackLevel: Peak level reached at the end of the attack.
 *  @param Hold: Time to stay at the attack level in milliseconds.
 *  @param Decay: Time to fall from the attack level to the sustain level in milliseconds.
 *  @param Sustain: Level held while the gate remains open after decay.
 *  @param Release: Time to fade out after the gate closes in milliseconds.
 *  @param AttackCurve: Curvature of the attack segment.
 *  @param Retrigger: Controls how a new trigger affects an active envelope.
 *  @param Gate: Opens or releases the envelope. Note events can also drive this input.
 *  @output CV: Envelope level sent after processing a block or frame.
 *  @output Gate: Reports envelope activity, including the release tail. Connect to `@life.KillVoice`.
 *  @callback prepare: Updates envelope timing for the sample rate.
 *  @callback reset: Returns the envelope to idle. In mono mode also clears both outputs.
 *  @tags envelope, modulation, ahdsr
 *  @see envelope.simple_ar
 *  @warning Place the envelope in the audio graph, not in an offline control chain.
 */
template <int NV, typename ParameterType> struct ahdsr : public pimpl::envelope_base<ParameterType>,
														 public pimpl::ahdsr_base
{
	

	ahdsr():
		pimpl::envelope_base<ParameterType>(getStaticId())
	{
		for (auto& s : states)
		{
			s.envelope = this;

			// This makes it use the mod value...
			s.modValues[ahdsr_base::AttackTimeChain] = 0.5f;
			s.modValues[ahdsr_base::ReleaseTimeChain] = 0.5f;
			s.modValues[ahdsr_base::DecayTimeChain] = 0.5f;
		}
			
	}

	static constexpr int NumVoices = NV;

	SN_POLY_NODE_ID("ahdsr");
	SN_GET_SELF_AS_OBJECT(ahdsr);

	static constexpr bool isProcessingHiseEvent() { return true; }

	void prepare(PrepareSpecs ps)
	{
		states.prepare(ps);

		setBaseSampleRate(ps.sampleRate);
		ballUpdater.limitFromBlockSizeToFrameRate(ps.sampleRate, ps.blockSize);

		for (state_base& s : states)
			s.updateAfterSampleRateChange();
	}

	void reset()
	{
		this->resetNoteCounter();

		for (state_base& s : states)
			s.current_state = pimpl::ahdsr_base::state_base::IDLE;

		if constexpr (!isPolyphonic())
			this->sendGateOffAtReset();
	}

	void handleHiseEvent(HiseEvent& e)
	{
		if constexpr (isPolyphonic())
		{
			if (e.isNoteOnOrOff())
				setGate(e.isNoteOn() ? 1.0 : 0.0);
		}
		else
		{
			bool value;

			auto shouldRetrigger = e.isNoteOn() && retrigger;

			if (this->handleKeyEvent(e, value) || shouldRetrigger)
				setGate((value || shouldRetrigger) ? 1.0 : 0.0);
		}
	}

	template <typename T> void process(T& data)
	{
		auto& s = states.get();

		auto thisActive = s.active;
		auto thisValue = s.current_value;

		if (data.getNumChannels() == 1)
		{
			for (auto& v : data[0])
				v *= s.tick();
		}
		else
		{
			auto fd = data.template as<ProcessData<2>>().toFrameData();

			while (fd.next())
			{
				auto modValue = s.tick();
				for (auto& v : fd)
					v *= modValue;
			}
		}

		this->postProcess(*this, thisActive, thisValue);
		updateBallPosition(data.getNumSamples());
	}

	template <typename T> void processFrame(T& data)
	{
		auto& s = states.get();
		auto thisActive = s.active;
		auto thisValue = s.current_value;

		auto modValue = s.tick();

		for (auto& v : data)
			v *= modValue;

		this->postProcess(*this, thisActive, thisValue);
		updateBallPosition(1);
	}

	void setGate(double v)
	{
		setParameter<Parameters::Gate>(v);
	}

	void updateBallPosition(int numSamples)
	{
		if (ballUpdater.shouldUpdate(numSamples) && rb != nullptr)
		{
			auto& s = states.get();

			if (s.current_state != lastState)
			{
				lastTimeSamples = 0;
				lastState = s.current_state;
			}

			auto delta = 1000.0 * (double)lastTimeSamples / this->sampleRate;
			auto pos = s.getUIPosition(delta);

			rb->sendDisplayIndexMessage(pos);
		}
		
		lastTimeSamples += numSamples;
	}

	bool isActive() const
	{
		return states.get().active;
	}

	double getModValue() const
	{
		return (double)states.get().current_value;
	}

	template <int P> void setParameter(double value)
	{
		auto v = (float)value;

		jassert(std::isfinite(value));

		FloatSanitizers::sanitizeFloatNumber(v);

		setDisplayValue(P, v, true);

		if (P == Parameters::AttackCurve)
		{
			this->setAttackCurve(v);

			for (auto& s : states)
				s.refreshAttackTime();
		}
		else if (P == Parameters::Hold)
		{
			this->setHoldTime(v);
		}
		else if (P == Parameters::Retrigger)
		{
			this->retrigger = value > 0.5;
		}
		else
		{
			for (state_base& s : states)
			{
				switch (P)
				{
				case Parameters::Gate:
				{
					auto on = v > 0.5f;

					if (on)
					{
						if(s.current_state == state_base::IDLE)
							s.current_state = state_base::ATTACK;
						else
							s.current_state = state_base::RETRIGGER;
					}

					if (!on && s.current_state != pimpl::ahdsr_base::state_base::IDLE)
						s.current_state = state_base::RELEASE;

					break;
				}

				case Parameters::Attack:
					// We need to trick it to use the poly state value like this...
					s.setAttackRate(v * 2.0f);
					break;
				case Parameters::AttackLevel:
					s.attackLevel = v;
					s.refreshAttackTime();
					break;
				case Parameters::Decay:
					s.setDecayRate(v * 2.0f);
					break;
				case Parameters::Release:
					s.setReleaseRate(v * 2.0f);
					break;
				case Parameters::Sustain:
					s.modValues[3] = v;
					s.refreshReleaseTime();
					s.refreshDecayTime();
					break;
                default: break;
				}
			}
		}
	}

	SN_FORWARD_PARAMETER_TO_MEMBER(ahdsr);

	void createParameters(ParameterDataList& data)
	{
		InvertableParameterRange timeRange(0.0, 10000.0, 0.1);
		timeRange.setSkewForCentre(300.0);

		{
			DEFINE_PARAMETERDATA(ahdsr, Attack);
			p.setRange(timeRange);
			p.setDefaultValue(10.0);
			p.info.textConverter = parameter::pod::Time;
			data.add(p);
		}
		
		{
			DEFINE_PARAMETERDATA(ahdsr, AttackLevel);
			p.setDefaultValue(1.0);
			p.info.textConverter = parameter::pod::NormalizedPercentage;
			data.add(p);
		}

		{
			DEFINE_PARAMETERDATA(ahdsr, Hold);
			p.setRange(timeRange);
			p.setDefaultValue(20.0);
			p.info.textConverter = parameter::pod::Time;
			data.add(p);
		}

		{
			DEFINE_PARAMETERDATA(ahdsr, Decay);
			p.setRange(timeRange);
			p.setDefaultValue(300.0);
			p.info.textConverter = parameter::pod::Time;
			data.add(p);
		}

		{
			DEFINE_PARAMETERDATA(ahdsr, Sustain);
			p.setDefaultValue(0.5);
			p.info.textConverter = parameter::pod::NormalizedPercentage;
			data.add(p);
		}

		{
			DEFINE_PARAMETERDATA(ahdsr, Release);
			p.setRange(timeRange);
			p.setDefaultValue(20.0);
			p.info.textConverter = parameter::pod::Time;
			data.add(p);
		}

		{
			DEFINE_PARAMETERDATA(ahdsr, AttackCurve);
			p.setDefaultValue(0.5);
			p.info.textConverter = parameter::pod::NormalizedPercentage;
			data.add(p);
		}

		{
			DEFINE_PARAMETERDATA(ahdsr, Retrigger);
			p.setRange({ 0.0, 1.0, 1.0 });
			p.setParameterValueNames({ "Off", "On"});
			p.setDefaultValue(0.0);
			data.add(p);
		}
		{
			DEFINE_PARAMETERDATA(ahdsr, Gate);
			p.setRange({ 0.0, 1.0, 1.0 });
			p.setParameterValueNames({ "Off", "On" });
			p.setDefaultValue(0.0);
			data.add(p);
		}
	}

	ExecutionLimiter<DummyCriticalSection> ballUpdater;
	state_base::EnvelopeState lastState = state_base::IDLE;
	int lastTimeSamples = 0;

	PolyData<state_base, NumVoices> states;
};


/** @node envelope.flex_ahdsr
 *  Applies a note-driven envelope with independent attack, decay and release curves.
 *  @param Attack: Time in milliseconds to rise to the attack level.
 *  @param AttackLevel: Level reached at the end of the attack.
 *  @param Hold: Time in milliseconds to stay at the attack level.
 *  @param Decay: Time in milliseconds to reach the sustain level after the hold.
 *  @param Sustain: Level reached at the end of the decay.
 *  @param Release: Time in milliseconds to return to silence.
 *  @param AttackCurve: Shape of the rise to the attack level.
 *  @param DecayCurve: Shape of the transition to the sustain level.
 *  @param ReleaseCurve: Shape of the fade to silence.
 *  @param Mode: Selects one-shot, sustained or looping playback.
 *
 *  Trigger proceeds straight through sustain. Note holds until release. Loop repeats while the gate is open.
 *  @output CV: Current envelope level.
 *  @output Gate: Envelope activity including the release tail.
 *  @callback reset: Clears held notes and segment history and switches the gate output off.
 *  @callback handleHiseEvent: Starts the envelope on note-on and updates its gate on note-off.
 *  @tags envelope, ahdsr, loop
 *  @see envelope.ahdsr
 *  @hint Use envelope.ahdsr if you need a manual Gate input.
 */
template <int NV, typename ParameterClass, typename DragHandler=flex_ahdsr_base::DragHandlerBase> struct flex_ahdsr: public mothernode,
															  public flex_ahdsr_base,
															  public data::base,
															  public pimpl::envelope_base<ParameterClass>
															  

{
	static constexpr int NumVoices = NV;

	// Metadata Definitions ------------------------------------------------------------------------
	
	SN_POLY_NODE_ID("flex_ahdsr");
	SN_GET_SELF_AS_OBJECT(flex_ahdsr);

	static constexpr bool hasTail() { return true; };
	static constexpr bool isProcessingHiseEvent() { return true; }
	
	// Scriptnode Callbacks ------------------------------------------------------------------------
	flex_ahdsr():
	  pimpl::envelope_base<ParameterClass>(getStaticId())
	{
		parameterTimeValues[(int)State::ATTACK] = 5.0;
		parameterTimeValues[(int)State::HOLD] = 0.0;
		parameterTimeValues[(int)State::DECAY] = 300.0;
		parameterTimeValues[(int)State::RELEASE] = 300.0;
	}

	void refreshUI(float* buffer) override
	{
		auto& activeVoice = state.getWithIndex(lastStartedVoiceIndex);
		*buffer++ = parameterTimeValues[(int)State::ATTACK];
		*buffer++ = parameterTimeValues[(int)State::HOLD];
		*buffer++ = parameterTimeValues[(int)State::DECAY];
		*buffer++ = activeVoice.getUIValue(State::SUSTAIN, ParameterType::Level);
		*buffer++ = parameterTimeValues[(int)State::RELEASE];
		*buffer++ = 0.0f;
		*buffer++ = activeVoice.getUIValue(State::ATTACK, ParameterType::Level);
		*buffer++ = activeVoice.getUIValue(State::ATTACK, ParameterType::Curve);
		*buffer++ = activeVoice.getUIValue(State::DECAY, ParameterType::Curve);
		*buffer++ = activeVoice.getUIValue(State::RELEASE, ParameterType::Curve);

	}

	void initialise(ObjectWithValueTree* n)
	{
		pimpl::envelope_base<ParameterClass>::initialise(n);

		if constexpr(prototypes::check::initialise<DragHandler>::value)
			dragHandler.initialise(n);
	}

	void prepare(PrepareSpecs specs)
	{
		sr = specs.sampleRate;

		if(sr > 0)
		{
			state.prepare(specs);

			for(auto& s: state)
				s.prepare(sr);

			setState<State::ATTACK, ParameterType::Time>(parameterTimeValues[(int)State::ATTACK]);
			setState<State::HOLD, ParameterType::Time>(parameterTimeValues[(int)State::HOLD]);
			setState<State::DECAY, ParameterType::Time>(parameterTimeValues[(int)State::DECAY]);
			setState<State::RELEASE, ParameterType::Time>(parameterTimeValues[(int)State::RELEASE]);

			reset();
		}
	}

	void reset()
	{
		this->resetNoteCounter();

		for(auto& s: state)
			s.reset();

		this->sendGateOffAtReset();

		if(rb != nullptr)
			rb->sendDisplayIndexMessage(0.0);
	}

	void handleHiseEvent(HiseEvent& e)
	{
		if constexpr (isPolyphonic())
		{
			if(e.isNoteOnOrOff())
			{
				for(auto& s: state)
					s.gate(e.isNoteOn());
			}
		}
		else
		{
			bool gateOn;

			if(this->handleKeyEvent(e, gateOn))
			{
				for(auto& s: state)
					s.gate(gateOn);
			}
		}
		
	}

	template <typename T> void process(T& data)
	{
		auto& s = state.get();

		auto wasActive = s.isActiveState();

		bool stopVoice = false;

		if (data.getNumChannels() == 1)
		{
			for (auto& v : data[0])
				v *= s.calculateNewValue(stopVoice);
		}
		else
		{
			auto fd = data.template as<ProcessData<2>>().toFrameData();

			while (fd.next())
			{
				auto modValue = s.calculateNewValue(stopVoice);
				for (auto& v : fd)
					v *= modValue;
			}
		}

		this->postProcess(*this, wasActive, 1.0f);

		if(sendBallUpdate)
		{
			lastStartedVoiceIndex = state.getVoiceIndexForData(s);
			auto modDisplay = (float)(int)s.s;

			if(s.thisTime != 0.0)
				modDisplay += s.counter / s.thisTime;

			if(rb != nullptr)
				rb->sendDisplayIndexMessage(modDisplay);
		}
	}

	double getModValue() const
	{
		return state.get().prevValue;
	}

	bool isActive() const
	{
		return state.get().isActiveState();
	}

	template <typename T> void processFrame(T& data)
	{
		auto wasActive = isActive();
		bool unused;
		data[0] = state.get().calculateNewValue(unused);

		this->postProcess(*this, wasActive, 1.0f);

	}

	SimpleRingBuffer::Ptr rb;

	void setExternalData(const snex::ExternalData& d, int index) override
	{
		if (rb != nullptr && rb->getCurrentWriter() == this)
			rb->setCurrentWriter(nullptr);

		base::setExternalData(d, index);

		rb = dynamic_cast<SimpleRingBuffer*>(d.obj);

		if(rb != nullptr)
		{
			rb->setCurrentWriter(this);
			rb->registerPropertyObject<Properties>();
		}
			
	}

	SN_EMPTY_MOD;
	
	// Parameter Functions -------------------------------------------------------------------------

	struct PolyState
	{
		PolyState()
		{
			memset(data.data(), 0, sizeof(data));

			for(auto& s: data)
			{
				s.timeModValue = 1.0f;
				s.levelModValue = 1.0f;
				s.curve.set(1.0);
			}
				

			set<State::DECAY, ParameterType::Level>(0.5);
			set<State::SUSTAIN, ParameterType::Level>(0.5);
			set<State::ATTACK, ParameterType::Level>(1.0);
			set<State::HOLD, ParameterType::Level>(1.0);
		}

		template<State S, ParameterType T> void set(float newValue)
		{
			auto& v = data[(int)S];

			switch(T)
			{
			case ParameterType::Time:
				v.time = newValue;
				break;
			case ParameterType::Level:
			{
				if(S == State::ATTACK || S == State::HOLD)
				{
					originalAttackLevel = newValue;
					newValue = jmax(data[(int)State::SUSTAIN].level.targetValue, newValue);
				}
				else if(S == State::SUSTAIN)
				{
					auto atk = jmax(originalAttackLevel, newValue);

					data[(int)State::ATTACK].level.set(atk);
					data[(int)State::HOLD].level.set(atk);
				}

				v.level.set(newValue);

				break;	
			}
			
			case ParameterType::Curve:
				v.curve.set(newValue);
				break;
			}
		}

		float getUIValue(State S, ParameterType T) const
		{
			const auto& v = data[(int)S];

			switch(T)
			{
			case ParameterType::Level:
				return v.level.targetValue;
			case ParameterType::Curve:
				return std::log2(v.curve.targetValue)/8.0 + 0.5;
			case ParameterType::Time:
				jassertfalse;
				return v.time;
			default:
				jassertfalse;
				return 0.0f;
			}
		}

		void gate(bool on)
		{
			gateActive = on;

			if(on)
			{
				bool unused = false;
				s = State::IDLE;
				//prevValue = 0.0f;
				//preAttack = true;
				bump(unused);
			}
			else if(s < State::RELEASE)
			{
				s = State::RELEASE;
				counter = 0.0f;
				thisTime = get<ParameterType::Time>();
				prevLevel = prevValue;
			}
		}

		void reset()
		{
			prevLevel = 0.0f;
			prevValue = 0.0f;
			counter = 0.0;

			for(auto& s: data)
			{
				s.level.reset();
				s.curve.reset();
			}

			s = State::IDLE;
		}

		template <ParameterType T> float get()
		{
			auto& v = data[(int)s];

			switch(T)
			{
			case ParameterType::Time:
				return v.time * v.timeModValue;
			case ParameterType::Level:
				return v.level.advance() * v.levelModValue;
			case ParameterType::Curve:
				return v.curve.advance();
			default:
				jassertfalse;
				return 0.0f;
			}
		}

		void prepare(double sampleRate)
		{
			for(int i = 0; i < data.size(); i++)
			{
				data[i].prepare(sampleRate, 20.0);
			}
		}

		template <State S, ParameterType T> void setModulationValue(float newValue)
		{
			jassert(newValue >= 0.0f && newValue <= 1.0f);
			auto& s = data[(int)S];

			if (T == ParameterType::Level)
				s.levelModValue = newValue;
			else
				s.timeModValue = newValue;
		}

		bool isStaticState()
		{
			return s == State::HOLD || s == State::SUSTAIN;
		}

		bool isActiveState()
		{
			return s != State::DONE && s != State::IDLE && !preAttack;
		}

		float calculateNewValue(bool& stopVoice)
		{
			if(s != State::IDLE && s != State::DONE && thisTime > 0.0f)
			{
				preAttack = false;

				auto value = jlimit(0.0f, 1.0f, counter / thisTime);

				auto thisLevel = get<ParameterType::Level>();

				if(isStaticState())
				{
					value = thisLevel;
				}
				else
				{
					auto c = get<ParameterType::Curve>();

					if(hmath::abs(c - 1.0) < 0.01)
					{
						value = Interpolator::interpolateLinear(prevLevel, thisLevel, value);
					}
					else if(c > 1.0)
					{
						auto expValue = std::pow(value, c);
						value = Interpolator::interpolateLinear(prevLevel, thisLevel, expValue);
					}
					else if (c < 1.0)
					{
						c = 1.0 / c;
						value = 1.0f - value;
						auto expValue = 1.0f - std::pow(value, c);
						value = Interpolator::interpolateLinear(prevLevel, thisLevel, expValue);
					}
				}

				prevValue = value;

				if(s == State::SUSTAIN)
				{
					if(m != Mode::Note)
						bump(stopVoice);

				}
				else if (++counter > thisTime)
					bump(stopVoice);

				return value;
			}

			return 0.0f;
		}

		void bump(bool& stopVoice)
		{
			prevLevel = prevValue;

			while(true)
			{
				s = (State)((int)s + 1);

				if(s == State::DONE)
				{
					if(m == Mode::Loop && gateActive)
					{
						s = State::IDLE;
						bump(stopVoice);
						return;
					}

					stopVoice = true;
					break;
				}

				if(auto tt = get<ParameterType::Time>())
				{
					thisTime = tt;
					break;
				}
				else
				{
					data[(int)s].curve.reset();
					data[(int)s].level.reset();
					prevLevel = get<ParameterType::Level>();
				}

				if(s == State::SUSTAIN && m == Mode::Note)
					break;
			}

			counter = 0.0f;

		}

		struct Values
		{
			void prepare(double sr, double time)
			{
				level.prepare(sr, time);
				curve.prepare(sr, time);
				level.reset();
				curve.reset();
			}

			sfloat curve;
			float time = 0.0f;
			sfloat level;
			float timeModValue = 0.0f;
			float levelModValue = 0.0f;
		};

		Mode m = Mode::Note;
		State s = State::IDLE;
		std::array<Values, (int)State::DONE> data;

		float counter = 0.0f;
		float thisTime = 0.0f;
		float prevValue = 0.0f;
		float prevLevel = 0.0f;

		float originalAttackLevel = 0.0f;

		bool gateActive = false;
		bool preAttack = true;
	};

	double sr = 44100.0;
	PolyData<PolyState, NV> state;

	bool sendBallUpdate = true;

	template<ParameterType T> double convert(double value)
	{
		switch(T)
		{
		case ParameterType::Level:
			return value;
		case ParameterType::Time:
			return value * 0.001 * sr;
		case ParameterType::Curve:
			return std::pow(2.0, (value -0.5) * 8.0);
		}

		return value;
	}

	template <State S, ParameterType T> void setState(double newValue)
	{
		if(T == ParameterType::Time)
			parameterTimeValues[(int)S] = newValue;

		float v = convert<T>((float)newValue);

		for(auto& s: state)
			s.template set<S, T>(v);
	}

	void setMode(double newValue)
	{
		for(auto& s: state)
			s.m = (Mode)(int)newValue;
	}

	template <int P> void setParameter(double v)
	{
		if (P == (int)SpecialParameters::Attack)
			setState<State::ATTACK, ParameterType::Time>(v);
		if(P == (int)SpecialParameters::Hold)
			setState<State::HOLD, ParameterType::Time>(v);
		if(P == (int)SpecialParameters::Decay)
			setState<State::DECAY, ParameterType::Time>(v);
		if(P == (int)SpecialParameters::Sustain)
		{
			setState<State::DECAY, ParameterType::Level>(v);
			setState<State::SUSTAIN, ParameterType::Level>(v);
		}
			
		if(P == (int)SpecialParameters::Release)
			setState<State::RELEASE, ParameterType::Time>(v);

		if(P == (int)SpecialParameters::Mode)
			setMode(v);

		if(P == (int)SpecialParameters::AttackLevel)
		{
			setState<State::ATTACK, ParameterType::Level>(v);
			setState<State::HOLD, ParameterType::Level>(v);
		}

		if(P == (int)SpecialParameters::AttackCurve)
			setState<State::ATTACK, ParameterType::Curve>(v);
		if(P == (int)SpecialParameters::DecayCurve)
			setState<State::DECAY, ParameterType::Curve>(v);
		if(P == (int)SpecialParameters::ReleaseCurve)
			setState<State::RELEASE, ParameterType::Curve>(v);

		if(rb != nullptr)
			rb->getUpdater().sendContentChangeMessage(sendNotificationAsync, P);
	}

	SN_FORWARD_PARAMETER_TO_MEMBER(flex_ahdsr);

	int lastStartedVoiceIndex = 0;
	bool changed = false;

	void handleUIDrag(int parameterIndex, double attributeValue) override
	{
		if(dragHandler.handleAdditionalDrag(parameterIndex, attributeValue))
			return;

		switch(parameterIndex)
		{
		case 0: setParameter<0>(attributeValue); break;
		case 1: setParameter<1>(attributeValue); break;
		case 2: setParameter<2>(attributeValue); break;
		case 3: setParameter<3>(attributeValue); break;
		case 4: setParameter<4>(attributeValue); break;
		case 5: setParameter<5>(attributeValue); break;
		case 6: setParameter<6>(attributeValue); break;
		case 7: setParameter<7>(attributeValue); break;
		case 8: setParameter<8>(attributeValue); break;
		case 9: setParameter<9>(attributeValue); break;
		}
	}

	void createParameters(ParameterDataList& data)
	{
		{
			parameter::data p("Attack", { 0.0, 30000.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::Time;
			p.setSkewForCentre(2000.0);
			registerCallback<0>(p);
			p.setDefaultValue(5.0);
			data.add(std::move(p));
		}
		{
			parameter::data p("Hold", { 0.0, 30000.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::Time;
			p.setSkewForCentre(2000.0);
			registerCallback<1>(p);
			p.setDefaultValue(0.0);
			data.add(std::move(p));
		}
		{
			parameter::data p("Decay", { 0.0, 30000.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::Time;
			p.setSkewForCentre(2000.0);
			registerCallback<2>(p);
			p.setDefaultValue(100.0);
			data.add(std::move(p));
		}
		{
			parameter::data p("Sustain", { 0.0, 1.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::NormalizedPercentage;
			registerCallback<3>(p);
			p.setDefaultValue(0.5);
			data.add(std::move(p));
		}
		{
			parameter::data p("Release", { 0.0, 30000.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::Time;
			p.setSkewForCentre(2000.0);
			registerCallback<4>(p);
			p.setDefaultValue(300.0);
			data.add(std::move(p));
		}
		{
			parameter::data p("Mode", { 0.0, 2.0 });
			p.setParameterValueNames({ "Trigger", "Note", "Loop"});
			registerCallback<5>(p);
			p.setDefaultValue(1.0);
			data.add(std::move(p));
		}
		{
			parameter::data p("AttackLevel", { 0.0, 1.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::NormalizedPercentage;
			registerCallback<6>(p);
			p.setDefaultValue(1.0);
			data.add(std::move(p));
		}
		{
			parameter::data p("AttackCurve", { 0.0, 1.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::NormalizedPercentage;
			registerCallback<7>(p);
			p.setDefaultValue(0.5);
			data.add(std::move(p));
		}
		{
			parameter::data p("DecayCurve", { 0.0, 1.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::NormalizedPercentage;
			registerCallback<8>(p);
			p.setDefaultValue(0.5);
			data.add(std::move(p));
		}
		{
			parameter::data p("ReleaseCurve", { 0.0, 1.0 });
			p.info.textConverter = parameter::pod::TextValueConverters::NormalizedPercentage;
			registerCallback<9>(p);
			p.setDefaultValue(0.5);
			data.add(std::move(p));
		}
	}

	std::array<double, (int)State::DONE> parameterTimeValues;

	DragHandler dragHandler;
};




struct voice_manager_base : public mothernode
{
	struct editor : public Component,
		public PooledUIUpdater::SimpleTimer,
		public hise::PathFactory
	{
		editor(PooledUIUpdater* updater, PolyHandler* ph_) :
			SimpleTimer(updater),
			ph(ph_),
			panicButton("panic", nullptr, *this)
		{
			addAndMakeVisible(panicButton);

			panicButton.setTooltip("Send a reset message for all active voices");
			panicButton.onClick = [this]()
			{
				if (auto vr = getVoiceResetter())
					vr->onVoiceReset(true, -1);
			};

			setSize(256, 32 + 10);
		};

		void timerCallback() override
		{
			auto isOk = getVoiceResetter() != nullptr;

			auto thisVoice = isOk ? getVoiceResetter()->getNumActiveVoices() : 0;

			if (lastVoiceAmount != thisVoice || isOk != ok)
			{
				ok = isOk;
				lastVoiceAmount = thisVoice;
				repaint();
			}
		}

		Path createPath(const String& id) const override;

		static Component* createExtraComponent(void* obj, PooledUIUpdater* updater)
		{
			auto t = static_cast<mothernode*>(obj);
			auto t2 = dynamic_cast<voice_manager_base*>(t);

			return new editor(updater, t2->p);
		}

		void paint(Graphics& g) override
		{
			auto b = getLocalBounds().toFloat();
			b.removeFromBottom(10);

			ScriptnodeComboBoxLookAndFeel::drawScriptnodeDarkBackground(g, b, true);

			auto alpha = 0.4f;

			if (isMouseOver())
				alpha += 0.1f;

			if (isMouseButtonDown())
				alpha += 0.1f;

			if (lastVoiceAmount != 0)
				alpha += 0.2f;

			g.setColour(Colours::white.withAlpha(alpha));
			g.setFont(GLOBAL_BOLD_FONT());


			String s;

			if(ok)
			{
				s << String(lastVoiceAmount) << " active voice";

				if (lastVoiceAmount != 1)
					s << "s";
			}
			else
			{
				s << "    Add a ScriptnodeVoiceKillerEnvelope.";
			}

			g.drawText(s, b, Justification::centred);
		}

		VoiceResetter* getVoiceResetter()
		{
			return ph != nullptr ? ph->getVoiceResetter() : nullptr;
		}

		void resized() override
		{
			auto b = getLocalBounds();
			b.removeFromBottom(10);
			panicButton.setBounds(b.removeFromLeft(32).reduced(4));
		}

		int lastVoiceAmount = 0;
		
		PolyHandler* ph;
		bool ok = false;

		HiseShapeButton panicButton;
	};

	virtual ~voice_manager_base() {};

	virtual void prepare(PrepareSpecs ps)
	{
		p = ps.voiceIndex;
	}

	PolyHandler* p = nullptr;
};

/** @node envelope.silent_killer
 *  Ends a released voice when its audio block is silent.
 *  @param Active: Enables automatic voice termination on silent blocks.
 *  @param Threshold: Stored in dB but currently unused by the block silence test.
 *  @callback handleHiseEvent: Protects held notes from termination until note-off.
 *  @callback process: Requests a voice reset if detection is active, the note is released and the block is silent.
 *  @tags envelope, polyphony, silence
 *  @see envelope.voice_manager
 *  @warning Place after the effect tails you want to preserve. Frame processing does not check for silence.
 */
template <int NV> struct silent_killer: public voice_manager_base,
                                        public polyphonic_base
{
	enum Parameters
	{
		Threshold,
		Active
	};

	static constexpr int NumVoices = NV;

	SN_POLY_NODE_ID("silent_killer");
	SN_GET_SELF_AS_OBJECT(silent_killer);

	SN_EMPTY_INITIALISE;
	SN_EMPTY_MOD;
	SN_EMPTY_RESET;
	
	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Threshold, silent_killer);
		DEF_PARAMETER(Active, silent_killer);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

    silent_killer():
      polyphonic_base(getStaticId(), false)
    {};
    
	void prepare(PrepareSpecs ps) override
	{
		p = ps.voiceIndex;
		state.prepare(ps);
	}

	template <typename FrameDataType> void processFrame(FrameDataType& d)
	{
		
	}

	

	template <typename ProcessDataType> void process(ProcessDataType& d)
	{
		auto& s = state.get();

		if (active && !s && d.isSilent())
		{
			p->sendVoiceResetMessage(false);
		}
	}

	void handleHiseEvent(HiseEvent& e)
	{
		if (e.isNoteOn())
			state.get() = true;
		if (e.isNoteOff())
			state.get() = false;
	}
	
	void setThreshold(double gainDb)
	{
		threshold = Decibels::decibelsToGain(gainDb);
	}

	void setActive(double a)
	{
		active = a > 0.5;
	}

	void createParameters(ParameterDataList& data)
	{
		{
			DEFINE_PARAMETERDATA(silent_killer, Active);
			p.setRange({ 0.0, 1.0, 1.0 });
			p.setParameterValueNames({ "Off", "On" });
			p.setDefaultValue(1.0);
			data.add(std::move(p));
		}

		{
			DEFINE_PARAMETERDATA(silent_killer, Threshold);
			p.setRange({ -120.0, -60, 1.0 });
			p.info.textConverter = parameter::pod::Decibel;
			p.setDefaultValue(-100.0);
			data.add(std::move(p));
		}
	}

	PolyData<bool, NumVoices> state;
	bool isEmpty = false;
	bool active = false;
	double threshold;
};

template <int NV, typename IndexClass, runtime_target::RuntimeTarget TargetType> struct mod_voice_checker_base:
	public polyphonic_base,
	public runtime_target::indexable_target<IndexClass, TargetType, modulation::SignalSource>
{
	static constexpr int NumVoices = NV;

	mod_voice_checker_base(const Identifier& id) :
		polyphonic_base(id, false)
	{
		cppgen::CustomNodeProperties::addNodeIdManually(id, PropertyIds::IsFixRuntimeTarget);
	};

	~mod_voice_checker_base()
	{
		this->disconnect();
	}

	SN_EMPTY_RESET;
	SN_EMPTY_INITIALISE;

	void onConnectionChange() override {}

	void onValue(modulation::SignalSource currentModSignals) override
	{
		signal = currentModSignals;
	}

	void handleHiseEvent(const HiseEvent& e)
	{
		if(e.isNoteOn())
		{
			auto& s = state.get();
			s.eventData = signal.getEventData(index, e, NumVoices > 1);
			s.voiceIndex = e.getEventId() % NumVoices;
			mv.setModValue(1.0);
		}
	}

	template <typename PD> void process(PD&)
	{
		check();
	}

	// note: never use this directly outside of the usual HISE callback system
	// use the isPlaying() function instead, this gets you the state for the currently
	// rendered voice
	bool handleModulation(double& v)
	{
		return mv.getChangedValue(v);
	}

	template <typename FD> void processFrame(FD& )
	{
		check();
	}

	bool check()
	{
		auto isPlaying = state.get().isPlaying();

		if(!isPlaying)
			mv.setModValue(0.0);

		return isPlaying;
	}

	virtual void prepare(PrepareSpecs ps)
	{
		state.prepare(ps);
	}

	void setIndex(double newValue)
	{
		this->index = jlimit(-1, modulation::NumMaxModulationSources, roundToInt(newValue));
	}

	template <int P> void setParameter(double v)
	{
		if (P == 0)
			setIndex(v);
	}

	SN_FORWARD_PARAMETER_TO_MEMBER(mod_voice_checker_base);

	void createParameters(ParameterDataList& data)
	{
		{
			parameter::data d("Index", { 0.0, 16.0, 1.0 });
			d.callback = parameter::inner<mod_voice_checker_base, 0>(*this);
			d.setDefaultValue(1.0f);
			data.add(d);
		}
	}

	struct Data
	{
		bool isPlaying() const
		{
			if(eventData.resetFlag != nullptr)
			{
				return eventData.resetFlag[voiceIndex] != modulation::ClearState::Reset;
			}

			return true;
		}

		modulation::EventData eventData;
		int voiceIndex;
	};

	ModValue mv;

	PolyData<Data, NumVoices> state;

	modulation::SignalSource signal;
	int index;

public:

};

/** @node envelope.global_mod_gate
 *  Tracks whether a global modulator is still playing for the current voice.
 *  @param Index: Selects the global modulation source to monitor.
 *  @callback handleHiseEvent: Associates the voice with the modulation event and raises the gate on note-on.
 *  @callback handleModulation: Reports a falling gate when the source finishes playing.
 *  @tags envelope, global modulation, gate
 *  @see core.global_mod
 *  @see envelope.voice_manager
 */
template <int NV, typename IndexClass=runtime_target::indexers::fix_hash<1>> struct global_mod_gate :
	public mod_voice_checker_base<NV, IndexClass, runtime_target::RuntimeTarget::GlobalModulator>
{
    using Base = mod_voice_checker_base<NV, IndexClass, runtime_target::RuntimeTarget::GlobalModulator>;
    
    static constexpr int NumVoices = NV;
    
	SN_POLY_NODE_ID("global_mod_gate");
	SN_GET_SELF_AS_OBJECT(global_mod_gate);

	global_mod_gate() :
		Base(getStaticId())
	{}

	void prepare(PrepareSpecs ps) override
	{
		Base::prepare(ps);
	}
};

/** @node envelope.extra_mod_gate
 *  Tracks whether an extra modulation chain on the parent module is still playing for this voice.
 *  @param Index: Selects the extra modulation chain to monitor.
 *  @callback handleHiseEvent: Opens the gate on note-on and tracks the matching modulation event.
 *  @callback handleModulation: Reports a falling gate when the chain finishes playing.
 *  @tags envelope, modulation, gate
 *  @see core.extra_mod
 *  @see envelope.voice_manager
 */
template <int NV, typename IndexClass=modulation::config::ExtraIndexer> struct extra_mod_gate :
	public mod_voice_checker_base<NV, IndexClass, runtime_target::RuntimeTarget::ExternalModulatorChain>
{
    static constexpr int NumVoices = NV;
    
	SN_POLY_NODE_ID("extra_mod_gate");
	SN_GET_SELF_AS_OBJECT(extra_mod_gate);

    using Base = mod_voice_checker_base<NV, IndexClass, runtime_target::RuntimeTarget::ExternalModulatorChain>;
    
	extra_mod_gate() :
      Base(getStaticId())
	{}

	void prepare(PrepareSpecs ps) override
	{
		Base::prepare(ps);
	}
};

/** @node envelope.voice_manager
 *  Ends a voice when its connected activity signal drops below 0.5.
 *  @param Kill Voice: Values below 0.5 request a voice reset. Higher values keep the voice alive.
 *  @tags envelope, gate, polyphony
 *  @see envelope.silent_killer
 *  @see envelope.ahdsr
 *  @hint Connect an envelope's Gate output, not its level. The level can be low while the note is still active.
 */
struct voice_manager: public voice_manager_base
{
	SN_NODE_ID("voice_manager");
	SN_GET_SELF_AS_OBJECT(voice_manager);

	voice_manager()
	{
		cppgen::CustomNodeProperties::addNodeIdManually(getStaticId(), PropertyIds::OutsideSignalPath);
	}

	static constexpr bool isPolyphonic() { return false; }

	SN_EMPTY_HANDLE_EVENT;
	SN_EMPTY_MOD;
	SN_EMPTY_RESET;
	SN_EMPTY_PROCESS;
	SN_EMPTY_PROCESS_FRAME;
	SN_EMPTY_INITIALISE;

	template <int P> void setParameter(double v)
	{
		auto voiceIndex = p != nullptr ? p->getVoiceIndex() : -1;

		if (P == 0 && v < 0.5 && voiceIndex != -1)
			p->sendVoiceResetMessage(false);

		if (P == 1 && v < 0.5)
			p->sendVoiceResetMessage(true);
	}

	SN_FORWARD_PARAMETER_TO_MEMBER(voice_manager);

	void createParameters(ParameterDataList& data)
	{
		{
			parameter::data d("Kill Voice", { 0.0, 1.0, 1.0 });
			d.callback = parameter::inner<voice_manager, 0>(*this);
			d.setDefaultValue(1.0f);
			data.add(d);
		}
	}
};

};

}
