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

	constexpr int childIndex() const { return indexOf(Kind::Child); }

	constexpr int indexOf(Kind kind) const
	{
		for (int i = 0; i < 3; ++i)
			if (slots[i].kind == kind) return i;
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

// Named signatures let executable registrations refer to their contracts without a catalogue lookup.
inline constexpr WrapperDescriptor fix{ "wrap::fix", Access::Forward, true, { channels, child } };
inline constexpr WrapperDescriptor frame{ "wrap::frame", Access::Forward, true, { channels, child },
	"wrap::fix<NumChannels, wrap::frame_x<ObjectClass>>" };
inline constexpr WrapperDescriptor fixBlock{ "wrap::fix_block", Access::Forward, true,
	{ { Kind::Integer, "BlockSize", Constraint::PositiveBlockSize }, child } };
inline constexpr WrapperDescriptor event{ "wrap::event", Access::Forward, true, { child } };
inline constexpr WrapperDescriptor mod{ "wrap::mod", Access::Self, true,
	{ { Kind::Type, "ParameterClass", Constraint::ParameterClass }, child } };
inline constexpr WrapperDescriptor init{ "wrap::init", Access::Self, true,
	{ child, { Kind::Type, "InitialiserClass" } } };
inline constexpr WrapperDescriptor data{ "wrap::data", Access::Self, true,
	{ { Kind::Child, "ObjectClass", Constraint::DataReceiver },
	  { Kind::Type, "DataHandler", Constraint::DataHandler, "wrap::default_data<ObjectClass>" } } };
inline constexpr WrapperDescriptor node{ "wrap::node", Access::Self, true, { child } };

inline constexpr WrapperDescriptor all[] =
{
	fix,
	{ "wrap::frame_x", Access::Forward, false, { child } },
	frame,
	{ "wrap::fix_blockx", Access::Forward, false, { child, { Kind::Type, "FixBlockClass" } } },
	fixBlock,
	{ "wrap::dynamic_blocksize", Access::Self, false, { child } },
	{ "wrap::oversample", Access::Self, false,
		{ { Kind::Integer, "Factor" }, child,
		  { Kind::Type, "InitFunctionClass", Constraint::None, "scriptnode_initialisers::oversample" } } },
	{ "wrap::repitch", Access::Self, false, { child, { Kind::Type, "InterpolatorType" } } },
	event,
	{ "wrap::no_midi", Access::Forward, false, { child } },
	{ "wrap::control_rate", Access::Forward, false, { child } },
	{ "wrap::sidechain", Access::Forward, false, { child } },
	{ "wrap::offline", Access::Forward, false, { child } },
	mod, init, data,
	{ "wrap::no_data", Access::Self, false, { child } },
	{ "wrap::no_process", Access::Forward, false, { child } },
	{ "wrap::skip", Access::Forward, false, { child } },
	node,
	{ "wrap::illegal_poly", Access::Self, false, { child } },
	{ "bypass::smoothed", Access::Self, false, { { Kind::Integer, "SmoothingTime" }, child } }
};
}
}
