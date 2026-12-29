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
*   which must be separately licensed for closed source applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace scriptnode {
using namespace juce;
using namespace hise;

namespace dynamics
{
    
struct DynamicHelpers
{
    static Identifier getId(chunkware_simple::SimpleGate*)
    {
        RETURN_STATIC_IDENTIFIER("gate");
    }
    
    static Identifier getId(chunkware_simple::SimpleComp*)
    {
        RETURN_STATIC_IDENTIFIER("comp");
    }
    
    static Identifier getId(chunkware_simple::SimpleCompRms*)
    {
        RETURN_STATIC_IDENTIFIER("comp_rms");
    }
    
    static Identifier getId(chunkware_simple::SimpleLimit*)
    {
        RETURN_STATIC_IDENTIFIER("limiter");
    }
    
};
    
template <class DynamicProcessorType> class dynamics_wrapper : public HiseDspBase,
															   public data::display_buffer_base<true>
{
public:

	enum class Parameters
	{
		Threshhold,
		Attack,
		Release,
		Ratio,
        Sidechain
	};
    
    enum class SidechainMode
    {
        Disabled = 0,
        Original,
        Sidechain,
        numSideChainModes
    };

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Threshhold, dynamics_wrapper);
		DEF_PARAMETER(Attack, dynamics_wrapper);
		DEF_PARAMETER(Release, dynamics_wrapper);
		DEF_PARAMETER(Ratio, dynamics_wrapper);
        DEF_PARAMETER(Sidechain, dynamics_wrapper);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	static Identifier getStaticId()
    {
        DynamicProcessorType* t = nullptr;
        return DynamicHelpers::getId(t);
    }

	static constexpr bool isNormalisedModulation() { return true; };

	SN_GET_SELF_AS_OBJECT(dynamics_wrapper);

	dynamics_wrapper()
    {
        
    };

	SN_EMPTY_HANDLE_EVENT;

	void createParameters(ParameterDataList& data)
    {
        {
            DEFINE_PARAMETERDATA(dynamics_wrapper, Threshhold);
            p.setRange({ -100.0, 0.0, 0.1 });
            p.setSkewForCentre(-12.0);
			p.info.textConverter = parameter::pod::Decibel;
            p.setDefaultValue(0.0);
            data.add(std::move(p));
        }
        
        {
            DEFINE_PARAMETERDATA(dynamics_wrapper, Attack);
            p.setRange({ 0.0, 250.0, 0.1 });
            p.setSkewForCentre(50.0);
			p.info.textConverter = parameter::pod::Time;
            p.setDefaultValue(50.0);
            data.add(std::move(p));
        }
        
        {
            DEFINE_PARAMETERDATA(dynamics_wrapper, Release);
            p.setRange({ 0.0, 250.0, 0.1 });
            p.setSkewForCentre(50.0);
			p.info.textConverter = parameter::pod::Time;
            p.setDefaultValue(50.0);
            data.add(std::move(p));
        }
        
        {
            DEFINE_PARAMETERDATA(dynamics_wrapper, Ratio);
            p.setRange({ 1.0, 32.0, 0.1 });
            p.setSkewForCentre(4.0);
            p.setDefaultValue(1.0);
            data.add(std::move(p));
        }
        
        {
            DEFINE_PARAMETERDATA(dynamics_wrapper, Sidechain);
            p.setParameterValueNames({"Disabled", "Original", "Sidechain"});
            p.setDefaultValue(0.0);
            data.add(std::move(p));
        }
    }
    
	bool handleModulation(double& max) noexcept
    {
		return modValue.getChangedValue(max);
    }
    
	void prepare(PrepareSpecs ps)
    {
		display_buffer_base<true>::prepare(ps);
        obj.setSampleRate(ps.sampleRate);
    }
    
	void reset() noexcept
    {
        obj.initRuntime();
    }

	void updateModValue(int numSamples)
	{
		if (updateOnFrame)
		{
			auto mv = jlimit(0.0, 1.0, 1.0 - obj.getGainReduction());
			modValue.setModValueIfChanged(mv);
			updateBuffer(mv, numSamples);
		}
	}

	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		{
			ScopedValueSetter<bool> svs(updateOnFrame, false);
			snex::Types::FrameConverters::forwardToFrameStereo(this, data);
		}
		
		updateModValue(data.getNumSamples());
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data) noexcept
	{
        int numSignalChannels = data.size();
        
        if(sidechainMode != SidechainMode::Disabled)
            numSignalChannels /= 2;
        
        
		if (numSignalChannels == 2)
		{
			double values[2] = { data[0], data[1] };
            
            if(sidechainMode == SidechainMode::Sidechain)
            {
                float sideChainValue = hmath::max(hmath::abs(data[2]), hmath::abs(data[3]));
                obj.process(values[0], values[1], sideChainValue);
            }
            else
            {
                obj.process(values[0], values[1]);
            }
            
			
			data[0] = (float)values[0];
			data[1] = (float)values[1];
		}
		else
		{
			double values[2] = { data[0], data[0] };
            
            if(sidechainMode == SidechainMode::Sidechain)
                obj.process(values[0], values[1], data[1]);
            else
                obj.process(values[0], values[1]);
            
			data[0] = (float)values[0];
		}

		updateModValue(1);
	}

	void setThreshhold(double v)
    {
        obj.setThresh(v);
    }
    
	void setAttack(double v)
    {
        obj.setAttack(v);
    }
    
	void setRelease(double v)
    {
        obj.setRelease(v);
    }
    
	void setRatio(double v)
    {
        auto ratio = (v != 0.0) ? 1.0 / v : 1.0;
        obj.setRatio(ratio);
    }
    
    void setSidechain(double newMode)
    {
        sidechainMode = (SidechainMode)(int)newMode;
    }

	DynamicProcessorType obj;
	ModValue modValue;
	bool updateOnFrame = true;
	
    
    SidechainMode sidechainMode = SidechainMode::Disabled;
};

