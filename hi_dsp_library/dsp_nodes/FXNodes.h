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
using namespace snex;
using namespace snex::Types;

namespace fx
{

/** @node fx.sampleandhold
 *  Reduces the effective sample rate by repeating captured samples on each channel.
 *  @param Counter: Number of samples to hold after each capture.
 *
 *  The counter is rounded to a whole number. A setting of one repeats each sample once.
 *  @callback reset: Clears the held values and captures a fresh sample on the next frame.
 *  @tags fx, sample rate, lo-fi
 *  @see fx.bitcrush
 */
template <int V> class sampleandhold : public polyphonic_base
{
public:


	enum class Parameters
	{
		Counter
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Counter, sampleandhold);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	static constexpr int NumVoices = V;

	SN_POLY_NODE_ID("sampleandhold");
	SN_GET_SELF_AS_OBJECT(sampleandhold);

	SN_EMPTY_HANDLE_EVENT;

	sampleandhold();

	void initialise(ObjectWithValueTree* n);
	void prepare(PrepareSpecs ps);

	template <typename ProcessDataType> void process(ProcessDataType& d)
	{
		Data& v = data.get();

		if (v.counter > d.getNumSamples())
		{
			int i = 0;

			for (auto c : d)
            {
                auto b = d.toChannelData(c);
				hmath::vmovs(b, v.currentValues[i++]);
            }

			v.counter -= d.getNumSamples();
		}
		else
			snex::Types::FrameConverters::forwardToFrame16(this, d);
	}

	template <typename FrameDataType> void processFrame(FrameDataType& d)
	{
		auto& v = data.get();
		int i = 0;

		if (v.counter == 0)
		{
			for (auto& s : d)
				v.currentValues[i++] = s;
				
			v.counter = v.factor;
		}
		else
		{
			for (auto& s : d)
				s = v.currentValues[i++];

			v.counter--;
		}
	}


	void reset() noexcept;;

	
	bool handleModulation(double&) noexcept { return false; };
	void createParameters(ParameterDataList& data);

	void setCounter(double value);

private:

	struct Data
	{
		Data()
		{
			clear();
		}

		void clear(int numChannelsToClear = NUM_MAX_CHANNELS)
		{
			currentValues = 0.0f;
			
			for (auto& s : currentValues)
				s = 0.0f;

			counter = 0;
		}

		int factor = 1;
		int counter = 0;
		span<float, NUM_MAX_CHANNELS> currentValues;
	};

	PolyData<Data, NumVoices> data;
	int lastChannelAmount = NUM_MAX_CHANNELS;
};

template <typename T> static void getBitcrushedValue(T& data, float bitDepth, bool bipolar)
{
	const float invStepSize = hmath::pow(2.0f, bitDepth);
	const float stepSize = 1.0f / invStepSize;

    if(bipolar)
    {
        for(auto& s: data)
        {
            if(s > 0.0f)
                s = stepSize * floor(s * invStepSize);
            else
                s = stepSize * ceil(s * invStepSize);
        }
    }
    else
    {
        for(auto& s: data)
        {
            s = (stepSize * ceil(s * invStepSize)) - 0.5 * stepSize;
        }
    }
    
	
}

/** @node fx.bitcrush
 *  Quantizes sample amplitudes to simulate a lower bit depth.
 *  @param BitDepth: Resolution in bits. Lower values produce coarser steps.
 *  @param Mode: Selects the rounding rule for all voices.
 *
 *  Bipolar rounds both polarities toward zero. DC can introduce a small offset.
 *  @tags fx, distortion, quantization, lo-fi
 *  @see fx.sampleandhold
 */
template <int V> class bitcrush : public polyphonic_base
{
public:

	enum class Parameters
	{
		BitDepth,
        Mode
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(BitDepth, bitcrush);
        DEF_PARAMETER(Mode, bitcrush);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	static constexpr int NumVoices = V;

	SN_POLY_NODE_ID("bitcrush");
	SN_GET_SELF_AS_OBJECT(bitcrush);

	SN_EMPTY_HANDLE_EVENT;

	bitcrush();

	void initialise(ObjectWithValueTree* n);
	void prepare(PrepareSpecs ps);

	// ======================================================================================================
	template <typename ProcessDataType> void process(ProcessDataType& d)
	{
		for (auto ch : d)
		{
			auto b = d.toChannelData(ch);
			getBitcrushedValue(b, bitDepth.get(), bipolar);
		}
			
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data)
	{
		getBitcrushedValue(data, bitDepth.get(), bipolar);
	}


	void reset() noexcept;;
	bool handleModulation(double&) noexcept;;
	void createParameters(ParameterDataList& data);

	void setBitDepth(double newBitDepth);
    
    void setMode(double newMode);

private:

	PolyData<float, NumVoices> bitDepth;
    bool bipolar = false;
};

/** @node fx.phase_delay
 *  Shifts the phase of the signal with a first-order allpass filter.
 *  @param Frequency: Frequency in Hz used to calculate the allpass coefficient.
 *  @callback reset: Clears the previous allpass sample on each channel.
 *  @tags fx, phase, allpass
 *  @see filters.allpass
 *  @hint Mix with the original signal to hear cancellation from the phase shift.
 */
template <int NV> class phase_delay : public polyphonic_base
{
public:


	static constexpr int NumVoices = NV;
	using Delays = span<PolyData<AllpassDelay, NumVoices>, 2>;

	enum class Parameters
	{
		Frequency
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Frequency, phase_delay);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	SN_POLY_NODE_ID("phase_delay");
	SN_GET_SELF_AS_OBJECT(phase_delay);
	SN_EMPTY_HANDLE_EVENT;

	phase_delay();

	void initialise(ObjectWithValueTree* n);
	void prepare(PrepareSpecs ps);

	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		index::clamped<2> i;

		for (auto ch : data)
		{
			auto& dl = delays[i++].get();

			for (auto& s : data.toChannelData(ch))
				s = dl.getNextSample(s);
		}
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data)
	{
		index::clamped<2> i;

		for (auto& s : data)
			s = delays[i++].get().getNextSample(s);
	}

	void reset() noexcept;;
	
	bool handleModulation(double&) noexcept;;
	void createParameters(ParameterDataList& data);

	void setFrequency(double frequency);

	Delays delays;
	double sr = 44100.0;
};

// Width stays undocumented: setWidth currently writes damping.
/** @node fx.reverb
 *  Applies the JUCE reverb without mixing in the dry signal.
 *
 *  Parallel comb filters and series allpass filters produce a diffuse reverb tail.
 *  @param Damping: High-frequency absorption in the reverb tail.
 *
 *  Higher values make high frequencies decay faster than low frequencies.
 *  @param Size: Room size controlling the length of the reverb tail.
 *
 *  Larger values increase feedback in the comb filters. Size is not a decay time in seconds.
 *  @callback reset: Clears the comb and allpass delay buffers, cutting off the reverb tail immediately.
 *  @callback process: Applies reverb in place without mixing in the dry signal.
 *  @callback processFrame: Applies reverb to one frame without mixing in the dry signal.
 *  @tags fx, reverb, spatial
 *  @see filters.convolution
 *  @hint Use a parallel dry path to blend the original signal with the reverb.
 */
class reverb : public HiseDspBase
{
public:

