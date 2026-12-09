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

/** Describes MIR register types and the native invocation ABI of resolved SNEX functions. */
struct PortableMirSignatureHelpers
{
	/** Returns a MIR register type name, not a C++ argument type. */
	static String getMirTypeName(MIR_type_t type)
	{
		switch (type)
		{
		case MIR_T_I64: return "i64";
		case MIR_T_U64: return "u64";
		case MIR_T_F:   return "f";
		case MIR_T_D:   return "d";
		case MIR_T_P:   return "p";
		default:
			return {};
		}
	}

	/** Returns a function's register types, eg. "i64(i64,d)".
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

	/** Returns the register type the shared lowerer emits for a scalar or pointer argument. */
	static String getLoweringRegisterType(const mir::LoweringType& type)
	{
		if (type.isRef() && type.getType() != Types::ID::Pointer && type.getType() != Types::ID::Block)
			return "i64";

		switch (type.getType())
		{
		case Types::ID::Integer: return "i64";
		case Types::ID::Float:   return "f";
		case Types::ID::Double:  return "d";
		case Types::ID::Pointer:
		case Types::ID::Block:   return "p";
		default:                 return {};
		}
	}

	/** Describes the native call shape of a resolved function, including instantiated types.
	    Returns empty for unsupported return conventions or unresolved complex arguments.
	    This is derived from the same parameter descriptors used by the MIR emitter.
	*/
	static String getAbiSignature(const mir::LoweringFunction& function, bool hasReceiver, int returnBlockSize)
	{
		if (returnBlockSize >= 0 || function.returnType.getType() == Types::ID::Pointer ||
		    function.returnType.getType() == Types::ID::Block ||
		    function.args.size() != function.complexArgumentTypes.size())
			return {};

		String result = Types::Helpers::getCppTypeName(function.returnType.getType());
		if (result == "auto")
			return {};
		if (function.returnType.isRef())
			result << "*";
		result << "(";
		if (hasReceiver)
			result << "void*";

		for (int i = 0; i < function.args.size(); ++i)
		{
			if (i != 0 || hasReceiver)
				result << ",";
			const auto& arg = function.args.getReference(i);
			if (arg.typeInfo.getType() == Types::ID::Pointer)
			{
				auto type = function.complexArgumentTypes[i];
				if (type.isEmpty())
					return {};
				result << type << "*";
			}
			else
			{
				auto type = Types::Helpers::getCppTypeName(arg.typeInfo.getType());
				if (type == "auto" || type == "void")
					return {};
				result << type;
				if (arg.typeInfo.isRef())
					result << "*";
			}
		}

		return result + ")";
	}
};
} // namespace mir_runtime
} // namespace snex