template class dynamics_wrapper<chunkware_simple::SimpleGate>;
template class dynamics_wrapper<chunkware_simple::SimpleComp>;
template class dynamics_wrapper<chunkware_simple::SimpleLimit>;

/** @node dynamics.gate
 *  Attenuates audio when the detector level falls below the threshold.
 *  @param Threshhold: Level in dB at which the gate opens.
 *  @param Attack: Opening time in milliseconds.
 *  @param Release: Closing time in milliseconds.
 *  @param Ratio: Unused by the gate. Changing this value does not adjust attenuation.
 *  @param Sidechain: Selects normal input or a split layout with internal or external detection.
 *
 *  In a split layout, Original detects the main signal and Sidechain detects the second half of the channels.
 *  @callback reset: Clears the detector envelope so the gate starts closed.
 *  @tags dynamics, gate, noise
 *  @see dynamics.comp
 */
using gate = dynamics_wrapper<chunkware_simple::SimpleGate>;

/** @node dynamics.comp
 *  Reduces peaks above the threshold and provides gain reduction as modulation.
 *  @param Threshhold: Level in dB above which compression begins.
 *  @param Attack: Time in milliseconds for gain reduction to increase.
 *  @param Release: Time in milliseconds for gain to recover.
 *  @param Ratio: Compression ratio above threshold. One leaves the level unchanged.
 *  @param Sidechain: Selects normal input or a split layout with internal or external detection.
 *
 *  In a split layout, Original detects the main signal and Sidechain detects the second half of the channels.
 *  @callback reset: Clears the envelope so compression from a previous peak does not carry over.
 *  @tags dynamics, compressor, sidechain
 *  @see jdsp.jcompressor
 *  @see dynamics.limiter
 */
using comp = dynamics_wrapper<chunkware_simple::SimpleComp>;

/** @node dynamics.limiter
 *  Limits peaks using a delayed audio path to anticipate transients.
 *  @param Threshhold: Peak threshold in dB.
 *  @param Attack: Attack time in milliseconds. This also sets the lookahead length.
 *  @param Release: Time in milliseconds for gain to recover after a peak.
 *  @param Ratio: Unused by the limiter. Use a compressor for an adjustable ratio.
 *  @param Sidechain: Selects normal input or a split layout with internal or external detection.
 *
 *  In a split layout, Original detects the main signal and Sidechain detects the second half of the channels.
 *  @callback reset: Clears the lookahead buffers and restarts peak tracking at the threshold.
 *  @tags dynamics, limiter, peak
 *  @see dynamics.comp
 */