	enum class Parameters
	{
		Damping,
		Width,
		Size,
		numParameters
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Damping, reverb);
		DEF_PARAMETER(Width, reverb);
		DEF_PARAMETER(Size, reverb);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	SN_NODE_ID("reverb");
	SN_GET_SELF_AS_OBJECT(reverb);

	bool isPolyphonic() const { return false; }

	SN_EMPTY_HANDLE_EVENT;

	reverb();

	void initialise(ObjectWithValueTree* n);
	void prepare(PrepareSpecs ps);

	template <typename ProcessDataType> void process(ProcessDataType& d)
	{
		if (d.getNumChannels() == 1)
			r.processMono(d[0].data, d.getNumSamples());
		else
			r.processStereo(d[0].data, d[1].data, d.getNumSamples());
	}

	template <typename FrameDataType> void processFrame(FrameDataType& d)
	{
		if (d.size() == 1)
			r.processMono(d.begin(), 1);
		else
			r.processStereo(d.begin(), d.begin() + 1, 1);
	}

	void reset() noexcept;;
	void createParameters(ParameterDataList& data) override;

	void setDamping(double newDamping);
	void setWidth(double width);
	void setSize(double size);

private:

	juce::Reverb r;

};

struct VoiceData
{
	void reset()
	{
		stretcher.reset();
		uptime = 0.0;
		lastValues.clear();
	}

	void process(ProcessDataDyn& data, float* scratchBuffer)
	{
		auto numInput = (int)std::ceil(data.getNumSamples() / uptimeDelta - uptime);

		float* ptrs[2] = { scratchBuffer, scratchBuffer + numInput };

		auto src = data.getRawDataPointers();

		auto thisUptime = uptime;

		for(int i = 0; i < numInput; i++)
		{
			auto loIndex = (int)thisUptime;
			auto hiIndex = loIndex + 1;
			auto alpha = (float)thisUptime - (float)loIndex;

			auto ls1 = loIndex == 0 ? lastValues[0] : src[0][loIndex-1];
			auto ls2 = loIndex == 0 ? lastValues[1] : src[1][loIndex-1];
			auto us1 = src[0][hiIndex-1];
			auto us2 = src[1][hiIndex-1];

			ptrs[0][i] = Interpolator::interpolateLinear(ls1, us1, alpha);
			ptrs[1][i] = Interpolator::interpolateLinear(ls2, us2, alpha);

			thisUptime += uptimeDelta;
				
		}

		lastValues[0] = src[0][data.getNumSamples()-1];
		lastValues[1] = src[1][data.getNumSamples()-1];

		stretcher.process(ptrs, numInput, src, data.getNumSamples());

		uptime = std::fmod(thisUptime, 1.0);
	}

