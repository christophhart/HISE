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
 *   which also must be licenced for commercial applications:
 *
 *   http://www.juce.com
 *
 *   ===========================================================================
 */

#pragma once

namespace scriptnode 
{
using namespace juce;
using namespace hise;




namespace control
{
	/** @node control.cable_pack
	 *  Looks up a control value in a slider pack using discrete steps.
	 *  @param Value: Normalized position selecting a slider from the first to the last.
	 *  @callback setExternalData: Reapplies the last position when a nonempty pack is attached.
	 *  @tags control, lookup, steps, sliderpack
	 *  @see control.cable_table
	 *  @hint Use cable_table for a continuously interpolated curve.
	 */
	template <typename ParameterClass> struct cable_pack : public data::base,
														   public pimpl::parameter_node_base<ParameterClass>,
														   public pimpl::no_processing
	{
		SN_NODE_ID("cable_pack");
		SN_GET_SELF_AS_OBJECT(cable_pack);
		SN_ADD_SET_VALUE(cable_pack);
		SN_PARAMETER_NOSIGNAL_CONSTRUCTOR(cable_pack, ParameterClass);

		void setExternalData(const ExternalData& d, int index) override
		{
			base::setExternalData(d, index);

			if (d.numSamples > 0)
			{
				d.referBlockTo(b, 0);

				setValue(lastValue);
			}
		}

		block b;

		void setValue(double v)
		{
			lastValue = v;

			DataReadLock l(this);

			if (b.size() > 0)
			{
				IndexType index(v);

				v = b[index];

				if(this->getParameter().isConnected())
					this->getParameter().call(v);

				externalData.setDisplayedValue((double)index.getIndex(b.size()));
			}
		}
		
		using IndexType = index::normalised<double, index::clamped<0>>;

		double lastValue = 0.0;
	};

	/** @node control.sliderbank
	 *  Multiplies a common input by each slider and sends the products to separate targets.
	 *  @param Value: Common multiplier. One sends the slider values unchanged.
	 *  @property NumParameters: Number of output slots, one per connected slider.
	 *  @tags control, sliderpack, distribution
	 *  @see control.clone_pack
	 *  @see control.xfader
	 *  @hint Connect targets in slider order. Each output uses the slider at the same index.
	 */
	template <typename ParameterClass> struct sliderbank : public data::base,
														   public pimpl::parameter_node_base<ParameterClass>,
														   public pimpl::no_processing,
														   public hise::ComplexDataUIUpdaterBase::EventListener
	{
		SN_NODE_ID("sliderbank");
		SN_GET_SELF_AS_OBJECT(sliderbank);
		SN_ADD_SET_VALUE(sliderbank);
		SN_PARAMETER_NOSIGNAL_CONSTRUCTOR(sliderbank, ParameterClass);

		void initialise(ObjectWithValueTree* n)
		{
			this->p.initialise(n);
		}

		void onComplexDataEvent(hise::ComplexDataUIUpdaterBase::EventType t, var data) override
		{
			if (t == ComplexDataUIUpdaterBase::EventType::ContentChange)
			{
				switch ((int)data)
				{
					case 0: callSlider<0>(lastValue); break;
					case 1: callSlider<1>(lastValue); break;
					case 2: callSlider<2>(lastValue); break;
					case 3: callSlider<3>(lastValue); break;
					case 4: callSlider<4>(lastValue); break;
					case 5: callSlider<5>(lastValue); break;
					case 6: callSlider<6>(lastValue); break;
					case 7: callSlider<7>(lastValue); break; 
				}
			}
		}

		void setExternalData(const ExternalData& d, int index) override
		{
			if (this->externalData.obj != nullptr)
			{
				this->externalData.obj->getUpdater().removeEventListener(this);
			}

			base::setExternalData(d, index);

			if (d.numSamples > 0)
			{
				if (auto sp = dynamic_cast<SliderPackData*>(d.obj))
				{
					d.obj->getUpdater().addEventListener(this);

					if constexpr (ParameterClass::isStaticList())
					{
						if (d.numSamples != ParameterClass::getNumParameters())
						{
							sp->setNumSliders(ParameterClass::getNumParameters());
						}
					}
				}

				d.referBlockTo(b, 0);

				setValue(lastValue);
			}
		}

		block b;

		template <int P> void callSlider(double v)
		{
			if constexpr (ParameterClass::isStaticList())
			{
				if constexpr (P <ParameterClass::getNumParameters())
                {
                    auto& pToCall = this->getParameter().template getParameter<P>();
                    
                    if(pToCall.isConnected())
                        pToCall.call(v * b[P]);
                }
			}
			else
			{
				if (P < b.size() && P < this->getParameter().getNumParameters())
					this->getParameter().template getParameter<P>().call(v * b[P]);
			}
		}

		void setValue(double v)
		{
			lastValue = v;

			DataReadLock l(this);

			if (b.size() > 0)
			{
				callSlider<0>(v);
				callSlider<1>(v);
				callSlider<2>(v);
				callSlider<3>(v);
				callSlider<4>(v);
				callSlider<5>(v);
				callSlider<6>(v);
				callSlider<7>(v);
			}
		}

	private:

		double lastValue = 0.0;
	};


	

	/** @node control.file_analyser
	 *  Measures a property of an attached audio file and sends the result as an unscaled value.
	 *  @property Mode: Selects peak magnitude, detected pitch in Hz or duration in milliseconds.
	 *  @callback setExternalData: Analyses a nonempty file and forwards the result only if it is nonzero.
	 *  @tags control, analysis, audio file
	 *  @see core.file_player
	 *  @warning A silent file in Peak mode does not send zero to clear the previous result.
	 */
	template <typename ParameterClass, typename AnalyserType>
	struct file_analyser: public scriptnode::data::base,
						  public pimpl::no_processing,
						  public pimpl::templated_mode,
						  public pimpl::no_mod_normalisation,
						  public pimpl::parameter_node_base<ParameterClass>
	{
		SN_NODE_ID("file_analyser");
		SN_GET_SELF_AS_OBJECT(file_analyser);

		file_analyser() :
			templated_mode(getStaticId(), "file_analysers"),
			pimpl::no_processing(getStaticId()),
			pimpl::parameter_node_base<ParameterClass>(getStaticId()),
			no_mod_normalisation(getStaticId(), {})
		{};


		SN_EMPTY_CREATE_PARAM;

		void initialise(ObjectWithValueTree* n)
		{
			if constexpr (prototypes::check::initialise<AnalyserType>::value)
				analyser.initialise(n);
		}

		void setExternalData(const snex::ExternalData& d, int index) override
		{
			block b;
			d.referBlockTo(b, 0);

			if (b.size() > 0)
			{
				auto v = analyser.getValue(d);

				if (v != 0.0)
					this->getParameter().call(v);
			}
		}

		AnalyserType analyser;
	};

	struct input_toggle_base: public mothernode
	{
		virtual ~input_toggle_base() {};

		struct Data
		{
			bool useValue1 = false;
			double v1 = 0.0;
			double v2 = 0.0;
		};

		virtual const Data& getUIData() const = 0;

	private:

		JUCE_DECLARE_WEAK_REFERENCEABLE(input_toggle_base);
	};

	/** @node control.input_toggle
	 *  Switches between two stored raw values without interpolating between them.
	 *  @param Input: Selects Value1 below 0.5 and Value2 otherwise.
	 *  @param Value1: First value. Updates pass through only when this input is selected.
	 *  @param Value2: Second value. Updates pass through only when this input is selected.
	 *  @tags control, switch, selector
	 *  @see control.blend
	 *  @see control.branch_cable
	 */
	template <int NV, typename ParameterClass> struct input_toggle : public input_toggle_base,
																	 public pimpl::parameter_node_base<ParameterClass>,
																     public pimpl::no_mod_normalisation,
																	 public polyphonic_base,
																	 public pimpl::no_processing
	{
		static constexpr int NumVoices = NV;

		SN_POLY_NODE_ID("input_toggle");
		SN_GET_SELF_AS_OBJECT(input_toggle);

		input_toggle() :
			pimpl::parameter_node_base<ParameterClass>(getStaticId()),
			pimpl::no_mod_normalisation(getStaticId(), {"Value1", "Value2" }),
			pimpl::no_processing(getStaticId()),
		    polyphonic_base(getStaticId(), false)
		{};


		enum class Parameters
		{
			Input,
			Value1,
			Value2
		};

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(Input, input_toggle);
			DEF_PARAMETER(Value1, input_toggle);
			DEF_PARAMETER(Value2, input_toggle);
		};
		SN_PARAMETER_MEMBER_FUNCTION;

		void setInput(double input)
		{
			for(auto& d: data)
			{
				d.useValue1 = input < 0.5;

				if (this->getParameter().isConnected())
					this->getParameter().call(d.useValue1 ? d.v1 : d.v2);
			}
			
		}

		void setValue1(double input)
		{
			for(auto& d: data)
			{
				d.v1 = input;

				if (d.useValue1)
				{
					if (this->getParameter().isConnected())
						this->getParameter().call(d.v1);
				}
			}
		}

		void setValue2(double input)
		{
			for(auto& d: data)
			{
				d.v2 = input;

				if (!d.useValue1)
				{
					if (this->getParameter().isConnected())
						this->getParameter().call(d.v2);
				}
			}
		}