using limiter = dynamics_wrapper<chunkware_simple::SimpleLimit>;

    
/** @node dynamics.envelope_follower
 *  Tracks the highest absolute sample across channels and sends the smoothed level as modulation.
 *  @param Attack: Response time in milliseconds for rising levels.
 *  @param Release: Response time in milliseconds for falling levels.
 *  @param ProcessSignal: Replace the audio on every channel with the envelope when enabled.
 *  @callback reset: Clears the stored envelope level for each voice.
 *  @callback handleModulation: Reports the last calculated envelope level when it changes.
 *  @tags dynamics, envelope, modulation
 *  @see envelope.ahdsr
 *  @hint Leave ProcessSignal off to measure the level without replacing the audio.
 */
template <int NV> class envelope_follower: public data::display_buffer_base<true>,
                         public polyphonic_base
{
public:

	enum class Parameters
	{
		Attack,
		Release,
		ProcessSignal
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Attack, envelope_follower);
		DEF_PARAMETER(Release, envelope_follower);
		DEF_PARAMETER(ProcessSignal, envelope_follower)
	}
    SN_PARAMETER_MEMBER_FUNCTION;

	SN_NODE_ID("envelope_follower");
	SN_GET_SELF_AS_OBJECT(envelope_follower);

    envelope_follower():
      polyphonic_base(getStaticId(), false)
    {
        
    }

	static constexpr bool isNormalisedModulation() { return true; }

	SN_EMPTY_HANDLE_EVENT;
    SN_EMPTY_INITIALISE;

	bool handleModulation(double& v) noexcept 
	{ 
		updateBuffer(modValue.getModValue(), lastNumSamples);
		return modValue.getChangedValue(v); 
	};

	void prepare(PrepareSpecs ps) override
    {
		display_buffer_base<true>::prepare(ps);

        for(auto& envelope: envelopes)
            envelope.setSampleRate(ps.sampleRate);
    }
    
	void reset() noexcept
    {
        for(auto& envelope: envelopes)
            envelope.reset();
    }

	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		if (data.getNumChannels() == 1)
			snex::Types::FrameConverters::forwardToFrameMono(this, data);
		if(data.getNumChannels() == 2)
			snex::Types::FrameConverters::forwardToFrameStereo(this, data);

		lastNumSamples = data.getNumSamples();
	}

	template <typename FrameType> void processFrame(FrameType& data)
	{
		float input = 0.0;

		for (auto& s: data)
			input = Math.max(Math.abs(s), input);

		auto output = envelopes.get().calculateValue(input);
		
		if (processSignal)
		{
			for (auto& s : data)
				s = output;
		}

		modValue.setModValue(output);
		lastNumSamples = 1;
	}

	void setAttack(double v)
    {
        for(auto& envelope: envelopes)
            envelope.setAttackDouble(v);
    }
    
	void setRelease(double v)
    {
        for(auto& envelope: envelopes)
            envelope.setReleaseDouble(v);
    }

	void setProcessSignal(double v)
	{
		processSignal = v > 0.5;
	}

	void createParameters(ParameterDataList& data)
    {
        {
            DEFINE_PARAMETERDATA(envelope_follower, Attack);
            p.setRange({ 0.0, 1000.0, 0.1 });
            p.setSkewForCentre(50.0);
            p.setDefaultValue(20.0);
			p.info.textConverter = parameter::pod::Time;
                
            data.add(std::move(p));
        }
            
        {
            DEFINE_PARAMETERDATA(envelope_follower, Release);
            p.setRange({ 0.0, 1000.0, 0.1 });
            p.setSkewForCentre(50.0);
            p.setDefaultValue(20.0);
			p.info.textConverter = parameter::pod::Time;
                
            data.add(std::move(p));
        }
            
        {
            DEFINE_PARAMETERDATA(envelope_follower, ProcessSignal);
			p.setParameterValueNames({"Off", "On"});
            data.add(std::move(p));
        }
    }

	PolyData<EnvelopeFollower::AttackRelease, NV> envelopes;

	ModValue modValue;
	int lastNumSamples = 0;

	hmath Math;
	
	bool processSignal = false;
};

/** @node dynamics.updown_comp
 *  Adjusts quiet and loud signals independently while leaving the middle range unchanged.
 *  @param LowThreshold: Level in dB below which the lower ratio applies.
 *  @param LowRatio: Values above one lift quiet signals. Values below one attenuate them.
 *  @param HighThreshold: Level in dB above which the upper ratio applies.
 *  @param HighRatio: Values above one compress peaks. Values below one expand them.
 *  @param Knee: Width of the transition into compression around each threshold.
 *  @param Attack: Response time in milliseconds for rising levels.
 *  @param Release: Response time in milliseconds for falling levels.
 *  @param RMS: Average squared peaks over a 30 ms window before envelope detection.
 *
 *  Switch off to feed instantaneous peaks into the envelope follower instead.
 *  @callback reset: Clears the RMS history and envelope and resets parameter smoothing.
 *  @tags dynamics, compressor, upwards, rms
 *  @see dynamics.comp
 *  @warning Keep LowThreshold below HighThreshold to leave room for both knees.
 */
