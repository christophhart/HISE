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

#include <array>
#include <cmath>

namespace scriptnode {
using namespace juce;
using namespace hise;

enum class HpfFrequency
{
	Dynamic = -1,
	Off = 0,
	Hz1 = 1,
	Hz5 = 5
};

namespace math
{
namespace Operations
{
#define SET_ID(x) static Identifier getId() { RETURN_STATIC_IDENTIFIER(#x); }
#define SET_DEFAULT(x) float getDefaultValue() const { return x; }


#define OP_BLOCK(data, value) template <typename PD> static void op(PD& data, float value)
#define OP_SINGLE(data, value) template <typename FD> static void opSingle(FD& data, float value)
#define OP_BLOCK2SINGLE(data, value) OP_BLOCK(data, value) { for (auto ch : data) { block b(data.toChannelData(ch)); opSingle(b, value); }}

	struct mul
	{
		SET_ID(mul);

		OP_BLOCK(data, value)
		{
			for (auto ch : data)
            {
                block b(data.toChannelData(ch));
                hmath::vmuls(b, value);
            }
				
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s *= value;
		}
	};

	struct add
	{
		SET_ID(add); SET_DEFAULT(0.0f);

		OP_BLOCK(data, value)
		{
			for (auto ch : data)
			{
				block b(data.toChannelData(ch));
				hmath::vadds(b, value);
			}
				
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s += value;
		}
	};

    struct fill1
    {
        SET_ID(fill1); SET_DEFAULT(0.0f);

        OP_BLOCK(data, value)
        {
            for (auto ch : data)
            {
                auto dst = data.toChannelData(ch);
                hmath::vmovs(dst, 1.0);
            }
                
        }

        OP_SINGLE(data, value)
        {
            for (auto& s : data)
                s = 1.0f;
        }
    };

	struct clear
	{
		SET_ID(clear); SET_DEFAULT(0.0f);
        
		OP_BLOCK(data, value)
		{
			for (auto ch : data)
            {
                auto dst = data.toChannelData(ch);
                hmath::vmovs(dst, 0.0f);
            }
				
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s = 0.0f;
		}
	};

    struct intensity
    {
        
        SET_ID(intensity); SET_DEFAULT(0.0f);

        OP_BLOCK(data, value)
        {
            const float alpha = value;
            const float invAlpha = 1.0f - alpha;
            
            for (auto ch : data)
            {
                block b(data.toChannelData(ch));
                hmath::vmuls(b, alpha);
                hmath::vadds(b, invAlpha);
            }
        }

        OP_SINGLE(data, value)
        {
            const float alpha = value;
            const float invAlpha = 1.0f - alpha;
            
            for (auto& s : data)
                s = invAlpha + alpha * s;
        }
    };

    struct mod_inv
    {
        SET_ID(mod_inv); SET_DEFAULT(0.0f);

        OP_BLOCK(data, value)
        {
            for (auto ch : data)
            {
                block b(data.toChannelData(ch));
                hmath::vmuls(b, -1.0f);
                hmath::vadds(b, 1.0f);
            }
        }

        OP_SINGLE(data, value)
        {
            for (auto& s : data)
                s = 1.0f - s;
        }
    };

    struct inv
    {
        SET_ID(inv); SET_DEFAULT(0.0f);

        OP_BLOCK(data, value)
        {
            for (auto ch : data)
            {
                block b(data.toChannelData(ch));
                hmath::vmuls(b, -1.0f);
            }
        }

        OP_SINGLE(data, value)
        {
            for (auto& s : data)
                s *= -1.0f;
        }
    };

    

	struct sub
	{
		SET_ID(sub); SET_DEFAULT(0.0f);

		OP_BLOCK(data, value)
		{
			for (auto ch : data)
            {
                block b(data.toChannelData(ch));
                hmath::vadds(b, -value);
            }
				
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s -= value;
		}
	};

	struct div
	{
		SET_ID(div); SET_DEFAULT(1.0f);

		OP_BLOCK(data, value)
		{
			auto factor = value > 0.0f ? 1.0f / value : 0.0f;

			for (auto ch : data)
            {
                block b(data.toChannelData(ch));
                hmath::vmuls(b, factor);
            }
				
		}

