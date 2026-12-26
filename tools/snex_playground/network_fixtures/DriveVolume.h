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

namespace DriveVolume_impl
{
// =========================| Node & Parameter type declarations |=========================

namespace DriveVolume_t_parameters
{
// Parameter list for DriveVolume_impl::DriveVolume_t ------------------------------------

using Drive = parameter::plain<core::gain, 0>;
using Volume = Drive;
using DriveVolume_t_plist = parameter::list<Drive, Volume>;
}

using DriveVolume_t_ = container::chain<DriveVolume_t_parameters::DriveVolume_t_plist, 
                                        wrap::fix<2, core::gain>, 
                                        math::tanh, 
                                        core::gain>;

// ============================| Root node initialiser class |============================

struct instance: public DriveVolume_impl::DriveVolume_t_
{
	
	struct metadata
	{
		static const int NumTables = 0;
		static const int NumSliderPacks = 0;
		static const int NumAudioFiles = 0;
		static const int NumFilters = 0;
		static const int NumDisplayBuffers = 0;
		
		SNEX_METADATA_ID(DriveVolume);
		SNEX_METADATA_NUM_CHANNELS(2);
		SNEX_METADATA_ENCODED_PARAMETERS(34)
		{
			0x005C, 0x0000, 0x0000, 0x7244, 0x7669, 0x0065, 0x0000, 0xC000, 
            0x00C1, 0xC000, 0x0041, 0xC000, 0x0040, 0x8000, 0x003F, 0x0000, 
            0x5C00, 0x0100, 0x0000, 0x5600, 0x6C6F, 0x6D75, 0x0065, 0x0000, 
            0xC000, 0x00C1, 0x0000, 0x0000, 0xC000, 0x00C0, 0x8000, 0x003F, 
            0x0000, 0x0000
		};
		SNEX_METADATA_ENCODED_MOD_INFO(2)
		{
			0x3D3B, 0x003E
		};
	};
	
	struct Parameters
	{
		static constexpr int Drive = 0;
		static constexpr int Volume = 1;
		static constexpr int NumParameters = 2;
	};
	instance()
	{
		// Node References ---------------------------------------------------------------
		
		auto& pre = this->getT(0);   // core::gain
		auto& shape = this->getT(1); // math::tanh
		auto& post = this->getT(2);  // core::gain
		
		// Parameter Connections ---------------------------------------------------------
		
		this->getParameterT(Parameters::Drive).connectT(0, pre); // Drive -> pre::Gain
		
		this->getParameterT(Parameters::Volume).connectT(0, post); // Volume -> post::Gain
		
		// Default Values ----------------------------------------------------------------
		
		;                           // pre::Gain is automated
		pre.setParameterT(1, 10.0); // core::gain::Smoothing
		pre.setParameterT(2, 0.0);  // core::gain::ResetValue
		
		shape.setParameterT(0, 1.0); // math::tanh::Value
		
		;                            // post::Gain is automated
		post.setParameterT(1, 10.0); // core::gain::Smoothing
		post.setParameterT(2, 0.0);  // core::gain::ResetValue
		
		this->setParameterT(Parameters::Drive, 6.0);
		this->setParameterT(Parameters::Volume, -6.0);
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
// =================================| Public Definition |=================================

namespace project
{
using DriveVolume = wrap::node<DriveVolume_impl::instance>;
}