class updown_comp: public data::display_buffer_base<true>
{
public:

	struct RMSDetector
	{
		void prepare(PrepareSpecs ps);
		void processFrame(span<float, 1>& peak);
		void setEnabled(double v);
		void reset();

	private:

		bool enabled = false;
		dyn<double> data;
		heap<double> memory;
		int arrayIndex = 0;
		double sum = 0.0f;
		double coeff = 0.0f;
	};

	struct updown_envelope_follower
	{
		void prepare(PrepareSpecs ps);;
		void reset();
		void processFrame(span<float, 1>& input);
		void setLowThreshold(double v);
		void setAttack(double attack_);
		void setRelease(double release_);

		double attack;
		double release;

		double sampleRate;
		double atk, rel;
		double lo_t;

		double lastValue;

		void updateCoefficients();
	};

public:

	enum class Parameters
	{
		LowThreshold,
		LowRatio,
		HighThreshold,
		HighRatio,
		Knee,
		Attack,
		Release,
		RMS
	};

	// Metadata Definitions ------------------------------------------------------

	SN_NODE_ID("updown_comp");

	SN_GET_SELF_AS_OBJECT(updown_comp);
	SN_FORWARD_PARAMETER_TO_MEMBER(updown_comp);
	SN_EMPTY_INITIALISE;;
	SN_EMPTY_HANDLE_EVENT;

	static constexpr bool isModNode() { return true; };
	static constexpr bool isPolyphonic() { return false; };
	static constexpr bool hasTail() { return false; };
	static constexpr int getFixChannelAmount() { return 2; };
	
	void prepare(PrepareSpecs specs) override;

	void reset();
	
	template <typename T> void process(T& data)
	{
		static constexpr int NumChannels = getFixChannelAmount();
		auto& fixData = data.template as<ProcessData<NumChannels>>();
		auto fd = fixData.toFrameData();
		
		while(fd.next())
			processFrame(fd.toSpan());
	
		this->updateBuffer(gainRed.getModValue(), data.getNumSamples());
	}

	float getGainReduction(float input);

	template <typename T> void processFrame(T& data)
	{
		span<float, 1> peak;

		for (auto& s : data)
			peak[0] = Math.max(peak[0], Math.abs(s));

		rmsDetector.processFrame(peak);
		envelopeFollower.processFrame(peak);

		auto before = peak[0];

		auto g = getGainReduction(peak[0]);

		if (before > 0.0f)
		{
			g = jlimit(-24.0f, 24.0f, g / before);
		}
		else
		{
			g = 0.0f;
		}

		gainRed.setModValue(jlimit(0.0, 1.0, (double)g));

		data *= g;
	}
	
	int handleModulation(double& value)
	{
		return gainRed.getChangedValue(value);
	}
	
	// Parameter Functions -------------------------------------------------------
	
	template <int P> void setParameter(double v)
	{
		switch ((Parameters)P)
		{
		case Parameters::LowThreshold:
			state[P].set(hmath::db2gain((float)v));
			envelopeFollower.setLowThreshold(hmath::db2gain((float)v));
			break;
		case Parameters::HighThreshold:
			state[P].set(hmath::db2gain((float)v));
			break;
		case Parameters::LowRatio:
		case Parameters::HighRatio:
			state[P].set(hmath::range((float)v, 0.2f, 100.0f));
			break;
		case Parameters::Knee:
			state[P].set(hmath::range((float)v, 0.0f, 0.5f));
			break;
		case Parameters::Attack:
			envelopeFollower.setAttack(v);
			break;
		case Parameters::Release:
			envelopeFollower.setRelease(v);
			break;
		case Parameters::RMS:
			rmsDetector.setEnabled(v);
			break;
		default:
			jassertfalse;
			break;
		}
	}

	void createParameters(ParameterDataList& data);

	void calculateGraph(block values);

private:

	updown_envelope_follower envelopeFollower;
	ModValue gainRed;
	span<sfloat, (int)Parameters::Knee + 1> state;
	RMSDetector rmsDetector;
};


}


}