		OP_SINGLE(data, value)
		{
			auto factor = value > 0.0f ? 1.0f / value : 0.0f;

			for (auto& s : data)
				s *= factor;
		}
	};

    struct fmod
	{
		SET_ID(fmod); SET_DEFAULT(1.0f);

		OP_BLOCK(data, value)
		{
            if(value == 0.0f)
                return;

			for (auto ch : data)
			{
				block b(data.toChannelData(ch));

                for (auto& s : b)
					s = hmath::fmod(s, value);
			}
		};

		OP_SINGLE(data, value)
		{
            if(value == 0.0f)
                return;

			for (auto& s : data)
				s = hmath::fmod(s, value);
		}
	};

	struct tanh
	{
		SET_ID(tanh); SET_DEFAULT(1.0f);

		OP_BLOCK2SINGLE(data, value);

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s = tanhf(s * value);
		}
	};

	struct pi
	{
		SET_ID(pi); SET_DEFAULT(2.0f);

		OP_BLOCK(data, value)
		{
			for (auto ch : data)
            {
                block b(data.toChannelData(ch));
				hmath::vmuls(b, float_Pi * value);
            }
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s *= (float_Pi * value);
		}
	};

	struct sin
	{
		SET_ID(sin); SET_DEFAULT(2.0f);

		OP_BLOCK2SINGLE(data, unused);

		OP_SINGLE(data, unused)
		{
			for (auto& s : data)
				s = sinf(s);
		}
	};

	struct sig2mod
	{
		SET_ID(sig2mod); SET_DEFAULT(0.0f);

		OP_BLOCK2SINGLE(data, unused);

		OP_SINGLE(data, unused)
		{
			for (auto& s : data)
				s = s * 0.5f + 0.5f;
		}
	};

    struct mod2sig
    {
        SET_ID(mod2sig); SET_DEFAULT(0.0f);

        OP_BLOCK2SINGLE(data, unused);

        OP_SINGLE(data, unused)
        {
            for (auto& s : data)
                s = s * 2.0f - 1.0f;
        }
    };

    struct rect
    {
        SET_ID(rect); SET_DEFAULT(0.0f);

        OP_BLOCK2SINGLE(data, unused);

        OP_SINGLE(data, unused)
        {
            for (auto& s : data)
                s = (float)s >= 0.5f;
        }
    };

	struct clip
	{
		SET_ID(clip); SET_DEFAULT(1.0f);

		OP_BLOCK(data, value)
		{
			for (auto ch : data)
            {
                block b(data.toChannelData(ch));
				hmath::vclip(b, -value, value);
            }
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s *= jlimit(-value, value, s);
		}
	};

	struct square
	{
		SET_ID(square); SET_DEFAULT(1.0f);

		OP_BLOCK(data, value)
		{
			for (auto ch : data)
            {
                block b(data.toChannelData(ch));
				hmath::vmul(b, b);
            }
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s *= s;
		}
	};

	struct sqrt
	{
		SET_ID(sqrt); SET_DEFAULT(1.0f);

		OP_BLOCK2SINGLE(data, unused);

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s = sqrtf(s);
		}
	};

	struct pow
	{
		SET_ID(pow); SET_DEFAULT(1.0f);

		OP_BLOCK2SINGLE(data, unused);

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s = powf(s, value);
		}
	};

	struct abs
	{
		SET_ID(abs); SET_DEFAULT(0.0f);

		OP_BLOCK(data, unused)
		{
			for (auto& ch : data)
            {
                block b(data.toChannelData(ch));
                hmath::vabs(b);
            }
				
		}

		OP_SINGLE(data, value)
		{
			for (auto& s : data)
				s = hmath::abs(s);
		}
	};
}

template <class OpType> class OpNodeBase : public mothernode,
										   public polyphonic_base
{
public:

	OpNodeBase():
		polyphonic_base(OpType::getId(), false)
	{

	}

	virtual ~OpNodeBase() {};

	SN_DEFAULT_INIT(OpType);

	float getDefaultValue() const
	{
		if constexpr (prototypes::check::getDefaultValue<OpType>::value)
			return obj.getDefaultValue();
		else
			return 1.0f;
	}

	OpType obj;
};