		void prepare(PrepareSpecs ps) override
		{
			data.prepare(ps);
		}

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(input_toggle, Input);
				p.setRange({ 0.0, 1.0, 1.0, 1.0 });
				p.setParameterValueNames({ "Input 1", "Input 2"});
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(input_toggle, Value1);
				p.setRange({ 0.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(input_toggle, Value2);
				p.setRange({ 0.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
		}

		const Data& getUIData() const override { return data.getFirst(); }

		PolyData<Data, NV> data;

		JUCE_DECLARE_WEAK_REFERENCEABLE(input_toggle);
	};

	struct TempoData
	{
		TempoData() = default;

		double currentTempoMilliseconds = 500.0;
		double lastMs = 0.0;
		bool enabled = false;
		double unsyncedTime = false;
		double multiplier = 1.0;
		TempoSyncer::Tempo currentTempo = TempoSyncer::Tempo::Eighth;
		double bpm = 120.0;

		void refresh()
		{
			if (enabled)
				currentTempoMilliseconds = TempoSyncer::getTempoInMilliSeconds(bpm, currentTempo) * multiplier;
			else
				currentTempoMilliseconds = unsyncedTime;
		}

		bool handleModulation(double& modValue)
		{
			if (lastMs != currentTempoMilliseconds)
			{
				lastMs = currentTempoMilliseconds;
				modValue = currentTempoMilliseconds;
				return true;
			}

			return false;
		}
	};

	class clock_base : public mothernode,
					   public hise::TempoListener
	{
	public:

		clock_base(const Identifier& id)
		{
			cppgen::CustomNodeProperties::addNodeIdManually(id, PropertyIds::OutsideSignalPath);
		}

		virtual ~clock_base()
		{
			if (tempoSyncer != nullptr)
				tempoSyncer->deregisterItem(this);
		}

		SN_EMPTY_INITIALISE;
		SN_EMPTY_RESET;
		SN_EMPTY_PROCESS;
		SN_EMPTY_PROCESS_FRAME;
		SN_EMPTY_HANDLE_EVENT

		void prepare(PrepareSpecs ps)
		{
			jassert(ps.voiceIndex != nullptr);

            if(tempoSyncer == nullptr)
            {
                tempoSyncer = ps.voiceIndex->getTempoSyncer();
                tempoSyncer->registerItem(this);
            }
		}

	protected:

		DllBoundaryTempoSyncer* tempoSyncer = nullptr;
	};

	class tempo_sync_base: public clock_base
	{
	public:

		tempo_sync_base(const Identifier& id):
		  clock_base(id)
		{};

		virtual ~tempo_sync_base() {};

		virtual TempoData getUIData() const = 0;


	private:
		JUCE_DECLARE_WEAK_REFERENCEABLE(tempo_sync_base);
	};


	/** @node control.tempo_sync
	 *  Converts a musical division into a duration in milliseconds at the current tempo.
	 *  @param Tempo: Musical division used for the base duration.
	 *  @param Multiplier: Number of divisions in the synchronized duration.
	 *  @param Enabled: Use the tempo-derived duration when enabled or UnsyncedTime when disabled.
	 *  @param UnsyncedTime: Fixed duration in milliseconds used when synchronization is off.
	 *  @tags control, tempo, sync, milliseconds
	 *  @see control.timer
	 *  @see core.fix_delay
	 *  @hint This sends a duration, not a periodic trigger. Feed it into a timer to generate ticks.
	 */
	template <int NV> class tempo_sync : public tempo_sync_base,
										 public polyphonic_base,
										 public pimpl::no_mod_normalisation
	{
	public:

		static constexpr int NumVoices = NV;

		enum class Parameters
		{
			Tempo,
			Multiplier,
			Enabled,
			UnsyncedTime
		};

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(Tempo, tempo_sync);
			DEF_PARAMETER(Multiplier, tempo_sync);
			DEF_PARAMETER(Enabled, tempo_sync);
			DEF_PARAMETER(UnsyncedTime, tempo_sync);
		}
		SN_PARAMETER_MEMBER_FUNCTION;

		tempo_sync() :
			tempo_sync_base(getStaticId()),
			polyphonic_base(getStaticId()),
			no_mod_normalisation(getStaticId(), {})
		{};

		SN_POLY_NODE_ID("tempo_sync");

		SN_GET_SELF_AS_OBJECT(tempo_sync);

		SN_EMPTY_INITIALISE;
		SN_EMPTY_RESET;
		SN_EMPTY_PROCESS;
		SN_EMPTY_PROCESS_FRAME;
		SN_EMPTY_HANDLE_EVENT

		void prepare(PrepareSpecs ps)
		{
			clock_base::prepare(ps);
			data.prepare(ps);
		}

		~tempo_sync()
		{
			
		}

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(tempo_sync, Tempo);
				p.setParameterValueNames(TempoSyncer::getTempoNames());
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(tempo_sync, Multiplier);
				p.setRange({ 1, 16, 1.0 });
				p.setDefaultValue(1.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(tempo_sync, Enabled);
				p.setRange({ 0.0, 1.0, 1.0 });
				p.setParameterValueNames({ "Off", "On"});
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(tempo_sync, UnsyncedTime);
				p.setRange({ 0.0, 1000.0, 0.1 });
				p.info.textConverter = parameter::pod::Time;
				p.setDefaultValue(200.0);
				data.add(std::move(p));
			}
		}

		void tempoChanged(double newTempo) override
		{
			for (auto& t : data)
			{
				t.bpm = newTempo;
				t.refresh();
			}
		}

		void setTempo(double newTempoIndex)
		{
			for (auto& t : data)
			{
				t.currentTempo = (TempoSyncer::Tempo)jlimit<int>(0, TempoSyncer::numTempos - 1, (int)newTempoIndex);
				t.refresh();
			}
		}

		bool handleModulation(double& max)
		{
			if(data.isMonophonicOrInsideVoiceRendering())
				return data.get().handleModulation(max);

			return false;
		}

		void setMultiplier(double newMultiplier)
		{
			for (auto& t : data)
			{
				t.multiplier = jlimit(1.0, 32.0, newMultiplier);
				t.refresh();
			}
		}

		void setEnabled(double v)
		{
			for (auto& t : data)
			{
				t.enabled = v > 0.5;
				t.refresh();
			}
		}

		void setUnsyncedTime(double v)
		{
			for (auto& t : data)
			{
				t.unsyncedTime = v;
				t.refresh();
			}
		}

		static void tempoChangedStatic(void* obj, double newBpm)
		{
			auto s = static_cast<tempo_sync*>(obj);
			s->tempoChanged(newBpm);
		}

		TempoData getUIData() const override { return data.getFirst(); }

		PolyData<TempoData, NV> data;

		JUCE_DECLARE_WEAK_REFERENCEABLE(tempo_sync);
	};

	template <typename T, int NV> class transport_base : public clock_base
	{
	public:

		SN_EMPTY_CREATE_PARAM;

		transport_base(const Identifier& id):
		  clock_base(id)
		{};

		static constexpr int NumVoices = NV;

		void prepare(PrepareSpecs ps)
		{
			clock_base::prepare(ps);
			polyValue.prepare(ps);
		}

		bool handleModulation(double& v)
		{
			if (polyValue.get() != value)
			{
				v = (double)value;
				polyValue.get() = value;
				return true;
			}

			return false;
		}

	protected:

		PolyData<T, NumVoices> polyValue;

		T value = false;
	};

	/** @node control.transport
	 *  Reports one when the transport starts playing and zero when it stops.
	 *  @callback handleModulation: Sends the transport state only when it differs from the last reported state.
	 *  @tags control, transport, clock
	 *  @see control.ppq
	 *  @see core.clock_ramp
	 */
	template <int NV> class transport : public transport_base<bool, NV>,
									    public polyphonic_base
	{
	public:

		transport():
		  transport_base<bool, NV>(getStaticId()),
		  polyphonic_base(getStaticId(), false)
		{};

        static constexpr int NumVoices = NV;
        
		SN_GET_SELF_AS_OBJECT(transport);
		SN_POLY_NODE_ID("transport");
		
		void onTransportChange(bool isPlaying, double /*ppqPosition*/) override
		{
			this->value = isPlaying;
		}
	};

	/** @node control.ppq
	 *  Reports the normalized position within a musical loop on transport start or resynchronization.
	 *  @param Tempo: Musical division used to calculate the loop length.
	 *  @param Multiplier: Number of divisions in the loop.
	 *  @tags control, transport, ppq, sync
	 *  @see core.clock_ramp
	 *  @hint Use clock_ramp for continuous phase. This node samples the clock at transport events.
	 */
	template <int NV> class ppq : public transport_base<double, NV>,
								  public polyphonic_base
	{
	public:

        static constexpr int NumVoices = NV;
        
		ppq():
		  transport_base<double, NV>(getStaticId()),
		  polyphonic_base(getStaticId(), false)
		{
			loopLengthQuarters = TempoSyncer::getTempoFactor(TempoSyncer::Tempo::Quarter);
		}

		SN_GET_SELF_AS_OBJECT(ppq);
		SN_POLY_NODE_ID("ppq");

		void onTransportChange(bool isPlaying, double ppqPosition) override
		{
			if (isPlaying)
			{
				ppqPos = ppqPosition;
				updateValue();
			}
		}
        
        void onResync(double newPos) override
        {
            ppqPos = newPos;
            updateValue();
        }

		template <int P> void setParameter(double v)
		{
			if (P == 0)
				t = (TempoSyncer::Tempo)(int)v;
			else if (P == 1)
				factor = jlimit(1.0, 64.0, v);
			
			loopLengthQuarters = TempoSyncer::getTempoFactor(t) * factor;

			if (loopLengthQuarters == 0.0)
				loopLengthQuarters = 1.0;

			updateValue();
		}

		SN_FORWARD_PARAMETER_TO_MEMBER(ppq);
		
		void createParameters(ParameterDataList& data)
		{
			{
				parameter::data p("Tempo", { 0.0, 1.0 });
				p.setParameterValueNames(TempoSyncer::getTempoNames());
				p.setParameterCallbackWithIndex<ppq, 0>(this);
				p.setDefaultValue((double)TempoSyncer::getTempoIndex("1/4"));
				data.add(std::move(p));
			}
			{
				parameter::data p("Multiplier", { 1.0, 16.0, 1.0 });
				p.setParameterCallbackWithIndex<ppq, 1>(this);
				p.setDefaultValue(1.0);
				data.add(std::move(p));
			}
		}

		void updateValue()
		{
			this->value = hmath::fmod(ppqPos, loopLengthQuarters) / loopLengthQuarters;
		}

		double ppqPos = 0.0;
		TempoSyncer::Tempo t;
		double factor;

		double loopLengthQuarters;
		
	};

    

	template <int NumValues> struct pack_writer: public data::base,
                                                 public pimpl::no_parameter,
                                                 public pimpl::no_processing
    {
        static Identifier getStaticId() { return Identifier("pack" + String(NumValues) + "_writer"); };
        
		pack_writer():
		  no_processing(getStaticId())
		{};

        SN_GET_SELF_AS_OBJECT(pack_writer);
        
        
        void setExternalData(const ExternalData& ed, int index) override
        {
            data::base::setExternalData(ed, index);
            
            if(auto sp = dynamic_cast<SliderPackData*>(this->externalData.obj))
            {
                sp->setNumSliders(NumValues);
            }
        }
        
        template <int P> void setParameter(double v)
        {
            if(auto sp = dynamic_cast<SliderPackData*>(this->externalData.obj))
            {
                DataReadLock sl(this);
                sp->setValue(P, v, sendNotificationAsync, false);
            }
        }
        
        template <int P> parameter::data createParameter()
        {
            parameter::data p("Value" + String(P+1), { 0.0, 1.0 });
            registerCallback<P>(p);
            return p;
        }
        
        void createParameters(ParameterDataList& data)
        {
#define ADD_PARAMETER(X) if (NumValues > X) data.add(createParameter<X>());
            ADD_PARAMETER(0); ADD_PARAMETER(1); ADD_PARAMETER(2); ADD_PARAMETER(3);
            ADD_PARAMETER(4); ADD_PARAMETER(5); ADD_PARAMETER(6); ADD_PARAMETER(7);
            ADD_PARAMETER(0+8); ADD_PARAMETER(1+8); ADD_PARAMETER(2+8); ADD_PARAMETER(3+8);
            ADD_PARAMETER(4+8); ADD_PARAMETER(5+8); ADD_PARAMETER(6+8); ADD_PARAMETER(7+8);
#undef ADD_PARAMETER
        }
        
        SN_FORWARD_PARAMETER_TO_MEMBER(pack_writer<NumValues>);
    };

	/** @node control.pack2_writer
	 *  Writes two normalized parameter values into a shared slider pack.
	 *  @param Value1: Value for the first slider.
	 *  @param Value2: Value for the second slider.
	 *  @callback setExternalData: Resizes the attached pack to two sliders.
	 *  @tags control, sliderpack, writer
	 *  @see control.cable_pack
	 */
	using pack2_writer = pack_writer<2>;

	/** @node control.pack3_writer
	 *  Writes three normalized parameter values into a shared slider pack.
	 *  @param Value1: Value for the first slider.
	 *  @param Value2: Value for the second slider.
	 *  @param Value3: Value for the third slider.
	 *  @callback setExternalData: Resizes the attached pack to three sliders.
	 *  @tags control, sliderpack, writer
	 *  @see control.cable_pack
	 */
	using pack3_writer = pack_writer<3>;

