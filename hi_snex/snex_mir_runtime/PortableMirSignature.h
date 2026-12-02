#pragma once

#if !HISE_INCLUDE_SNEX && !defined(MIR_NO_SCAN)
#define MIR_NO_SCAN 1
#endif
#include "../snex_mir/src/mir.h"

namespace snex::mir_runtime::detail
{

inline juce::String getMirTypeName(MIR_type_t type)
{
	switch (type)
	{
	case MIR_T_I64: case MIR_T_U64: return "int";
	case MIR_T_F: return "float";
	case MIR_T_D: return "double";
	case MIR_T_P: return "void*";
	default: return {};
	}
}

inline juce::String getMirSignature(MIR_func_t function)
{
	if (function->nres > 1 || function->vararg_p)
		return {};
	juce::String signature = function->nres == 0 ? "void" : getMirTypeName(function->res_types[0]);
	if (signature.isEmpty()) return {};
	signature << "(";
	for (uint32_t i = 0; i < function->nargs; ++i)
	{
		if (i != 0) signature << ",";
		auto type = getMirTypeName(function->vars->varr[i].type);
		if (type.isEmpty()) return {};
		signature << type;
	}
	return signature + ")";
}

} // namespace snex::mir_runtime::detail
