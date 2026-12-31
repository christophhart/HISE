#pragma once

namespace scriptnode::metadata
{
/** Compile-time input to catalogue and SNEX registration. No factories, documentation or DSP instances.
    Slot order is template order, not member layout. Native defaults are omitted, never injected into SNEX. */
struct WrapperDescriptor
{
	enum class Access { Forward, Self };
	enum class Kind { End, Child, Integer, Type };
	// Structural requirements, not proof that a concrete type implements the required callbacks.
	enum class Constraint { None, ChannelWidth, PositiveBlockSize, ParameterClass, DataHandler, DataReceiver };
	struct Slot
	{
		Kind kind = Kind::End;
		const char* name = nullptr;
		Constraint constraint = Constraint::None;
		const char* nativeDefault = nullptr;
	};

	const char* type;
	Access access;
	bool registeredInSnex;
	Slot slots[3];
	const char* nativeAlias = nullptr;

	constexpr int childIndex() const
	{
		for (int i = 0; i < 3; ++i)
			if (slots[i].kind == Kind::Child) return i;
		return -1;
	}
};

namespace wrapper_signatures
{
using Access = WrapperDescriptor::Access;
using Kind = WrapperDescriptor::Kind;
using Constraint = WrapperDescriptor::Constraint;
inline constexpr WrapperDescriptor::Slot child{ Kind::Child, "ObjectClass" };
inline constexpr WrapperDescriptor::Slot channels{ Kind::Integer, "NumChannels", Constraint::ChannelWidth };

inline constexpr WrapperDescriptor all[] =
{
	{ "wrap::fix", Access::Forward, true, { channels, child } },
	{ "wrap::frame_x", Access::Forward, false, { child } },
	{ "wrap::frame", Access::Forward, true, { channels, child }, "wrap::fix<NumChannels, wrap::frame_x<ObjectClass>>" },
	{ "wrap::fix_blockx", Access::Forward, false, { child, { Kind::Type, "FixBlockClass" } } },
	{ "wrap::fix_block", Access::Forward, true, { { Kind::Integer, "BlockSize", Constraint::PositiveBlockSize }, child } },
	{ "wrap::dynamic_blocksize", Access::Self, false, { child } },
	{ "wrap::oversample", Access::Self, false,
		{ { Kind::Integer, "Factor" }, child,
		  { Kind::Type, "InitFunctionClass", Constraint::None, "scriptnode_initialisers::oversample" } } },
	{ "wrap::repitch", Access::Self, false, { child, { Kind::Type, "InterpolatorType" } } },
	{ "wrap::event", Access::Forward, true, { child } },
	{ "wrap::no_midi", Access::Forward, false, { child } },
	{ "wrap::control_rate", Access::Forward, false, { child } },
	{ "wrap::sidechain", Access::Forward, false, { child } },
	{ "wrap::offline", Access::Forward, false, { child } },
	{ "wrap::mod", Access::Self, true, { { Kind::Type, "ParameterClass", Constraint::ParameterClass }, child } },
	{ "wrap::init", Access::Self, true, { child, { Kind::Type, "InitialiserClass" } } },
	{ "wrap::data", Access::Self, true,
		{ { Kind::Child, "ObjectClass", Constraint::DataReceiver },
		  { Kind::Type, "DataHandler", Constraint::DataHandler, "wrap::default_data<ObjectClass>" } } },
	{ "wrap::no_data", Access::Self, false, { child } },
	{ "wrap::no_process", Access::Forward, false, { child } },
	{ "wrap::skip", Access::Forward, false, { child } },
	{ "wrap::node", Access::Self, true, { child } },
	{ "wrap::illegal_poly", Access::Self, false, { child } },
	{ "bypass::smoothed", Access::Self, false, { { Kind::Integer, "SmoothingTime" }, child } }
};
}
}