	/** @node control.pack4_writer
	 *  Writes four normalized parameter values into a shared slider pack.
	 *  @param Value1: Value for the first slider.
	 *  @param Value2: Value for the second slider.
	 *  @param Value3: Value for the third slider.
	 *  @param Value4: Value for the fourth slider.
	 *  @callback setExternalData: Resizes the attached pack to four sliders.
	 *  @tags control, sliderpack, writer
	 *  @see control.cable_pack
	 */
	using pack4_writer = pack_writer<4>;

	/** @node control.pack5_writer
	 *  Writes five normalized parameter values into a shared slider pack.
	 *  @param Value1: Value for the first slider.
	 *  @param Value2: Value for the second slider.
	 *  @param Value3: Value for the third slider.
	 *  @param Value4: Value for the fourth slider.
	 *  @param Value5: Value for the fifth slider.
	 *  @callback setExternalData: Resizes the attached pack to five sliders.
	 *  @tags control, sliderpack, writer
	 *  @see control.cable_pack
	 */
	using pack5_writer = pack_writer<5>;

	/** @node control.pack6_writer
	 *  Writes six normalized parameter values into a shared slider pack.
	 *  @param Value1: Value for the first slider.
	 *  @param Value2: Value for the second slider.
	 *  @param Value3: Value for the third slider.
	 *  @param Value4: Value for the fourth slider.
	 *  @param Value5: Value for the fifth slider.
	 *  @param Value6: Value for the sixth slider.
	 *  @callback setExternalData: Resizes the attached pack to six sliders.
	 *  @tags control, sliderpack, writer
	 *  @see control.cable_pack
	 */
	using pack6_writer = pack_writer<6>;

	/** @node control.pack7_writer
	 *  Writes seven normalized parameter values into a shared slider pack.
	 *  @param Value1: Value for the first slider.
	 *  @param Value2: Value for the second slider.
	 *  @param Value3: Value for the third slider.
	 *  @param Value4: Value for the fourth slider.
	 *  @param Value5: Value for the fifth slider.
	 *  @param Value6: Value for the sixth slider.
	 *  @param Value7: Value for the seventh slider.
	 *  @callback setExternalData: Resizes the attached pack to seven sliders.
	 *  @tags control, sliderpack, writer
	 *  @see control.cable_pack
	 */
	using pack7_writer = pack_writer<7>;

	/** @node control.pack8_writer
	 *  Writes eight normalized parameter values into a shared slider pack.
	 *  @param Value1: Value for the first slider.
	 *  @param Value2: Value for the second slider.
	 *  @param Value3: Value for the third slider.
	 *  @param Value4: Value for the fourth slider.
	 *  @param Value5: Value for the fifth slider.
	 *  @param Value6: Value for the sixth slider.
	 *  @param Value7: Value for the seventh slider.
	 *  @param Value8: Value for the eighth slider.
	 *  @callback setExternalData: Resizes the attached pack to eight sliders.
	 *  @tags control, sliderpack, writer
	 *  @see control.cable_pack
	 */
	using pack8_writer = pack_writer<8>;


	/** @node control.pack_resizer
	 *  Changes the number of sliders in the attached slider pack.
	 *  @param NumSliders: Requested size, rounded and limited to between 1 and 128 sliders.
	 *  @tags control, sliderpack, resize
	 *  @see control.sliderbank
	 *  @warning A request for zero still leaves one slider. Resizing affects every user of the same pack.
	 */
	struct pack_resizer: public data::base,
                         public pimpl::no_parameter,
                         public pimpl::no_processing
                         
    {
        SN_NODE_ID("pack_resizer");
        SN_GET_SELF_AS_OBJECT(pack_resizer);
        
        
		pack_resizer():
		  no_processing(getStaticId())
		{};

        template <int P> void setParameter(double v)
        {
            if(auto sp = dynamic_cast<SliderPackData*>(this->externalData.obj))
            {
                DataWriteLock sl(this);
                
                auto newNumSliders = jlimit<int>(1, 128, roundToInt(v));
                
                sp->setNumSliders(roundToInt(newNumSliders));
            }
        }
        
        void createParameters(ParameterDataList& data)
        {
            {
                parameter::data p("NumSliders", { 0.0, 128.0, 1.0 });
                p.callback = parameter::inner<pack_resizer, 0>(*this);
                data.add(std::move(p));
            }
        }
        
        SN_FORWARD_PARAMETER_TO_MEMBER(pack_resizer);
        
        float something = 90.0f;
    };


	/** @node control.resetter
	 *  Retriggers a gate by sending zero immediately followed by one.
	 *  @param Value: Any write triggers the pair of messages, regardless of the incoming number.
	 *  @tags control, trigger, reset, gate
	 *  @see control.bang
	 *  @warning The output ends high. This is not a pulse that returns to zero.
	 */
	template <typename ParameterClass> struct resetter : public mothernode,
														 public pimpl::no_processing,
														 public pimpl::parameter_node_base<ParameterClass>
	{
		SN_NODE_ID("resetter");
		SN_GET_SELF_AS_OBJECT(resetter);
		SN_PARAMETER_NOSIGNAL_CONSTRUCTOR(resetter, ParameterClass);

		template <int P> void setParameter(double v)
		{
			flashCounter++;
			this->getParameter().call(0.0);
			this->getParameter().call(1.0);
		}

		void createParameters(ParameterDataList& data)
		{
			{
				parameter::data p("Value", { 0.0, 1.0 });
				registerCallback<0>(p);
				data.add(std::move(p));
			}
		}

		int flashCounter = 0;

		SN_FORWARD_PARAMETER_TO_MEMBER(resetter);

		JUCE_DECLARE_WEAK_REFERENCEABLE(resetter);
	};

	struct MidiCCHelpers
	{
		enum class SpecialControllers
		{
			ModWheel = 1,
			BreathControl = 2,
			Volume = 7,
			Expression = 11,
			Sustain = 64,
			Aftertouch = HiseEvent::AfterTouchCCNumber,
			Pitchbend = HiseEvent::PitchWheelCCNumber,
			Stroke = 130,
			Release = 131
		};

		static bool isMPEProperty(int zeroBasedNumber)
		{
			return zeroBasedNumber == (int)SpecialControllers::Aftertouch ||
				   zeroBasedNumber == (int)SpecialControllers::Stroke ||
				   zeroBasedNumber == (int)SpecialControllers::Pitchbend ||
				   zeroBasedNumber == (int)SpecialControllers::Release;
		}

		static HiseEvent::Type getTypeForNumber(int midiNumber)
		{
			switch (midiNumber)
			{
			case (int)SpecialControllers::Pitchbend:
				return HiseEvent::Type::PitchBend;
			case (int)SpecialControllers::Aftertouch:
				return HiseEvent::Type::Aftertouch;
			case (int)SpecialControllers::Stroke:
				return HiseEvent::Type::NoteOn;
			case (int)SpecialControllers::Release:
				return HiseEvent::Type::NoteOff;
			default:
				return HiseEvent::Type::Controller;
			}
		}

		static StringArray createMidiCCNames()
		{
			StringArray sa;

			for (int i = 0; i < 132; i++)
				sa.add(String("CC " + String(i)));

			sa.set((int)SpecialControllers::ModWheel, "Modwheel");
			sa.set((int)SpecialControllers::BreathControl, "Breath Control");
			sa.set((int)SpecialControllers::Expression, "Expression");
			sa.set((int)SpecialControllers::Sustain, "Sustain");
			sa.set((int)SpecialControllers::Volume, "Volume");
			sa.set((int)SpecialControllers::Aftertouch, "Aftertouch");
			sa.set((int)SpecialControllers::Pitchbend, "Pitchbend");
			sa.set((int)SpecialControllers::Stroke, "Stroke");
			sa.set((int)SpecialControllers::Release, "Release");

			return sa;
		}
	};

	/** @node control.midi_cc
	 *  Forwards a selected MIDI controller or special event as a normalized value.
	 *  @param CCNumber: Selects a controller, pitch bend, aftertouch or note velocity event.
	 *  @param EnableMPE: Stored setting. The current event handler does not use it to filter channels.
	 *  @param DefaultValue: Setting this parameter immediately sends the value to the connected target.
	 *  @callback handleHiseEvent: Filters events by type and controller number before scaling the selected data.
	 *  @tags control, midi, cc, pitch bend
	 *  @see control.midi
	 */
	template <typename ParameterClass> struct midi_cc :
		public mothernode,
		public pimpl::no_processing,
		public pimpl::parameter_node_base<ParameterClass>
	{
		enum Parameters
		{
			CCNumber,
			EnableMPE,
			DefaultValue,
		};

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(CCNumber, midi_cc);
			DEF_PARAMETER(EnableMPE, midi_cc);
			DEF_PARAMETER(DefaultValue, midi_cc);
		}
		SN_PARAMETER_MEMBER_FUNCTION;

		SN_NODE_ID("midi_cc");
		SN_GET_SELF_AS_OBJECT(midi_cc);
		SN_PARAMETER_NOSIGNAL_CONSTRUCTOR(midi_cc, ParameterClass);

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(midi_cc, CCNumber);
				auto sa = MidiCCHelpers::createMidiCCNames();
				p.setParameterValueNames(sa);
                p.setDefaultValue(1.0);
				data.add(std::move(p));
			}

			{
				DEFINE_PARAMETERDATA(midi_cc, EnableMPE);
				p.setParameterValueNames({ "On", "Off" });
				data.add(std::move(p));
			}