template <int DataSize> struct complex_data_lut: public scriptnode::data::base
{
    SN_NODE_ID(DataSize ? "table" : "pack");
    SN_GET_SELF_AS_OBJECT(complex_data_lut);

    SN_EMPTY_HANDLE_EVENT;
    SN_EMPTY_SET_PARAMETER;
    SN_EMPTY_INITIALISE;
    SN_EMPTY_RESET;
    SN_EMPTY_CREATE_PARAM;
    SN_EMPTY_PREPARE;

    bool isPolyphonic() const { return false; };

    template <typename ProcessDataType> void process(ProcessDataType& data) noexcept
    {
        DataReadLock l(this);

        if (!tableData.isEmpty())
        {
            auto v = data.getRawDataPointers()[0][0];
            
            if constexpr (DataSize == 0)
                v = jlimit<float>(0.0f, (float)(tableData.size()-1), v * (float)tableData.size());
            else
                v = jlimit(0.0f, 1.0f, v);
            
            for (auto& ch : data)
            {
                for (auto& s : data.toChannelData(ch))
                {
                    processFloat(s);
                }
            }

            externalData.setDisplayedValue(v);
        }
    }

    void processFloat(float& s)
    {
        InterpolatorType ip(s);
        s = tableData[ip];
    }

    void setExternalData(const ExternalData& d, int) override
    {
        base::setExternalData(d, 0);
        d.referBlockTo(tableData, 0);
    }

    template <typename FrameDataType> void processFrame(FrameDataType& data) noexcept
    {
        DataReadLock l(this);
        
        if (!tableData.isEmpty())
        {
            auto v = data[0];
            
            if constexpr (DataSize == 0)
                v = jlimit<float>(0.0f, (float)(tableData.size()-1), v * (float)tableData.size());
            else
                v = jlimit(0.0f, 1.0f, v);
            
            for(auto& s: data)
            {
                processFloat(s);
            }


            externalData.setDisplayedValue(v);
        }
    }

    block tableData;

    using TableClampType = index::clamped<DataSize>;
    using InterpolatorType = index::lerp<index::normalised<float, TableClampType>>;
    
    JUCE_DECLARE_WEAK_REFERENCEABLE(complex_data_lut);
};

/** @node math.table
 *  Looks up each input sample in an external table with linear interpolation.
 *  @tags math, lookup, waveshaping
 *  @see math.pack
 *  @hint Convert bipolar audio to the table's zero-to-one input range before lookup.
 */
using table = complex_data_lut<SAMPLE_LOOKUP_TABLE_SIZE>;

/** @node math.pack
 *  Uses each sample as a normalized position in a slider pack and interpolates between sliders.
 *  @tags math, lookup, sliderpack
 *  @see math.table
 */
using pack = complex_data_lut<0>;

/** @node math.map
 *  Clips samples to an ascending input range and maps them linearly to an output range.
 *  @param InputStart: Input value corresponding to the start of the output range.
 *  @param InputEnd: Upper limit of the input range.
 *  @param OutputStart: Output value at the lower input limit.
 *  @param OutputEnd: Output value at the upper input limit.
 *  @tags math, scaling, range
 *  @hint To invert the mapping, reverse the output limits rather than the input limits.
 */
struct map: public mothernode
{
    enum class Parameters
    {
        InputStart,
        InputEnd,
        OutputStart,
        OutputEnd,
    };
    
    SNEX_NODE(map);
    static constexpr bool isPolyphonic() { return false; }
    
    SN_EMPTY_HANDLE_EVENT;
    SN_EMPTY_PREPARE;
    SN_EMPTY_RESET;
    
    template <int P> void setParameter(double v)
    {
        if(P == 0) inStart = (float)v;
        if(P == 1) inEnd = (float)v;
        if(P == 2) outStart = (float)v;
        if(P == 3) outEnd = (float)v;
        
        auto inLengthInv = inEnd == inStart ? 0.0f : (1.0f / (inEnd - inStart));
        auto outLength = (outEnd - outStart);
        
        rangeFactor = inLengthInv * outLength;
        clipMax = hmath::abs(inEnd - inStart);
    }
    
    template <typename T> void op(T& value)
    {
        value -= inStart;
        
        value = hmath::range(value, 0.0f, clipMax);
        
        value *= rangeFactor;
        value += outStart;
    }
    
    template <typename PD> void process(PD& d)
    {
        
        for(auto& ch: d)
        {
            auto b = d.toChannelData(ch);
            op(b);
        }
    }

