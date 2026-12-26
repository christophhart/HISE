#pragma once

// These will improve the readability of the connection definition

#define getT(Idx) template get<Idx>()
#define connectT(Idx, target) template connect<Idx>(target)
#define getParameterT(Idx) template getParameter<Idx>()
#define setParameterT(Idx, value) template setParameter<Idx>(value)
#define setParameterWT(Idx, value) template setWrapParameter<Idx>(value)
using namespace scriptnode;
using namespace snex;
using namespace snex::Types;

namespace NestedRanges_impl
{
// ==================| Node & Parameter type declarations |==================

using inner_t = container::chain<parameter::empty, 
                                 wrap::fix<2, core::gain>, 
                                 math::tanh>;

namespace NestedRanges_t_parameters
{
DECLARE_PARAMETER_RANGE(Amount_0Range, 
                        -24.0, 
                        24.0);

using Amount_0 = parameter::from0To1<core::gain, 
                                     0, 
                                     Amount_0Range>;

DECLARE_PARAMETER_RANGE(Amount_1Range, 
                        -24.0, 
                        0.0);

using Amount_1 = parameter::from0To1<core::gain, 
                                     0, 
                                     Amount_1Range>;

using Amount = parameter::chain<ranges::Identity, 
                                Amount_0, 
                                Amount_1>;

}

using NestedRanges_t_ = container::chain<NestedRanges_t_parameters::Amount, 
                                         wrap::fix<2, inner_t>, 
                                         core::gain>;

// =====================| Root node initialiser class |=====================

struct instance: public NestedRanges_impl::NestedRanges_t_
{
	
	struct metadata
	{
		static const int NumTables = 0;
		static const int NumSliderPacks = 0;
		static const int NumAudioFiles = 0;
		static const int NumFilters = 0;
		static const int NumDisplayBuffers = 0;
		
		SNEX_METADATA_ID(NestedRanges);
		SNEX_METADATA_NUM_CHANNELS(2);
		SNEX_METADATA_ENCODED_PARAMETERS(18)
		{
			0x005C, 0x0000, 0x0000, 0x6D41, 0x756F, 0x746E, 0x0000, 0x0000, 
            0x0000, 0x0000, 0x3F80, 0x0000, 0x3F00, 0x0000, 0x3F80, 0x0000, 
            0x0000, 0x0000
		};
		SNEX_METADATA_ENCODED_MOD_INFO(2)
		{
			0x3D3B, 0x003E
		};
	};
	
	struct Parameters
	{
		static constexpr int Amount = 0;
		static constexpr int NumParameters = 1;
	};
	instance()
	{
		// Node References -------------------------------------------------
		
		auto& inner = this->getT(0);         // NestedRanges_impl::inner_t
		auto& pre = this->getT(0).getT(0);   // core::gain
		auto& shape = this->getT(0).getT(1); // math::tanh
		auto& post = this->getT(1);          // core::gain
		
		// Parameter Connections -------------------------------------------
		
		auto& Amount_p = this->getParameterT(Parameters::Amount);
		Amount_p.connectT(0, pre);  // Amount -> pre::Gain
		Amount_p.connectT(1, post); // Amount -> post::Gain
		
		// Default Values --------------------------------------------------
		
		;                           // pre::Gain is automated
		pre.setParameterT(1, 10.0); // core::gain::Smoothing
		pre.setParameterT(2, 0.0);  // core::gain::ResetValue
		
		shape.setParameterT(0, 1.0); // math::tanh::Value
		
		;                            // post::Gain is automated
		post.setParameterT(1, 10.0); // core::gain::Smoothing
		post.setParameterT(2, 0.0);  // core::gain::ResetValue
		
		this->setParameterT(Parameters::Amount, 0.5);
	}
	
	static constexpr bool hasTail() { return true; };
	
	static constexpr bool isSuspendedOnSilence() { return false; };
};
}

#undef getT
#undef connectT
#undef setParameterT
#undef setParameterWT
#undef getParameterT
// ==========================| Public Definition |==========================

namespace project
{
using NestedRanges = wrap::node<NestedRanges_impl::instance>;
}