			{
				DEFINE_PARAMETERDATA(midi_cc, DefaultValue);
				data.add(std::move(p));
			}
		}

		SN_EMPTY_PREPARE;

		void handleHiseEvent(HiseEvent& e)
		{
			auto thisType = e.getType();

			if (thisType == HiseEvent::Type::Controller && e.getControllerNumber() != midiNumber)
				return;

			if (thisType == expectedType)
			{
				double v = 0.0;

				switch (thisType)
				{
				case HiseEvent::Type::PitchBend:
					v = (double)e.getPitchWheelValue() / (8192.0 * 2.0);
					break;
				case HiseEvent::Type::Aftertouch:
					v = (double)e.getNoteNumber() / 127.0;
					break;
				case HiseEvent::Type::Controller:
					v = (double)e.getControllerValue() / 127.0;
					break;
				case HiseEvent::Type::NoteOn:
					v = (double)e.getVelocity() / 127.0;
					break;
				case HiseEvent::Type::NoteOff:
					v = (double)e.getVelocity() / 127.0;
					break;
                default:
                    break;
				}

				if (this->getParameter().isConnected())
					this->getParameter().call(v);
			}
		}

		void setCCNumber(double v)
		{
			midiNumber = roundToInt(v);
			expectedType = MidiCCHelpers::getTypeForNumber(midiNumber);
		}

		void setEnableMPE(double shouldBeEnabled)
		{
			enableMpe = shouldBeEnabled;
		}

		void setDefaultValue(double newDefaultValue)
		{
			defaultValue = newDefaultValue;

			if (this->getParameter().isConnected())
				this->getParameter().call(defaultValue);
		}

		double defaultValue = 1.0;

		bool isInPolyphonicContext = false;
		bool enableMpe = false;
		int midiNumber = 1;
		HiseEvent::Type expectedType = HiseEvent::Type::Controller;

		JUCE_DECLARE_WEAK_REFERENCEABLE(midi_cc);
	};

	/** @node control.cable_expr
	 *  Evaluates a SNEX expression on a control value and forwards the unscaled result.
	 *  @param Value: Raw input passed to the expression.
	 *  @property Code: Expression to evaluate on each input update.
	 *  @property Debug: Enables logging of calculated values for inspection.
	 *  @tags control, expression, snex
	 *  @see math.expr
	 *  @hint Use math.expr to evaluate an expression on every audio sample instead.
	 */
	template <typename ExpressionClass, typename ParameterClass> struct cable_expr : public mothernode,
																					 public pimpl::parameter_node_base<ParameterClass>,
																					 public pimpl::no_mod_normalisation,
																					 public pimpl::no_processing
	{
		

		SN_NODE_ID("cable_expr");
		SN_GET_SELF_AS_OBJECT(cable_expr);

		SN_ADD_SET_VALUE(cable_expr);
		
		cable_expr() : 
			pimpl::parameter_node_base<ParameterClass>(getStaticId()),
			no_processing(getStaticId()),
			no_mod_normalisation(getStaticId(), { "Value" })
		{};

		SN_DEFAULT_INIT(ExpressionClass);

		void setValue(double input)
		{
			auto v = obj.op(input);

			if (this->getParameter().isConnected())
				this->getParameter().call(v);
		}

		ExpressionClass obj;
		double lastValue = 0.0;
	};

	/** @node control.voice_bang
	 *  Sends a stored control value to each newly started voice.
	 *  @param Value: Value to send on the next note-on. Updating it alone does not trigger the output.
	 *  @callback prepare: Rejects a monophonic context because the target requires an active voice.
	 *  @callback handleHiseEvent: Sends the stored value on note-on, not on note-off.
	 *  @tags control, trigger, polyphony, midi
	 *  @see control.bang
	 */
	template <typename ParameterClass> struct voice_bang : public mothernode,
														   public pimpl::parameter_node_base<ParameterClass>,
														   public pimpl::no_processing
	{
		SN_NODE_ID("voice_bang");
		SN_GET_SELF_AS_OBJECT(voice_bang);

		SN_ADD_SET_VALUE(voice_bang);

		voice_bang() :
			no_processing(getStaticId()),
			pimpl::parameter_node_base<ParameterClass>(getStaticId())
		{};

		void prepare(PrepareSpecs ps)
		{
			if (ps.voiceIndex == nullptr || !ps.voiceIndex->isEnabled())
			{
				ps.reportError(Error::IllegalMonophony, 0, 0);
				return;
			}
		}

		void handleHiseEvent(HiseEvent& e)
		{
			if (e.isNoteOn())
			{
				if (this->getParameter().isConnected())
					this->getParameter().call(value);
			}
		}

		void setValue(double input)
		{
			value = input;
		}

		double value = 0.0;
	};

	

	/** @node control.normaliser
	 *  Treats the incoming number as a normalized value so the target can apply its own range.
	 *  @param Value: Number to forward unchanged, normally between zero and one.
	 *  @tags control, scaling, normalized
	 *  @see control.unscaler
	 *  @see control.minmax2norm
	 *  @warning This does not divide by a maximum. Use minmax2norm to map a physical range to zero through one.
	 */
	template <typename ParameterClass> struct normaliser : public mothernode,
														   public pimpl::parameter_node_base<ParameterClass>,
														   public pimpl::no_processing
	{


		SN_NODE_ID("normaliser");
		SN_GET_SELF_AS_OBJECT(normaliser);

		SN_ADD_SET_VALUE(normaliser);

		normaliser() :
			no_processing(getStaticId()),
			pimpl::parameter_node_base<ParameterClass>(getStaticId())
		{};

		void setValue(double input)
		{
			if (this->getParameter().isConnected())
				this->getParameter().call(input);
		}
	};

	/** @node control.unscaler
	 *  Forwards a raw number without mapping it through the target parameter range.
	 *  @param Value: Number in the target's units, such as a frequency in Hz.
	 *  @tags control, scaling, raw
	 *  @see control.normaliser
	 *  @see control.converter
	 */
	template <typename ParameterClass> struct unscaler : public mothernode,
														   public pimpl::parameter_node_base<ParameterClass>,
														   public pimpl::no_processing,
												           public pimpl::no_mod_normalisation	
	{
		SN_NODE_ID("unscaler");
		SN_GET_SELF_AS_OBJECT(unscaler);

		SN_ADD_SET_VALUE(unscaler);

		unscaler() :
			pimpl::parameter_node_base<ParameterClass>(getStaticId()),
			pimpl::no_processing(getStaticId()),
		    pimpl::no_mod_normalisation(getStaticId(), { "Value" }) 
		{};

		static constexpr bool isNormalisedModulation() { return false; }

		void setValue(double input)
		{
			if (this->getParameter().isConnected())
				this->getParameter().call(input);
		}
	};

	/** @node control.locked_mod
	 *  Exposes a normalized modulation output on the immediately enclosing locked container.
	 *  @param Value: Normalized value sent to targets connected to the container output.
	 *  @tags control, container, modulation
	 *  @see control.locked_mod_unscaled
	 *  @see routing.public_mod
	 */
	template <typename ParameterClass> struct locked_mod: public mothernode,
					   public pimpl::parameter_node_base<ParameterClass>,
					   public pimpl::no_processing
	{
		SN_NODE_ID("locked_mod");
		SN_GET_SELF_AS_OBJECT(locked_mod);
		SN_ADD_SET_VALUE(locked_mod);

		locked_mod() :
			pimpl::parameter_node_base<ParameterClass>(getStaticId()),
			pimpl::no_processing(getStaticId())
		{};

		void setValue(double input)
		{
			if (this->getParameter().isConnected())
				this->getParameter().call(input);
		}
	};

	/** @node control.locked_mod_unscaled
	 *  Exposes a raw modulation output on the immediately enclosing locked container.
	 *  @param Value: Number to pass through in the destination's units without range scaling.
	 *  @tags control, container, unscaled
	 *  @see control.locked_mod
	 */
	template <typename ParameterClass> struct locked_mod_unscaled: public mothernode,
					   public pimpl::parameter_node_base<ParameterClass>,
					   public pimpl::no_processing,
					   public pimpl::no_mod_normalisation	
	{
		SN_NODE_ID("locked_mod_unscaled");
		SN_GET_SELF_AS_OBJECT(locked_mod_unscaled);
		SN_ADD_SET_VALUE(locked_mod_unscaled);

		locked_mod_unscaled() :
			pimpl::parameter_node_base<ParameterClass>(getStaticId()),
			pimpl::no_processing(getStaticId()),
		    pimpl::no_mod_normalisation(getStaticId(), { "Value" }) 
		{};

		static constexpr bool isNormalisedModulation() { return false; }

		void setValue(double input)
		{
			if (this->getParameter().isConnected())
				this->getParameter().call(input);
		}
	};

	/** @node control.converter
	 *  Converts a control value between units and forwards the result without further scaling.
	 *  @param Value: Number in the input units of the selected conversion.
	 *  @property Mode: Selects both the input and output units, for example milliseconds to samples.
	 *  @tags control, conversion, units
	 *  @see control.minmax
	 *  @hint Use Ms2Samples between a millisecond control and a delay measured in samples.
	 */
	template <typename ParameterClass, typename ConverterClass>
        struct converter : public mothernode,
						   public pimpl::templated_mode,
						   public pimpl::no_mod_normalisation,
                           public pimpl::parameter_node_base<ParameterClass>,
                           public pimpl::no_processing
    {
        SN_NODE_ID("converter");
        SN_GET_SELF_AS_OBJECT(converter);

        SN_DEFAULT_INIT(ConverterClass);
        
        SN_ADD_SET_VALUE(converter);

		converter() :
			pimpl::templated_mode(getStaticId(), "conversion_logic"),
			pimpl::no_mod_normalisation(getStaticId(), { "Value" }),
			pimpl::no_processing(getStaticId()),
			pimpl::parameter_node_base<ParameterClass>(getStaticId())
		{};

		static constexpr bool usesPrepareSpecs()
		{
			return prototypes::check::prepare<ConverterClass>::value;
		}

		void prepare(PrepareSpecs ps)
		{
			if constexpr (usesPrepareSpecs())
				this->obj.prepare(ps);

			if(lastInput.first)
			{
				setValue(lastInput.second);
			}
		}

        void setValue(double input)
        {
			if constexpr (usesPrepareSpecs())
				lastInput = { true, input };

            auto v = obj.getValue(input);

            if (this->getParameter().isConnected())
                this->getParameter().call(v);
        }

        ConverterClass obj;
		std::pair<bool, double> lastInput = { false, 0.0 };
    };

	/** @node control.random
	 *  Generates a new random value between zero and one on each input update.
	 *  @param Value: Triggers a draw. The number itself does not affect the distribution.
	 *  @tags control, random, trigger
	 *  @see control.timer
	 *  @see control.voice_bang
	 */
	template <typename ParameterClass> struct random : public mothernode,
                           public pimpl::parameter_node_base<ParameterClass>,
                           public pimpl::no_processing
    {
        SN_NODE_ID("random");
        SN_GET_SELF_AS_OBJECT(random);

        SN_ADD_SET_VALUE(random);

		random() :
			pimpl::parameter_node_base<ParameterClass>(getStaticId()),
			pimpl::no_processing(getStaticId())
		{};

        void setValue(double)
        {
            if (this->getParameter().isConnected())
                this->getParameter().call(r.nextDouble());
        }

		Random r;
    };

	/** @node control.cable_table
	 *  Shapes a control value with a linearly interpolated lookup table.
	 *  @param Value: Normalized position along the table's horizontal axis.
	 *  @callback setExternalData: Evaluates the newly attached table at the last stored position.
	 *  @tags control, lookup, curve, table
	 *  @see control.cable_pack
	 *  @see math.table
	 */
	template <typename ParameterClass> struct cable_table : public scriptnode::data::base,
															public pimpl::parameter_node_base<ParameterClass>,
															public pimpl::no_processing
	{
		SN_NODE_ID("cable_table");
		SN_GET_SELF_AS_OBJECT(cable_table);

		SN_ADD_SET_VALUE(cable_table);
		SN_PARAMETER_NOSIGNAL_CONSTRUCTOR(cable_table, ParameterClass);

		void setExternalData(const ExternalData& d, int index) override
		{
			base::setExternalData(d, index);
			this->externalData.referBlockTo(tableData, 0);

			setValue(lastValue);
		}

		void setValue(double input)
		{
			if (!tableData.isEmpty())
			{
				lastValue = input;
				InterpolatorType ip(input);
				auto tv = tableData[ip];

				if(this->getParameter().isConnected())
					this->getParameter().call(tv);

				this->externalData.setDisplayedValue(input);
			}
		}

		using TableClampType = index::clamped<SAMPLE_LOOKUP_TABLE_SIZE>;
		using InterpolatorType = index::lerp<index::normalised<double, TableClampType>>;

		block tableData;
		double lastValue = 0.0;
	};

	/** @node control.clone_pack
	 *  Sends each clone the corresponding slider value times a common multiplier.
	 *  @param NumClones: Number of clones to address, limited by the available sliders.
	 *  @param Value: Common multiplier. One sends each slider value unchanged.
	 *  @callback setExternalData: Applies the current multiplier to the new pack and listens for slider edits.
	 *  @tags control, clones, sliderpack
	 *  @see control.clone_cable
	 *  @see control.sliderbank
	 */
	template <typename ParameterType> struct clone_pack: public data::base,
														 public control::pimpl::no_processing,
                                                         public wrap::clone_manager::Listener,
														 public pimpl::parameter_node_base<ParameterType>,
														 public hise::ComplexDataUIUpdaterBase::EventListener
	{
		SN_GET_SELF_AS_OBJECT(clone_pack);
		SN_NODE_ID("clone_pack");
		
		enum class Parameters
		{
			NumClones,
			Value,
		};

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(NumClones, clone_pack);
			DEF_PARAMETER(Value, clone_pack);
		};
		SN_PARAMETER_MEMBER_FUNCTION;

		
        clone_pack() : 
			pimpl::no_processing(getStaticId()),
			pimpl::parameter_node_base<ParameterType>(getStaticId())
		{
			cppgen::CustomNodeProperties::setPropertyForObject(*this, PropertyIds::IsCloneCableNode);
            this->getParameter().setParentNumClonesListener(this);
		};

		void onComplexDataEvent(hise::ComplexDataUIUpdaterBase::EventType t, var data) override
		{
			if (t == ComplexDataUIUpdaterBase::EventType::ContentChange)
			{
				auto changedIndex = (int)data;

				if(isPositiveAndBelow(changedIndex, numClones))
				{
					if (auto sp = dynamic_cast<SliderPackData*>(this->externalData.obj))
					{
						auto v = sp->getValue(changedIndex) * lastValue;
						this->p.callEachClone(changedIndex, v, false);
					}
				}
			}
		}

		void setExternalData(const snex::ExternalData& d, int index) override
		{
			if (auto existing = this->externalData.obj)
				existing->getUpdater().removeEventListener(this);

			base::setExternalData(d, index);

			if (auto existing = this->externalData.obj)
				existing->getUpdater().addEventListener(this);
			
			this->externalData.referBlockTo(sliderData, 0);

			setValue(lastValue);
		}

		void setValue(double newValue)
		{
			lastValue = newValue;
			auto numToIterate = jmin(sliderData.size(), numClones);

			for (int i = 0; i < numToIterate; i++)
			{
				auto valueToSend = sliderData[i] * lastValue;
				this->getParameter().callEachClone(i, valueToSend, false);
			}
		}

        void numClonesChanged(int newSize) override
        {
            setNumClones(newSize);
        }
        
		void setNumClones(double newNumClones)
		{
			if (numClones != newNumClones)
			{
				int oldNumClones = numClones;

				numClones = jlimit(1, 128, (int)newNumClones);
				auto numToIterate = jmin(numClones, sliderData.size());

				for(int i = oldNumClones; i < numToIterate; i++)
				{
					auto v = sliderData[i] * lastValue;
					this->p.callEachClone(i, v, false);
				}
			}
		}

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(clone_pack, NumClones);
				p.setRange({ 1.0, 16.0, 1.0 });
				p.setDefaultValue(1.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(clone_pack, Value);
				p.setRange({ 0.0, 1.0 });
				p.setDefaultValue(1.0);
				data.add(std::move(p));
			}
		}

		double lastValue = 0.0;
		block sliderData;
		int numClones = 1;
	};
		

	/** @node control.clone_cable
	 *  Calculates a separate control value for each clone using its position in the group.
	 *  @param NumClones: Number of clones used to calculate the distribution.
	 *  @param Value: Main input to the selected distribution algorithm.
	 *  @param Gamma: Secondary shaping control whose effect depends on the selected mode.
	 *  @property Mode: Algorithm for distributing values across clone indices.
	 *  @tags control, clones, distribution
	 *  @see control.clone_forward
	 *  @see control.clone_pack
	 */
	template <typename ParameterType, typename LogicType>
		struct clone_cable : public control::pimpl::no_processing,
							 public pimpl::parameter_node_base<ParameterType>,
							 public mothernode,
							 public wrap::clone_manager::Listener,
							 public control::pimpl::templated_mode								
	{
		SN_GET_SELF_AS_OBJECT(clone_cable);
		SN_NODE_ID("clone_cable");

		clone_cable():
            control::pimpl::parameter_node_base<ParameterType>(getStaticId()),
			control::pimpl::no_processing(getStaticId()),
            control::pimpl::templated_mode(getStaticId(), "duplilogic")
		{
			cppgen::CustomNodeProperties::setPropertyForObject(*this, PropertyIds::IsCloneCableNode);
			cppgen::CustomNodeProperties::addNodeIdManually(getStaticId(), PropertyIds::IsProcessingHiseEvent);

			this->getParameter().setParentNumClonesListener(this);
		};

		enum class Parameters
		{
			NumClones,
			Value,
			Gamma,
		};

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(NumClones, clone_cable);
			DEF_PARAMETER(Value, clone_cable);
			DEF_PARAMETER(Gamma, clone_cable);
		};
		SN_PARAMETER_MEMBER_FUNCTION;

		void initialise(ObjectWithValueTree* n)
		{
			if constexpr (prototypes::check::initialise<LogicType>::value)
				obj.initialise(n);
		}

		static constexpr bool isProcessingHiseEvent() 
		{ 
			return (bool)prototypes::check::isProcessingHiseEvent<LogicType>::value; 
		}

		void setValue(double v)
		{
 			lastValue = v;
			sendValue();
		}

		void numClonesChanged(int newNumClones) override
		{
			if(shouldUpdateClones())
				setNumClones(newNumClones);
		}

		bool shouldUpdateClones() const
		{
			return obj.shouldUpdateNumClones();
		}

		void handleHiseEvent(HiseEvent& e)
		{
			if constexpr (isProcessingHiseEvent())
			{
				double v = lastValue;

				if (obj.getMidiValue(e, v))
					setValue(v);
			}
		}

		void setGamma(double gamma)
		{
			lastGamma = jlimit(0.0, 1.0, gamma);
			sendValue();
		}

		void setNumClones(double newNumClones)
		{
			if (numClones != newNumClones)
			{
				numClones = jlimit(1, 128, (int)newNumClones);
				sendValue();
			}
		}

		void sendValue()
		{
			for (int i = 0; i < numClones; i++)
			{
				auto valueToSend = obj.getValue(i, numClones, lastValue, lastGamma);
				this->getParameter().callEachClone(i, valueToSend, !obj.shouldUpdateNumClones());
			}
		}

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(clone_cable, NumClones);
				p.setRange({ 1.0, 16.0, 1.0 });
				p.setDefaultValue(1.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(clone_cable, Value);
				p.setRange({ 0.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(clone_cable, Gamma);
				p.setRange({ 0.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
		}

		double lastValue = 0.0;
		double lastGamma = 0.0;
		int numClones;
		LogicType obj;

		JUCE_DECLARE_WEAK_REFERENCEABLE(clone_cable);
	};

	/** @node control.clone_forward
	 *  Sends the same unscaled control value to every addressed clone.
	 *  @param NumClones: Number of clone targets to update.
	 *  @param Value: Raw number to forward in the target's units.
	 *  @tags control, clones, unscaled
	 *  @see control.clone_cable
	 *  @see control.clone_pack
	 */
	template <typename ParameterType>
		struct clone_forward : public control::pimpl::no_processing,
							   public pimpl::parameter_node_base<ParameterType>,
							   public mothernode,
							   public wrap::clone_manager::Listener
	{
		SN_GET_SELF_AS_OBJECT(clone_forward);
		SN_NODE_ID("clone_forward");

		static constexpr bool isNormalisedModulation() { return false; }
		static constexpr bool isProcessingHiseEvent()  { return false; }
		static constexpr bool isPolyphonic()  { return false; }

		clone_forward():
            control::pimpl::parameter_node_base<ParameterType>(getStaticId()),
			control::pimpl::no_processing(getStaticId())
		{
			cppgen::CustomNodeProperties::setPropertyForObject(*this, PropertyIds::IsCloneCableNode);

			cppgen::CustomNodeProperties::setPropertyForObject(*this, PropertyIds::UseUnnormalisedModulation);
			cppgen::CustomNodeProperties::addUnscaledParameter(getStaticId(), "Value");

			this->getParameter().setParentNumClonesListener(this);
			this->getParameter().isNormalised = isNormalisedModulation();
		};

		enum class Parameters
		{
			NumClones,
			Value
		};

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(NumClones, clone_forward);
			DEF_PARAMETER(Value, clone_forward);
		};
		SN_PARAMETER_MEMBER_FUNCTION;

		SN_EMPTY_INITIALISE;
		SN_EMPTY_HANDLE_EVENT;
		
		void setValue(double v)
		{
 			lastValue = v;
			sendValue();
		}

		void numClonesChanged(int newNumClones) override
		{
			setNumClones(newNumClones);
		}

		bool shouldUpdateClones() const
		{
			return true;
		}
		
		void setNumClones(double newNumClones)
		{
			if (numClones != newNumClones)
			{
				numClones = jlimit(1, 128, (int)newNumClones);
				sendValue();
			}
		}

		void sendValue()
		{
			for (int i = 0; i < numClones; i++)
			{
				this->getParameter().callEachClone(i, lastValue, false);
			}
		}

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(clone_cable, NumClones);
				p.setRange({ 1.0, 16.0, 1.0 });
				p.setDefaultValue(1.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(clone_cable, Value);
				p.setRange({ 0.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
		}

		double lastValue = 0.0;
		int numClones;
		
		JUCE_DECLARE_WEAK_REFERENCEABLE(clone_forward);
	};

	template <typename ParameterClass> 
	struct branch_base: public mothernode,
						public pimpl::parameter_node_base<ParameterClass>,
						public pimpl::no_processing
	{
		branch_base(const Identifier& id):
		  mothernode(),
		  pimpl::parameter_node_base<ParameterClass>(id),
		  no_processing(id)
		{}
		virtual ~branch_base() = default;

		virtual int getUIIndex() const = 0;

		JUCE_DECLARE_WEAK_REFERENCEABLE(branch_base);
	};

	/** @node control.branch_cable
	 *  Routes one control value to a single selected output slot.
	 *  @param Index: Zero-based output index. Changing it sends the stored value to the new destination.
	 *  @param Value: Value sent only to the selected output.
	 *  @property NumParameters: Number of output slots that Index can address.
	 *  @tags control, switch, routing
	 *  @see control.xfader
	 *  @see control.input_toggle
	 *  @warning Switching outputs does not reset the previous target. An invalid index sends nothing.
	 */
	template <int NV, typename ParameterClass>
	struct branch_cable : public branch_base<ParameterClass>,
					public polyphonic_base
	{
		SN_NODE_ID("branch_cable");
		SN_GET_SELF_AS_OBJECT(branch_cable);

		branch_cable():
		  branch_base<ParameterClass>(getStaticId()),
		  polyphonic_base(getStaticId(), false)
		{}

		enum class Parameters
		{
			Index,
			Value
		};

		void initialise(ObjectWithValueTree* n) override
		{
			this->getParameter().initialise(n);
		}

		int getUIIndex() const override { return state.getFirst().index; }

		void setValue(double newValue)
		{
			int index = -1;

			for(auto& s: state)
			{
				index = s.index;
				s.value = newValue;
			}

			if(isPositiveAndBelow(index, this->getParameter().getNumParameters()))
			{
				this->getParameter().callWithRuntimeIndex(index, newValue);
			}
		}

		void setIndex(double newIndex)
		{
			auto ni = roundToInt(newIndex);

			double valueToSend = 0.0;

			for(auto& s: state)
			{
				s.index = ni;
				valueToSend = s.value;
			}

			setValue(valueToSend);
		}

		void prepare(PrepareSpecs ps)
		{
			state.prepare(ps);
		}

		template <int P> void setParameter(double v)
		{
			if constexpr (P == 0)
				setIndex(v);
			if constexpr (P == 1)
				setValue(v);
		}

		SN_FORWARD_PARAMETER_TO_MEMBER(branch_cable);

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(branch_cable, Value);
				p.setRange({ 0.0, 1.0 });
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(branch_cable, Index);
				p.setRange({ 0.0, 7.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
		}

		struct Data
		{
			double value = 0.0;
			int index = 0;
		};

		PolyData<Data, NV> state;
	};

	/** @node control.xfader
	 *  Distributes fade coefficients across multiple outputs based on a single crossfade position
	 *  and a selectable fade curve.
	 *  @param Value: Crossfade position.
	 *
	 *  Move from zero to one to travel from the first output to the last in a sequential fade.
	 *  @property NumParameters: Number of output slots.
	 *  @property Mode: Fade curve
	 *  @tags control, crossfade, modulation
	 *  @warning Harmonics mode can produce values above 1.0 for higher output indices.
	 *  @hint Connect the outputs to gain controls. The node distributes coefficients, not audio.
	 */
	template <typename ParameterClass, typename FaderClass> struct xfader: public pimpl::parameter_node_base<ParameterClass>,
																		   public control::pimpl::templated_mode,
																		   public pimpl::no_processing
	{
		SN_NODE_ID("xfader");
		SN_GET_SELF_AS_OBJECT(xfader);
		SN_TEMPLATED_MODE_PARAMETER_NOSIGNAL_CONSTRUCTOR(xfader, ParameterClass, "faders");

		SN_ADD_SET_VALUE(xfader);

		void initialise(ObjectWithValueTree* n) override
		{
			this->p.initialise(n);
			fader.initialise(n);
		}

		void setValue(double v)
		{
			lastValue.setModValueIfChanged(v);

			using FaderType = faders::switcher;

			callFadeValue<0>(v);
			callFadeValue<1>(v);
			callFadeValue<2>(v);
			callFadeValue<3>(v);
			callFadeValue<4>(v);
			callFadeValue<5>(v);
			callFadeValue<6>(v);
			callFadeValue<7>(v);
			callFadeValue<8>(v);
		}

		template <int P> void callFadeValue(double v)
		{
			if constexpr (ParameterClass::isStaticList())
			{
				if constexpr (P < ParameterClass::getNumParameters())
					this->p.template call<P>(fader.template getFadeValue<P>(this->p.getNumParameters(), v));
			}
			else
			{
				if (P < this->p.getNumParameters())
					this->p.template call<P>(fader.template getFadeValue<P>(this->p.getNumParameters(), v));
			}
		}

		ModValue lastValue;

		FaderClass fader;

		JUCE_DECLARE_WEAK_REFERENCEABLE(xfader);
	};

	namespace multilogic
	{
		struct intensity
		{
			SN_NODE_ID("intensity");

			static constexpr bool isNormalisedModulation() { return true; }
            static constexpr bool needsProcessing() { return false; }

			double intensityValue = 1.0;
			double value = 1.0;
			mutable bool dirty = false;

			bool operator==(const intensity& other) const
			{
				return value == other.value && intensityValue == other.intensityValue;
			}

			double getValue() const
			{
				dirty = false;

				return 1.0 * (1.0 - intensityValue) + intensityValue * value;
			}

			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
					value = v;
				if constexpr (P == 1)
					intensityValue = jlimit(0.0, 1.0, v);
				
				dirty = true;
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Value");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Intensity");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(1.0);
					data.add(std::move(p));
				}
			}
		};

		struct bang: public pimpl::no_mod_normalisation
		{
			SN_NODE_ID("bang");

			bang() :
				no_mod_normalisation(getStaticId(), { "Value" })
			{};

			static constexpr bool isNormalisedModulation() { return false; }
            static constexpr bool needsProcessing() { return false; }

			bool operator==(const bang& other) const
			{
				return value == other.value;
			}

			double getValue() const
			{
				dirty = false;
				return value;
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Value");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Bang");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setRange({ 0.0, 1.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
			}

			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
					value = v;
				if constexpr (P == 1)
					dirty = v > 0.5;
			}

			double value;
			mutable bool dirty = false;
		};

		struct bipolar
		{
			SN_NODE_ID("bipolar");

			static constexpr bool isNormalisedModulation() { return true; }
            static constexpr bool needsProcessing() { return false; }

			bool operator==(const bipolar& other) const
			{
				return value == other.value && gamma == other.gamma && scale == other.scale;
			}

			double getValue() const
			{
				dirty = false;
				double v = value - 0.5f;

				if (gamma != 1.0)
					v = hmath::pow(hmath::abs(v * 2.0), gamma) * hmath::sign(v) * 0.5;

				v *= scale;
				v += 0.5;
				return v;
			}

			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
					value = v;
				if constexpr (P == 1)
					scale = v;
				if constexpr (P == 2)
					gamma = v;

				dirty = true;
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Value");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Scale");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setRange({ -1.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Gamma");
					p.template setParameterCallbackWithIndex<NodeType, 2>(&n);
					p.setRange({ 0.5, 2.0 });
					p.setSkewForCentre(1.0);
					p.setDefaultValue(1.0);
					data.add(std::move(p));
				}
			}

			double value = 0.5;
			double scale = 0.0;
			double gamma = 1.0;
			mutable bool dirty = false;
		};

		struct blend
		{
			SN_NODE_ID("blend");

			static constexpr bool isNormalisedModulation() { return false; }
            static constexpr bool needsProcessing() { return false; }

			bool operator==(const blend& other) const
			{
				return alpha == other.alpha && value1 == other.value1 && value2 == other.value2;
			}

			double getValue() const
			{
				dirty = false;
				return Interpolator::interpolateLinear(value1, value2, alpha);
			}

			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
					alpha = v;
				if constexpr (P == 1)
					value1 = v;
				if constexpr (P == 2)
					value2 = v;

				dirty = true;
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Alpha");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Value1");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Value2");
					p.template setParameterCallbackWithIndex<NodeType, 2>(&n);
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
			}

			double alpha = 0.0;
			double value1 = 0.0;
			double value2 = 0.0;

			mutable bool dirty = false;
		};

		struct logic_op
		{
			enum class LogicState
			{
				Undefined,
				False,
				True
			};

			enum class LogicType
			{
				AND,
				OR,
				XOR,
				numLogicTypes
			};

			SN_NODE_ID("logic_op");

			static constexpr bool isNormalisedModulation() { return true; }
            static constexpr bool needsProcessing() { return false; }

			bool operator==(const logic_op& other) const
			{
				return logicType == other.logicType && leftValue == other.leftValue && rightValue == other.rightValue;
			}

			void reset()
			{
				leftValue = LogicState::Undefined;
				rightValue = LogicState::Undefined;
				dirty = false;
			}

			double getValue() const
			{
				dirty = false;

				auto lv = leftValue == LogicState::True;
				auto rv = rightValue == LogicState::True;

				switch (logicType)
				{
				case LogicType::AND: return lv && rv ? 1.0 : 0.0;
				case LogicType::OR: return lv || rv ? 1.0 : 0.0;
				case LogicType::XOR: return (lv || rv) && !(lv == rv) ? 1.0 : 0.0;
                default: return 0.0;
				}
			}

			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
				{
					auto prevValue = leftValue;
					leftValue = LogicState(int(v > 0.5) + 1);
					dirty |= ((prevValue != leftValue) && (rightValue != LogicState::Undefined));
				}
					
				if constexpr (P == 1)
				{
					auto prevValue = rightValue;
					rightValue = LogicState(int(v > 0.5) + 1);
					dirty |= ((prevValue != rightValue) && (leftValue != LogicState::Undefined));
				}
					
				if constexpr (P == 2)
				{
					logicType = (LogicType)jlimit(0, 2, (int)v);
					dirty = true;
				}
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Left");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Right");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Operator");
					p.template setParameterCallbackWithIndex<NodeType, 2>(&n);
					p.setParameterValueNames({ "AND", "OR", "XOR" });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
			}

			LogicState leftValue = LogicState::Undefined;
			LogicState rightValue = LogicState::Undefined;
			LogicType logicType = LogicType::AND;
			mutable bool dirty = false;
		};

	    struct compare
		{
			enum class Comparator
			{
				EQ,
				NEQ,
				GT,
				LT,
				GET,
				LET,
				MIN,
				MAX,
                numComparators
			};

			SN_NODE_ID("compare");

			static constexpr bool isNormalisedModulation() { return true; }
            static constexpr bool needsProcessing() { return false; }

			bool operator==(const compare& other) const
			{
				return comparator == other.comparator && leftValue == other.leftValue && rightValue == other.rightValue;
			}

			void reset()
			{
				
			}

			double getValue() const
			{
				dirty = false;

				switch (comparator)
				{
                    case Comparator::EQ:  return (double)(int)(leftValue == rightValue);
                    case Comparator::NEQ: return (double)(int)(leftValue != rightValue);
                    case Comparator::GT:  return (double)(int)(leftValue  > rightValue);
                    case Comparator::LT:  return (double)(int)(leftValue  < rightValue);
                    case Comparator::GET: return (double)(int)(leftValue >= rightValue);
                    case Comparator::LET: return (double)(int)(leftValue <= rightValue);
                    case Comparator::MIN: return jmin(leftValue, rightValue);
                    case Comparator::MAX: return jmax(leftValue, rightValue);
                    case Comparator::numComparators:
                    default: return 0.0;
				}
			}

			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
				{
					auto prevValue = leftValue;
					leftValue = v;
					dirty |= leftValue != prevValue;
				}
					
				if constexpr (P == 1)
				{
					auto prevValue = rightValue;
					rightValue = v;
					dirty |= (prevValue != rightValue);
				}
					
				if constexpr (P == 2)
				{
					comparator = (Comparator)jlimit(0, (int)Comparator::numComparators - 1, (int)v);
					dirty = true;
				}
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Left");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Right");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Comparator");
					p.template setParameterCallbackWithIndex<NodeType, 2>(&n);
					p.setParameterValueNames({ "EQ", "NEQ", "GT", "LT", "GTE", "LTE", "MIN", "MAX" });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
			}

			double leftValue = 0.0;
			double rightValue = 0.0;
            Comparator comparator = Comparator::EQ;
			mutable bool dirty = false;
		};

		struct change: public pimpl::no_mod_normalisation
		{
			SN_NODE_ID("change");

			change() :
				no_mod_normalisation(getStaticId(), { "Value" })
			{};

            static constexpr bool needsProcessing() { return false; }
            
			bool operator==(const change& other) const { return other.value == value; }

			double getValue() const
			{
				dirty = false;
				return value;
			}

			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
				{
					dirty = v != value;
					value = v;
				}
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Value");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
			}

			double value = 0.0;
			mutable bool dirty = false;
		};
    
        struct delay_cable: public pimpl::no_mod_normalisation
        {
            SN_NODE_ID("delay_cable");

            delay_cable() :
                no_mod_normalisation(getStaticId(), { "Value" })
            {};
            
            static constexpr bool needsProcessing() { return true; }

            bool operator==(const change& other) const { return other.value == value; }

            double getValue() const
            {
                dirty = false;
                return value;
            }

            template <typename T> void process(T& pd)
            {
                auto numSamples = pd.getNumSamples();
                
                if(wait)
                {
                    uptime += numSamples;
                    
                    if(uptime >= delayTimeSamples)
                    {
                        wait = false;
                        uptime = 0.0;
                        dirty = true;
                    }
                }
            }
            
            template <typename T> void processFrame(T&)
            {
                if(wait)
                {
                    if(++uptime >= delayTimeSamples)
                    {
                        wait = false;
                        uptime = 0.0;
                        dirty = true;
                    }
                }
            }
            
            template <int P> void setParameter(double v)
            {
                if constexpr (P == 0)
                {
                    value = v;
                    uptime = 0.0;
                    wait = true;
                    dirty = false;
                }
                if constexpr (P == 1)
                {
                    delayTimeSamples = v;
                }
            }

            template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
            {
                {
                    parameter::data p("Value");
                    p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
                    p.setRange({ 0.0, 1.0 });
                    p.setDefaultValue(0.0);
                    data.add(std::move(p));
                }
                {
                    parameter::data p("DelayTimeSamples");
                    p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
                    p.setRange({ 0.0, 44100.0 });
                    p.setDefaultValue(0.0);
                    data.add(std::move(p));
                }
            }

            double value = 0.0;
            double delayTimeSamples = 0.0;
            double uptime = 0.0;
            bool wait = false;
            mutable bool dirty = false;
        };

		struct range_parameters
		{
            
            static constexpr bool needsProcessing() { return false; }

			bool operator==(const range_parameters& other) const { return other.range == range && value == other.value; }

			double getValue() const 
			{ 
				dirty = false; 
				auto v = range.convertFrom0to1(value, true);
				v = range.snapToLegalValue(v);
				return v;
			}

			template <int P> void setParameter(double v)
			{
                if constexpr (P == 0)
					value = v;
				if constexpr (P == 1)
                    range.rng.start = v;
				if constexpr (P == 2)
                    range.rng.end = v;
				if constexpr (P == 3)
					range.rng.skew = jlimit(0.1, 10.0, v);
				if constexpr (P == 4)
					range.rng.interval = v;
                if constexpr (P == 5)
                    range.inv = v > 0.5;
				
				range.checkIfIdentity();

				dirty = true;
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Value");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Minimum");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Maximum");
					p.template setParameterCallbackWithIndex<NodeType, 2>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(1.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Skew");
					p.template setParameterCallbackWithIndex<NodeType, 3>(&n);
					p.setRange({ 0.1, 10.0 });
					p.setSkewForCentre(1.0);
					p.setDefaultValue(1.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Step");
					p.template setParameterCallbackWithIndex<NodeType, 4>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
                {
                    parameter::data p("Polarity");
					p.template setParameterCallbackWithIndex<NodeType, 5>(&n);
                    p.setParameterValueNames({"Normal", "Inverted"});
                    p.setDefaultValue(0.0);
                    data.add(std::move(p));
                }
			}

			double value = 0.0;
			InvertableParameterRange range;
			mutable bool dirty = false;
		};

		struct minmax : public range_parameters, public pimpl::no_mod_normalisation
		{
			SN_NODE_ID("minmax");

			minmax() : no_mod_normalisation(getStaticId(), {}) {}
		};

		struct minmax2norm : public range_parameters
		{
			SN_NODE_ID("minmax2norm");
			static constexpr bool isNormalisedModulation() { return true; }

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				cppgen::CustomNodeProperties::addUnscaledParameter(getStaticId(), "Value");
				range_parameters::createParameters(data, n);
			}

			template <int P> void setParameter(double v)
			{
				range_parameters::setParameter<P>(v);
				if constexpr (P == 0) return;
				auto& r = effective;
				r = range;
				if (r.rng.start > r.rng.end)
				{
					std::swap(r.rng.start, r.rng.end);
					r.inv = !r.inv;
					r.checkIfIdentity();
				}
			}

			const InvertableParameterRange& effectiveRange() const { return effective; }

			static double normalise(const InvertableParameterRange& r, double input)
			{
				const auto lo = r.rng.start, hi = r.rng.end;
				if (lo == hi) return (input >= lo) != r.inv ? 1.0 : 0.0;
				return jlimit(0.0, 1.0, r.convertTo0to1(jlimit(lo, hi, input), true));
			}

			double getValue() const
			{
				dirty = false;
				return normalise(effectiveRange(), value);
			}

		private:
			InvertableParameterRange effective;
		};

		struct pma_base
		{
			virtual ~pma_base() {};

            
            
			template <int P> void setParameter(double v)
			{
				if constexpr (P == 0)
					value = v;
				if constexpr (P == 1)
					mulValue = v;
				if constexpr (P == 2)
					addValue = v;

				dirty = true;
			}

			template <typename NodeType> static void createParameters(ParameterDataList& data, NodeType& n)
			{
				{
					parameter::data p("Value");
					p.template setParameterCallbackWithIndex<NodeType, 0>(&n);
					p.setRange({ 0.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Multiply");
					p.template setParameterCallbackWithIndex<NodeType, 1>(&n);
					p.setRange({ -1.0, 1.0 });
					p.setDefaultValue(1.0);
					data.add(std::move(p));
				}
				{
					parameter::data p("Add");
					p.template setParameterCallbackWithIndex<NodeType, 2>(&n);
					p.setRange({ -1.0, 1.0 });
					p.setDefaultValue(0.0);
					data.add(std::move(p));
				}
			}

			double value = 0.0;
			double mulValue = 1.0;
			double addValue = 0.0;
			mutable bool dirty = false;
		};

		struct pma_unscaled: public pma_base,
							 public pimpl::no_mod_normalisation
		{
			SN_NODE_ID("pma_unscaled");

			static constexpr bool isNormalisedModulation() { return false; }
            static constexpr bool needsProcessing() { return false; }

			pma_unscaled() :
				no_mod_normalisation(getStaticId(), { "Value", "Add" })
			{};

			double getValue() const
			{
				dirty = false;
				return value * mulValue + addValue;
			}
		};

		struct pma: public pma_base
		{
			SN_NODE_ID("pma");

			static constexpr bool isNormalisedModulation() { return true; }
            static constexpr bool needsProcessing() { return false; }

			double getValue() const
			{
				dirty = false;
				return jlimit(0.0, 1.0, value * mulValue + addValue);
			}
		};
	}

	

	template <int NV, class ParameterType, typename DataType> 
		struct multi_parameter : public mothernode,
								 public polyphonic_base,
								 public pimpl::combined_parameter_base<DataType>,
								 public pimpl::parameter_node_base<ParameterType>,
								 public pimpl::no_processing
	{
		static constexpr int NumVoices = NV;

		SN_POLY_NODE_ID(DataType::getStaticId());
		SN_GET_SELF_AS_OBJECT(multi_parameter);
		
		multi_parameter() :
			polyphonic_base(getStaticId(), false),
			control::pimpl::no_processing(getStaticId()),
			control::pimpl::parameter_node_base<ParameterType>(getStaticId()) 
		{};

		static constexpr bool isNormalisedModulation() { return DataType::isNormalisedModulation(); }

		template <int P> static void setParameterStatic(void* obj, double v)
		{
			auto typed = static_cast<multi_parameter<NumVoices, ParameterType, DataType>*>(obj);

			for (auto& s : typed->data)
				s.template setParameter<P>(v);

			typed->sendPending();
		}
        SN_PARAMETER_MEMBER_FUNCTION;

		void sendPending()
		{
			if constexpr (isPolyphonic())
			{
				if (polyHandler == nullptr || 
					!this->getParameter().isConnected() ||
					polyHandler->getVoiceIndex() == -1)
					return;

				auto& d = data.get();

				if(d.dirty)
					this->getParameter().call(d.getValue());
			}
			else
			{
				auto& d = data.get();

				if (d.dirty && this->getParameter().isConnected())
				{
					auto v = d.getValue();
					this->getParameter().call(v);
				}
			}
		}

		template <typename T> void process(T& pd)
		{
            if constexpr (DataType::needsProcessing())
                data.get().process(pd);
            
			sendPending();
		}
        
		void reset()
		{
			if constexpr (prototypes::check::reset<DataType>::value)
			{
				for (auto& d : data)
					d.reset();
			}
		}

		template <typename T> void processFrame(T& fd)
		{
            if constexpr (DataType::needsProcessing())
                data.get().processFrame(fd);
            
			sendPending();
		}

		void prepare(PrepareSpecs ps)
		{
			this->data.prepare(ps);
			polyHandler = ps.voiceIndex;
		}

		void createParameters(ParameterDataList& data)
		{
			DataType::createParameters(data, *this);
		}

		DataType getUIData() const override {
			return data.getFirst();
		}

	private:

		snex::Types::PolyHandler* polyHandler;
		PolyData<DataType, NumVoices> data;
	};

	/** @node control.pma
	 *  Multiplies a control value by a factor, adds an offset and clips the result to zero through one.
	 *  @param Value: Normalized signal to scale.
	 *  @param Multiply: Factor applied before adding the offset.
	 *  @param Add: Offset applied after multiplication and before clipping.
	 *  @tags control, multiply, offset, scaling
	 *  @see control.pma_unscaled
	 */
	template <int NV, typename ParameterType> using pma = multi_parameter<NV, ParameterType, multilogic::pma>;

	/** @node control.pma_unscaled
	 *  Multiplies a raw control value by a factor and adds an offset without clipping the result.
	 *  @param Value: Signal in the target's units.
	 *  @param Multiply: Factor applied to the input.
	 *  @param Add: Offset in the same units as Value, added after multiplication.
	 *  @tags control, multiply, offset, unscaled
	 *  @see control.pma
	 */
	template <int NV, typename ParameterType> using pma_unscaled = multi_parameter<NV, ParameterType, multilogic::pma_unscaled>;

	/** @node control.bipolar
	 *  Shapes modulation symmetrically around a fixed midpoint of 0.5.
	 *  @param Value: Normalized input with a neutral point at 0.5.
	 *  @param Scale: Multiplier for the distance from the midpoint after shaping.
	 *  @param Gamma: Exponent applied to the magnitude of the deviation. One gives a linear response.
	 *  @tags control, bipolar, curve
	 *  @see control.intensity
	 *  @hint The output remains centred on 0.5, not zero.
	 */
	template <int NV, typename ParameterType> using bipolar = multi_parameter<NV, ParameterType, multilogic::bipolar>;

	/** @node control.minmax
	 *  Maps a normalized input into a configurable output range.
	 *  @param Value: Position between the two bounds, from zero to one.
	 *  @param Minimum: Output at zero in normal polarity.
	 *  @param Maximum: Output at one in normal polarity.
	 *  @param Skew: Curvature of the range mapping. One gives a linear response.
	 *  @param Step: Spacing between allowed output values. Zero disables snapping.
	 *  @param Polarity: Reverse the direction of the mapping when inverted.
	 *  @tags control, range, scaling
	 *  @see control.minmax2norm
	 */
	template <int NV, typename ParameterType> using minmax = multi_parameter<NV, ParameterType, multilogic::minmax>;

	/** @node control.minmax2norm
	 *  Converts a raw input to a normalized position within adjustable bounds.
	 *  @param Value: Input in the same units as the bounds. Out-of-range values are clipped.
	 *  @param Minimum: Input mapped to zero in normal polarity.
	 *  @param Maximum: Input mapped to one in normal polarity.
	 *  @param Skew: Curvature of the range mapping. One gives a linear response.
	 *  @param Step: Spacing of the input range in its original units.
	 *  @param Polarity: Reverse the output direction. Reversing the bounds also flips the direction.
	 *  @tags control, range, normalization
	 *  @see control.minmax
	 *  @hint Equal bounds act as a threshold. In normal polarity, values at or above the bound produce one.
	 */
	template <int NV, typename ParameterType> using minmax2norm = multi_parameter<NV, ParameterType, multilogic::minmax2norm>;

	/** @node control.logic_op
	 *  Combines two binary control signals and sends zero or one.
	 *  @param Left: First input. Values above 0.5 count as true.
	 *  @param Right: Second input. Values above 0.5 count as true.
	 *  @param Operator: AND requires both inputs, OR either input and XOR exactly one input.
	 *  @callback reset: Marks both inputs undefined. Input changes wait for both sides to be set again.
	 *  @tags control, logic, gate
	 *  @see control.compare
	 */
	template <int NV, typename ParameterType> using logic_op = multi_parameter<NV, ParameterType, multilogic::logic_op>;

	/** @node control.compare
	 *  Compares two inputs or selects the smaller or larger value.
	 *  @param Left: First operand of the comparison.
	 *  @param Right: Second operand of the comparison.
	 *  @param Comparator: Comparison to perform. MIN and MAX return an operand rather than a binary result.
	 *  @tags control, comparison, logic
	 *  @see control.logic_op
	 *  @warning EQ and NEQ compare exact values. A small rounding difference can change the result.
	 */
	template <int NV, typename ParameterType> using compare = multi_parameter<NV, ParameterType, multilogic::compare>;

	/** @node control.intensity
	 *  Adjusts the depth of gain modulation by blending the input with unity.
	 *  @param Value: Modulation signal to apply at full intensity.
	 *  @param Intensity: Zero outputs one, full intensity outputs Value and intermediate settings blend linearly.
	 *  @tags control, gain, intensity
	 *  @see control.bipolar
	 *  @see math.intensity
	 */
	template <int NV, typename ParameterType> using intensity = multi_parameter<NV, ParameterType, multilogic::intensity>;

	/** @node control.bang
	 *  Sends a stored raw value on demand.
	 *  @param Value: Number to store without immediately forwarding it.
	 *  @param Bang: Each write above 0.5 sends the stored value, even without a preceding low value.
	 *  @tags control, trigger, sample and hold
	 *  @see control.voice_bang
	 *  @see control.resetter
	 */
	template <int NV, typename ParameterType> using bang = multi_parameter<NV, ParameterType, multilogic::bang>;

	/** @node control.delay_cable
	 *  Waits for a sample interval before sending the most recent control value.
	 *  @param Value: Raw value to send. A new write replaces the pending value and restarts the wait.
	 *  @param DelayTimeSamples: Number of processed samples to wait before forwarding the value.
	 *  @callback process: Advances by the block length and sends at the block boundary when the wait expires.
	 *  @callback processFrame: Advances the countdown by one sample.
	 *  @tags control, delay, trigger
	 *  @see control.change
	 *  @hint Place this node in the signal path so its countdown advances.
	 *  @warning This is not a queue. Frequent updates can postpone the output indefinitely.
	 */
	template <int NV, typename ParameterType> using delay_cable = multi_parameter<NV, ParameterType, multilogic::delay_cable>;

	/** @node control.change
	 *  Suppresses repeated control values and forwards changes without rescaling.
	 *  @param Value: Number to compare with the previous input, initially zero.
	 *  @tags control, change, filter
	 *  @see control.bang
	 */
	template <int NV, typename ParameterType> using change = multi_parameter<NV, ParameterType, multilogic::change>;

	/** @node control.blend
	 *  Interpolates linearly between two control values.
	 *  @param Alpha: Blend position from Value1 at zero to Value2 at one.
	 *  @param Value1: First endpoint of the interpolation.
	 *  @param Value2: Second endpoint of the interpolation.
	 *  @tags control, blend, interpolation
	 *  @see control.input_toggle
	 *  @see control.xfader
	 */
	template <int NV, typename ParameterType> using blend = multi_parameter<NV, ParameterType, multilogic::blend>;

	/** @node control.xy
	 *  Sends two independent control values to separate targets.
	 *  @param X: Horizontal position sent to the first output.
	 *  @param Y: Vertical position sent to the second output.
	 *  @output X: Horizontal control signal.
	 *  @output Y: Vertical control signal.
	 *  @tags control, xy, pad
	 *  @see control.sliderbank
	 */
	template <typename ParameterClass> struct xy :
		public pimpl::parameter_node_base<ParameterClass>,
		public pimpl::no_processing
	{
		SN_NODE_ID("xy");
		SN_GET_SELF_AS_OBJECT(xy);
		
		xy() : 
		  control::pimpl::parameter_node_base<ParameterClass>(getStaticId()), 
		  control::pimpl::no_processing(getStaticId()) 
		{
			cppgen::CustomNodeProperties::addModOutput(getStaticId(), { "X", "Y" });
		};

		enum class Parameters
		{
			X,
			Y
		};

		void initialise(ObjectWithValueTree* n)
		{
			this->p.initialise(n);

			if constexpr (!ParameterClass::isStaticList())
			{
				this->getParameter().numParameters.storeValue(2, n->getUndoManager());
				this->getParameter().updateParameterAmount({}, 2);
			}
		}

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(X, xy);
			DEF_PARAMETER(Y, xy);
		};
		SN_PARAMETER_MEMBER_FUNCTION;

		void setX(double v)
		{
			if (this->getParameter().getNumParameters() > 0)
				this->getParameter().template call<0>(v);
		}

		void setY(double v)
		{
			if (this->getParameter().getNumParameters() > 1)
				this->getParameter().template call<1>(v);
		}

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(xy, X);
				p.setRange({ 0.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(xy, Y);
				p.setRange({ -1.0, 1.0 });
				p.setDefaultValue(0.0);
				data.add(std::move(p));
			}
		}

		JUCE_DECLARE_WEAK_REFERENCEABLE(xy);
	};

	struct smoothed_parameter_base: public mothernode
	{
		virtual ~smoothed_parameter_base() {};
		virtual smoothers::base* getSmootherObject() = 0;
	};

	template <int NV, typename SmootherClass, bool IsScaled> 
	struct smoothed_parameter_pimpl: public control::pimpl::templated_mode,
                                     public polyphonic_base,
									 public smoothed_parameter_base
	{
		static constexpr int NumVoices = NV;

		enum Parameters
		{
			Value,
			SmoothingTime,
			Enabled
		};

		smoothed_parameter_pimpl():
          polyphonic_base(getStaticId(), false),
          templated_mode(getStaticId(), "smoothers")
		{
			if (!IsScaled)
			{
				cppgen::CustomNodeProperties::addNodeIdManually(getStaticId(), PropertyIds::UseUnnormalisedModulation);
				cppgen::CustomNodeProperties::addUnscaledParameter(getStaticId(), "Value");
			}

            cppgen::CustomNodeProperties::setPropertyForObject(*this, PropertyIds::TemplateArgumentIsPolyphonic);
            
			static_assert(std::is_base_of<smoothers::base, SmootherClass>(), "Not a smoother class");
			static_assert(SmootherClass::NumVoices == NumVoices, "Voice amount mismatch");
		}

		static Identifier getStaticId() { return IsScaled ? "smoothed_parameter" : "smoothed_parameter_unscaled"; };

		SN_GET_SELF_AS_OBJECT(smoothed_parameter_pimpl);

		DEFINE_PARAMETERS
		{
			DEF_PARAMETER(Value, smoothed_parameter_pimpl);
			DEF_PARAMETER(SmoothingTime, smoothed_parameter_pimpl);
			DEF_PARAMETER(Enabled, smoothed_parameter_pimpl);
		}
		SN_PARAMETER_MEMBER_FUNCTION;


		void initialise(ObjectWithValueTree* n)
		{
			value.initialise(n);
		}

		SN_EMPTY_HANDLE_EVENT;

		static constexpr bool isNormalisedModulation() { return IsScaled; };

		static constexpr bool isPolyphonic() { return NumVoices > 1; };

		template <typename ProcessDataType> void process(ProcessDataType& d)
		{
			modValue.setModValueIfChanged(value.advance());
		}

		bool handleModulation(double& v)
		{
			return modValue.getChangedValue(v);
		}

		template <typename FrameDataType> void processFrame(FrameDataType& d)
		{
			modValue.setModValueIfChanged(value.advance());
		}

		void reset()
		{
			value.reset();

			// Force the change flag to true in order to trigger the modulation for polyphonic
			// contexts at voice start
			modValue.setModValue(value.get());
			//modValue.setModValueIfChanged(value.get());
		}

		void prepare(PrepareSpecs ps)
		{
			value.prepare(ps);
		}

		void setValue(double newValue)
		{
			value.set(newValue);
		}

		void createParameters(ParameterDataList& data)
		{
			{
				DEFINE_PARAMETERDATA(smoothed_parameter_pimpl, Value);
				p.setRange({ 0.0, 1.0 });
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(smoothed_parameter_pimpl, SmoothingTime);
				p.setRange({ 0.1, 1000.0, 0.1 });
				p.info.textConverter = parameter::pod::Time;
				p.setDefaultValue(100.0);
				data.add(std::move(p));
			}
			{
				DEFINE_PARAMETERDATA(smoothed_parameter_pimpl, Enabled);
				p.setRange({ 0.0, 1.0, 1.0 });
				p.setParameterValueNames({ "Off", "On" });
				p.setDefaultValue(1.0);
				data.add(std::move(p));
			}
		}

		void setEnabled(double v)
		{
			value.setEnabled(v);
		}

		void setSmoothingTime(double newSmoothingTime)
		{
			value.setSmoothingTime(newSmoothingTime);
		}

		smoothers::base* getSmootherObject() override { return &value; }

		SmootherClass value;

	private:

		ModValue modValue;
	};

	/** @node control.smoothed_parameter
	 *  Smooths transitions between normalized modulation values.
	 *  @param Value: Normalized target value.
	 *  @param SmoothingTime: Transition time in milliseconds for the selected smoothing algorithm.
	 *  @param Enabled: When disabled, send the target without smoothing.
	 *  @property Mode: Selects a linear ramp, lowpass smoothing or no smoothing.
	 *  @callback reset: Resets the smoother and forces a modulation update at voice start.
	 *  @tags control, smoothing, ramp
	 *  @see control.smoothed_parameter_unscaled
	 *  @see core.smoother
	 */
	template <int NV, typename SmootherClass> using smoothed_parameter = smoothed_parameter_pimpl<NV, SmootherClass, true>;

	/** @node control.smoothed_parameter_unscaled
	 *  Smooths control changes while keeping the result in the target's own units.
	 *  @param Value: Raw target value, without range conversion.
	 *  @param SmoothingTime: Transition time in milliseconds for the selected smoothing algorithm.
	 *  @param Enabled: When disabled, send the target without smoothing.
	 *  @property Mode: Selects a linear ramp, lowpass smoothing or no smoothing.
	 *  @callback reset: Resets the smoother and forces a modulation update at voice start.
	 *  @tags control, smoothing, unscaled
	 *  @see control.smoothed_parameter
	 */
	template <int NV, typename SmootherClass> using smoothed_parameter_unscaled = smoothed_parameter_pimpl<NV, SmootherClass, false>;
} // namespace control



}