    template <typename FD> void processFrame(FD& d)
    {
        for(auto& s: d)
            op(s);
    }

    void createParameters(ParameterDataList& data)
    {
        {
            DEFINE_PARAMETERDATA(OpNode, InputStart);
            p.setDefaultValue(0.0f);
            data.add(std::move(p));
        }
        {
            DEFINE_PARAMETERDATA(OpNode, InputEnd);
            p.setDefaultValue(1.0f);
            data.add(std::move(p));
        }
        {
            DEFINE_PARAMETERDATA(OpNode, OutputStart);
            p.setDefaultValue(0.0f);
            data.add(std::move(p));
        }
        {
            DEFINE_PARAMETERDATA(OpNode, OutputEnd);
            p.setDefaultValue(1.0f);
            data.add(std::move(p));
        }
    }
    
private:
    
    float inStart = 0.0f;
    float inEnd = 1.0f;
    
    float outStart = 0.0f;
    float outEnd = 1.0f;
    
    float clipMax = 1.0f;
    float rangeFactor = 1.0f;
};

template <class OpType, int V> class OpNode: public OpNodeBase<OpType>
{
public:

	using OperationType = OpType;
	constexpr static int NumVoices = V;

	enum class Parameters
	{
		Value
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(Value, OpNode);
	}

	SN_PARAMETER_MEMBER_FUNCTION;

	SN_POLY_NODE_ID(OpType::getId());
	SN_GET_SELF_AS_OBJECT(OpNode);
	SN_EMPTY_HANDLE_EVENT;
	
	OpNode()
	{
		for (auto v : value)
			v = this->getDefaultValue();
	}

	OpNode(const OpNode& other) = default;

	template <typename PD> void process(PD& d)
	{
		this->obj.op(d, value.get());
	}

	template <typename FD> void processFrame(FD& d)
	{
		this->obj.opSingle(d, value.get());
	}

	SN_EMPTY_RESET;

	void prepare(PrepareSpecs ps)
	{
		value.prepare(ps);
	}

	void createParameters(ParameterDataList& data)
	{
		{
			DEFINE_PARAMETERDATA(OpNode, Value);
			p.setDefaultValue(this->getDefaultValue());
			data.add(std::move(p));
		}
	}

	void setValue(double newValue)
	{
		for (auto& v : value)
			v = (float)newValue;
	}

	PolyData<float, NumVoices> value;
};

#define DEFINE_MONO_OP_NODE(monoName) template <int NV> using monoName = OpNode<Operations::monoName, 1>;

#define DEFINE_OP_NODE(monoName) template <int NV> using monoName = OpNode<Operations::monoName, NV>;

/** @node math.mul
 *  Multiplies each sample by a scalar.
 *  @param Value: Linear gain factor.
 *
 *  Zero silences the signal and one leaves its amplitude unchanged.
 *  @tags math, gain, multiply
 *  @see math.div
 */
DEFINE_OP_NODE(mul);

/** @node math.add
 *  Adds a constant offset to every sample.
 *  @param Value: Offset to add to the input.
 *  @tags math, offset
 *  @see math.sub
 */
DEFINE_OP_NODE(add);

/** @node math.fill1
 *  Replaces every sample with one.
 *  @param Value: Unused. The output is always one.
 *  @tags math, constant
 *  @see math.clear
 */
DEFINE_MONO_OP_NODE(fill1);

/** @node math.sub
 *  Subtracts a constant offset from every sample.
 *  @param Value: Amount to subtract from the input.
 *  @tags math, offset
 *  @see math.add
 */
DEFINE_OP_NODE(sub);

/** @node math.div
 *  Divides each sample by a positive scalar.
 *  @param Value: Divisor. Zero or negative values silence the signal.
 *  @tags math, divide
 *  @see math.mul
 */
DEFINE_OP_NODE(div);

/** @node math.tanh
 *  Soft-clips the input with the hyperbolic tangent function.
 *  @param Value: Linear gain applied before saturation.
 *  @tags math, saturation, waveshaping
 *  @see math.clip
 */
DEFINE_OP_NODE(tanh);

/** @node math.fmod
 *  Computes the floating-point remainder of each sample divided by a scalar.
 *  @param Value: Divisor. Zero leaves the input unchanged.
 *  @tags math, modulo, remainder
 *  @see math.div
 */