	void prepare(PrepareSpecs ps)
	{
		stretcher.configure(ps.numChannels, ps.sampleRate);
		stretcher.setResampleBuffer(1.0, nullptr, 0);
	}

	double uptimeDelta = 1.0;
	double uptime = 0.0;
	span<float, NUM_MAX_CHANNELS> lastValues;
	time_stretcher stretcher;
};

/** @node fx.pitch_shift
 *  Shifts pitch by resampling and stretching the result to the original block length.
 *  @param FreqRatio: Pitch multiplier. One preserves pitch, two raises it by an octave.
 *  @callback reset: Restarts the stretcher and clears the resampling position and sample history.
 *  @tags fx, pitch, resampling
 *  @warning Use block processing. Single-frame processing is not supported.
 */
template <int NV> class pitch_shift: public HiseDspBase,
									 public polyphonic_base
{
public:

	static constexpr int NumVoices = NV;

	enum class Parameters
	{
		FreqRatio
	};

	pitch_shift():
	  polyphonic_base(getStaticId(), false)
	{}

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(FreqRatio, pitch_shift);
	}
    SN_PARAMETER_MEMBER_FUNCTION;

	SN_POLY_NODE_ID("pitch_shift");
	SN_GET_SELF_AS_OBJECT(pitch_shift);
	SN_EMPTY_HANDLE_EVENT;

	void createParameters(ParameterDataList& data) override
	{
		{
			DEFINE_PARAMETERDATA(pitch_shift, FreqRatio);
			p.setRange({ 0.25, 4.0 });
			p.setSkewForCentre(1.0);
			p.setDefaultValue(1.0);
			data.add(std::move(p));
		}
	}

	void prepare(PrepareSpecs ps)
	{
		lastSpecs = ps;
		stretchers.prepare(ps);

		auto numChannels = ps.numChannels;
		auto numSamples = ps.blockSize;
		auto numElements = numChannels * numSamples * 4;

		if (numElements > resampleBuffer.size())
			resampleBuffer.setSize(numElements);

		for(auto& s: stretchers)
			s.prepare(ps);

		if(initValue != 0.0)
		{
			setFreqRatio(initValue);
		}

		reset();
	}

	void reset()
	{
		for(auto& s: stretchers)
			s.reset();
	}

	template <typename FD> void processFrame(FD& fd)
	{
		jassertfalse;
	}

	template <typename PD> void process(PD& d)
	{
		auto& s = stretchers.get();

		s.process(d.template as<ProcessDataDyn>(), resampleBuffer.begin());
	}

	void setFreqRatio(double newValue)
	{
		if(newValue == 0.0)
			return;

		if(resampleBuffer.isEmpty() || !lastSpecs)
			return;

		newValue = jlimit(0.25, 4.0, newValue);

		for(auto& s: stretchers)
		{
			s.uptimeDelta = newValue;
		}
	}

	

	PrepareSpecs lastSpecs;
	double initValue = 1.0;
	heap<float> resampleBuffer;
	
	PolyData<VoiceData, NumVoices> stretchers;
};


/** @node fx.haas
 *  Positions a stereo signal by delaying one channel by up to 20 milliseconds.
 *  @param Position: Negative values delay the right channel and positive values delay the left.
 *
 *  Zero removes the delay from both channels. The magnitude sets the delay time.
 *  @callback reset: Clears both delay lines so previously buffered samples cannot play back.
 *  @tags fx, stereo, delay, panning
 *  @see jdsp.jpanner
 *  @warning Check the mono mix for cancellation between the delayed and undelayed channels.
 */
template <int V> class haas : public HiseDspBase,
							  public polyphonic_base
{
public:

	static const int NumChannels = 2;
	using DelayType = std::array<DelayLine<2048, DummyCriticalSection>, NumChannels>;
	using FrameType = span<float, NumChannels>;
	using ProcessType = snex::Types::ProcessData<NumChannels>;

	static constexpr int NumVoices = V;

	enum class Parameters
	{
		Position
	};

	haas() : polyphonic_base(haas::getStaticId(), false) {}

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Position, haas);
	}
    SN_PARAMETER_MEMBER_FUNCTION;

	SN_POLY_NODE_ID("haas");
	SN_GET_SELF_AS_OBJECT(haas);
	SN_EMPTY_HANDLE_EVENT;

	void createParameters(ParameterDataList& data) override;
	void prepare(PrepareSpecs ps);
	void reset();

	void processFrame(FrameType& data);

	void process(ProcessType& d);

	bool handleModulation(double&);
	void setPosition(double newValue);

	double position = 0.0;
	PolyData<DelayType, NumVoices> delay;
};

}

}
