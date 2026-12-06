/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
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
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace snex
{
namespace mir_runtime
{
using namespace juce;
using namespace hise;

/** Describes generated MIR function types for saved-program metadata and scalar entry-point lookup. */
struct PortableMirSignatureHelpers
{
	/** Returns the SNEX-facing name for a supported MIR value type.
	    Names are int, float, double or void*. Returns an empty string for types that this
	    metadata representation does not describe. SNEX integers are still named int even
	    when their calculations use wider MIR registers. These names describe SNEX entry
	    points, not the complete calling convention of a native C++ callback.
	*/
	static String getMirTypeName(MIR_type_t type)
	{
		switch (type)
		{
		case MIR_T_I64:
		case MIR_T_U64:
			return "int";
		case MIR_T_F:
			return "float";
		case MIR_T_D:
			return "double";
		case MIR_T_P:
			return "void*";
		default:
			return {};
		}
	}

	/** Returns a function's result and argument types, eg. "double(int,float)".
	    Argument names are not included. Returns an empty string for variable-argument
	    functions, multiple results or types that getMirTypeName() cannot represent.
	*/
	static String getMirSignature(MIR_func_t function)
	{
		if (function->nres > 1 || function->vararg_p)
			return {};
		String signature = function->nres == 0 ? "void" : getMirTypeName(function->res_types[0]);
		if (signature.isEmpty())
			return {};
		signature << "(";

		for (uint32_t i = 0; i < function->nargs; ++i)
		{
			if (i != 0)
				signature << ",";
			auto type = getMirTypeName(function->vars->varr[i].type);
			if (type.isEmpty())
				return {};
			signature << type;
		}

		return signature + ")";
	}
};
} // namespace mir_runtime
} // namespace snex