DEFINE_OP_NODE(fmod);

/** @node math.clip
 *  Limits samples symmetrically in block processing.
 *  @param Value: Positive limit. The lower limit is its negative.
 *  @tags math, clipping
 *  @see math.tanh
 *  @warning Frame processing multiplies the original sample by the clamped value instead.
 */
DEFINE_OP_NODE(clip);

/** @node math.sin
 *  Computes the sine of each input sample in radians.
 *  @param Value: Unused. Scale the input to change the phase range.
 *  @tags math, trigonometry
 *  @see math.pi
 */
DEFINE_MONO_OP_NODE(sin);

/** @node math.pi
 *  Multiplies each sample by pi and a scale factor.
 *  @param Value: Multiplier for pi. Two maps a unit ramp to one full cycle in radians.
 *  @tags math, phase
 *  @see math.sin
 */
DEFINE_MONO_OP_NODE(pi);

/** @node math.rect
 *  Outputs one for samples at or above 0.5 and zero otherwise.
 *  @param Value: Unused. The threshold is fixed at 0.5.
 *  @tags math, threshold, gate
 *  @see math.abs
 */
DEFINE_MONO_OP_NODE(rect);

/** @node math.sig2mod
 *  Converts a bipolar signal from -1 to 1 into a modulation signal from zero to one.
 *  @param Value: Unused. The conversion is fixed.
 *  @tags math, modulation, unipolar
 *  @see math.mod2sig
 */
DEFINE_MONO_OP_NODE(sig2mod);

/** @node math.mod2sig
 *  Converts modulation from zero to one into a bipolar signal from -1 to 1.
 *  @param Value: Unused. The conversion is fixed.
 *  @tags math, modulation, bipolar
 *  @see math.sig2mod
 */
DEFINE_MONO_OP_NODE(mod2sig);

/** @node math.mod_inv
 *  Subtracts each sample from one to invert a normalized modulation signal.
 *  @param Value: Unused. The inversion is fixed.
 *  @tags math, modulation, invert
 *  @see math.inv
 */
DEFINE_MONO_OP_NODE(mod_inv);

/** @node math.inv
 *  Reverses signal polarity by negating every sample.
 *  @param Value: Unused. The multiplier is fixed at -1.
 *  @tags math, polarity, invert
 *  @see math.mod_inv
 */
DEFINE_MONO_OP_NODE(inv);

/** @node math.abs
 *  Takes the absolute value of each sample for full-wave rectification.
 *  @param Value: Unused. Negative samples always become positive.
 *  @tags math, rectification
 *  @see math.rect
 */
DEFINE_MONO_OP_NODE(abs);

/** @node math.clear
 *  Replaces every sample with zero.
 *  @param Value: Unused. The output is always zero.
 *  @tags math, silence
 *  @see math.fill1
 */
DEFINE_MONO_OP_NODE(clear);

/** @node math.square
 *  Multiplies each sample by itself.
 *  @param Value: Unused. The exponent is fixed at two.
 *  @tags math, power
 *  @see math.pow
 */
DEFINE_OP_NODE(square);

/** @node math.intensity
 *  Blends a constant one with the input to control modulation depth.
 *  @param Value: Blend from constant one at zero to the original input at one.
 *  @tags math, modulation, intensity
 *  @see math.mul
 */
DEFINE_OP_NODE(intensity);

/** @node math.sqrt
 *  Takes the square root of each sample.
 *  @param Value: Unused. The exponent is fixed at one half.
 *  @tags math, power
 *  @see math.square
 *  @warning Negative samples are outside the real square root domain.
 */
DEFINE_OP_NODE(sqrt);

/** @node math.pow
 *  Raises each sample to a configurable power.
 *  @param Value: Exponent applied to the input sample.
 *  @tags math, power
 *  @see math.square
 *  @warning A fractional exponent can produce invalid results for negative inputs.
 */
DEFINE_OP_NODE(pow);

template <typename ExpressionClass> struct expression_base
{
	static Identifier getId() { return "expr"; };

	template <typename T> static void op(T& data, float value)
	{
		for (auto& ch : data)
		{
			for (auto& s : data.toChannelData(ch))
				s = ExpressionClass::op(s, value);
		}
	}
	template <typename T> static void opSingle(T& data, float value)
	{
		for (auto& s : data)
			s = ExpressionClass::op(s, value);
	}
};

/** @node math.expr
 *  Evaluates a SNEX expression for every sample on each channel.
 *  @param Value: Second argument passed to the expression alongside the input sample.
 *  @property Code: Expression whose result replaces the current sample.
 *  @property Debug: Enables logging of calculated values for inspection.
 *  @tags math, expression, snex
 *  @see control.cable_expr
 */
template <int NV, class ExpressionClass> using expr = OpNode<expression_base<ExpressionClass>, NV>;


#if HISE_INCLUDE_RT_NEURAL

/** TODO:
 * - Parameters
 * - ProcessingModes
 */
template <int NV, typename IndexType, HpfFrequency FixHpfType=HpfFrequency::Dynamic> struct neural:
public runtime_target::indexable_target<IndexType, runtime_target::RuntimeTarget::NeuralNetwork, hise::NeuralNetwork*>,
public polyphonic_base
{
public:

    SN_NODE_ID("neural");
    
    SN_GET_SELF_AS_OBJECT(neural);
    
    SN_DESCRIPTION("Runs a per-sample inference on the first channel of the signal using a neural network");
    
    SN_EMPTY_INITIALISE;
    
    neural():
      polyphonic_base(getStaticId(), false)
    {};

    ~neural()
    {
        this->disconnect();
    }

    void setHpfFrequency(HpfFrequency newFrequency)
    {
        if(FixHpfType == HpfFrequency::Dynamic)
        {
			if (hpfFrequency == newFrequency)
				return;

			hpfFrequency = newFrequency;
			clearFilterState();
			updateHpfCoefficients(lastSpecs.sampleRate);
        }
    }

    void createParameters(ParameterDataList&)
    {
        // Neural node currently exposes no adjustable parameters at the DSP level.
    }
    
    void prepare(PrepareSpecs ps)
    {
        if(!ps)
            return;

        lastSpecs = ps;

        auto originalNetwork = static_cast<NeuralNetwork*>(this->currentConnection.source);;
        
        if(originalNetwork != nullptr)
        {
            initialisedCorrectly = true;

            auto numClones = NV;

            if(originalNetwork->context.shouldCloneChannels())
                numClones *= ps.numChannels;

            thisNetwork = originalNetwork->clone(numClones);

            voiceIndexOffsets.prepare(ps);

            int idx = 0;

            for(auto& v: voiceIndexOffsets)
            {
                v = idx;
                idx += ps.numChannels;
            }
        }
        else if (FixHpfType != HpfFrequency::Dynamic)
        {
            if(!initialisedCorrectly)
            {
				ps.reportError(scriptnode::Error::NoNeuralNetwork, this->index.getIndex(), 0);
				return;
            }
        }

        filterState.prepare(ps);
        updateHpfCoefficients(ps.sampleRate);

        reset();
    }

    static constexpr bool isPolyphonic() { return NV > 1; }

    void reset()
    {
        auto currentNetwork = getCurrentNetwork();
        if(currentNetwork != nullptr)
        {
            for(auto v: voiceIndexOffsets)
            {
                for(int c = 0; c < lastSpecs.numChannels; c++)
                {
                    currentNetwork->reset(v + c);
                    currentNetwork->warmup(v + c, warmup);
                }
            }
        }

        clearFilterState();
    }

    void onValue(NeuralNetwork*) override {};
    
    void onConnectionChange() override
    {
        prepare(lastSpecs);
    };
    
    int getNumExpectedNetworks() const
    {
        return (isPolyphonic() ? NV : 1) * lastSpecs.numChannels;
    }

    SN_EMPTY_HANDLE_EVENT;
    
    bool shouldUseHpf() const
    {
        if constexpr (FixHpfType == HpfFrequency::Off)
            return false;

        return hpfFrequency > HpfFrequency::Off;
    }

    template <typename PD> void process(PD& data)
    {
        auto currentNetwork = getCurrentNetwork();
        
        if(currentNetwork != nullptr && getNumExpectedNetworks() == currentNetwork->getNumNetworks())
        {
            auto offset = voiceIndexOffsets.get();
            const bool useHpf = shouldUseHpf();
            auto* state = useHpf ? &filterState.get() : nullptr;

            int c = 0;

            for(auto& ch: data)
            {
                auto bl = data.toChannelData(ch);

                if(useHpf && state != nullptr)
                {
                    for(auto& s: bl)
                    {
                        currentNetwork->process(offset + c, &s, &s);
                        s = processHpfSample(s, c, *state);
                    }
                }
                else
                {
                    for(auto& s: bl)
                        currentNetwork->process(offset + c, &s, &s);
                }

                c++;
            }
        }
    }

    template <typename FD> void processFrame(FD& data)
    {
        auto currentNetwork = getCurrentNetwork();
        if(currentNetwork != nullptr && data.size() == currentNetwork->getNumNetworks())
        {
            auto offset = voiceIndexOffsets.get();
            const bool useHpf = shouldUseHpf();
            auto* state = useHpf ? &filterState.get() : nullptr;

            int c = 0;

            if(useHpf && state != nullptr)
            {
                for(auto& s: data)
                {
                    currentNetwork->process(offset + c, &s, &s);
                    s = processHpfSample(s, c, *state);
                    c++;
                }
            }
            else
            {
                for(auto& s: data)
                    currentNetwork->process(offset + c++, &s, &s);
            }
        }
    }

    NeuralNetwork* getCurrentNetwork()
    {
        return thisNetwork.get();
    }

    int warmup = HISE_NEURAL_NETWORK_WARMUP_TIME;

private:

    bool initialisedCorrectly = false;

    static constexpr int maxFilterChannels = 4;
    using FilterStateArray = std::array<float, maxFilterChannels * 4>;

    void updateHpfCoefficients(double sampleRate)
    {
        if(sampleRate <= 0.0 || hpfFrequency <= HpfFrequency::Off)
        {
            setBypassCoefficients();
            return;
        }

        double freq = (hpfFrequency == HpfFrequency::Hz1) ? 1.0 : 5.0;
        const double K = std::tan(double_Pi * freq / sampleRate);
        const double rootTwo = std::sqrt(2.0);
        const double norm = 1.0 / (1.0 + rootTwo * K + K * K);

        b0 = static_cast<float>(norm);
        b1 = static_cast<float>(-2.0 * norm);
        b2 = static_cast<float>(norm);
        a1 = static_cast<float>(2.0 * (K * K - 1.0) * norm);
        a2 = static_cast<float>((1.0 - rootTwo * K + K * K) * norm);
    }

    void setBypassCoefficients()
    {
        b0 = 1.0f;
        b1 = 0.0f;
        b2 = 0.0f;
        a1 = 0.0f;
        a2 = 0.0f;
    }

    void clearFilterState()
    {
        for (auto& voiceState : filterState.all())
            voiceState.fill(0.0f);
    }

    float processHpfSample(float input, int channel, FilterStateArray& state)
    {
        if(channel >= maxFilterChannels)
            return input;

        const int offset = channel * 4;

        const float x1 = state[offset];
        const float x2 = state[offset + 1];
        const float y1 = state[offset + 2];
        const float y2 = state[offset + 3];

        const float output = b0 * input + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;

        state[offset + 1] = x1;
        state[offset] = input;
        state[offset + 3] = y1;
        state[offset + 2] = output;

        return output;
    }

    NeuralNetwork::Ptr thisNetwork;
    PrepareSpecs lastSpecs;
    PolyData<int, NV> voiceIndexOffsets;
    PolyData<FilterStateArray, NV> filterState;
    HpfFrequency hpfFrequency = FixHpfType;
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
};

#else

template <int NV, typename IndexType, HpfFrequency Unused=HpfFrequency::Dynamic> struct neural: public polyphonic_base
{
	SN_NODE_ID("neural");
    
    SN_GET_SELF_AS_OBJECT(neural);
    
    SN_DESCRIPTION("Runs a per-sample inference on the first channel of the signal using a neural network");
    
    neural():
      polyphonic_base(getStaticId(), false)
    {};

    SN_EMPTY_INITIALISE;
    SN_EMPTY_RESET;
    SN_EMPTY_MOD;
    SN_EMPTY_PREPARE;
    SN_EMPTY_PROCESS;
    SN_EMPTY_PROCESS_FRAME;
    SN_EMPTY_CREATE_PARAM;
};

#endif

}
}
