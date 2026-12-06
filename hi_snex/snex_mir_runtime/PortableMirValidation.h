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

/** Checks intermediate code before a saved SNEX program is linked or compiled to machine code.
    These checks do not execute or modify the program, and do not provide a memory sandbox.
*/
struct PortableMirValidationHelpers
{
	/** Rejects host-specific extended-precision values and non-null pointer-typed initial data.

	    Such values cannot be copied unchanged into another process's program. Other
	    integer data is not guessed to be a pointer just because of its numeric value.
	    This does not establish that addresses computed by the program are valid.
	*/
	static Result validatePortableMir(MIR_context_t ctx)
	{
		for (auto module = DLIST_HEAD(MIR_module_t, *MIR_get_module_list(ctx)); module != nullptr;
		     module = DLIST_NEXT(MIR_module_t, module))

			for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
			     item = DLIST_NEXT(MIR_item_t, item))
			{
				if (item->item_type == MIR_data_item)
				{
					auto data = item->u.data;
					if (data->el_type == MIR_T_LD)
						return Result::fail("Portable MIR does not support host-sized long double data");

					for (size_t i = 0; i < data->nel; ++i)
					{
						if (data->el_type == MIR_T_P && reinterpret_cast<uintptr_t*>(data->u.els)[i] != 0)
							return Result::fail("Portable MIR contains an unrelocated pointer in MIR data");
					}
				}
				else if (item->item_type == MIR_func_item)
				{
					for (auto insn = DLIST_HEAD(MIR_insn_t, item->u.func->insns); insn != nullptr;
					     insn = DLIST_NEXT(MIR_insn_t, insn))

						for (unsigned int i = 0; i < insn->nops; ++i)
						{
							const auto& op = insn->ops[i];
							if (op.mode == MIR_OP_LDOUBLE)
								return Result::fail("Portable MIR does not support host-sized long double literals");
						}
				}
			}

		return Result::ok();
	}

	/** Checks that calls and jumps do not obtain their destination from a runtime pointer.

	    Calls must name declared functions or imports rather than arbitrary addresses.
	    Returns a failure if the instruction stream contains unsupported indirect calls
	    or computed jumps. This does not check the bounds of ordinary loads and stores,
	    and does not add any checks to the generated audio-processing code.
	*/
	static Result validatePortableDspPolicy(MIR_context_t ctx)
	{
		for (auto module = DLIST_HEAD(MIR_module_t, *MIR_get_module_list(ctx)); module != nullptr;
		     module = DLIST_NEXT(MIR_module_t, module))
			for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
			     item = DLIST_NEXT(MIR_item_t, item))
				if (item->item_type == MIR_func_item)
					for (auto insn = DLIST_HEAD(MIR_insn_t, item->u.func->insns); insn != nullptr;
					     insn = DLIST_NEXT(MIR_insn_t, insn))
					{
						if (insn->code == MIR_JMPI || insn->code == MIR_JRET)
							return Result::fail("Portable DSP policy rejects computed jumps");

						if (MIR_call_code_p(insn->code))
						{
							if (insn->nops < 2 || insn->ops[0].mode != MIR_OP_REF || insn->ops[0].u.ref == nullptr ||
							    insn->ops[0].u.ref->item_type != MIR_proto_item || insn->ops[1].mode != MIR_OP_REF ||
							    insn->ops[1].u.ref == nullptr)
								return Result::fail("Portable DSP policy rejects indirect calls");
							const auto target = insn->ops[1].u.ref->item_type;
							if (target != MIR_func_item && target != MIR_import_item)
								return Result::fail("Portable DSP policy rejects non-function call targets");
						}
					}

		return Result::ok();
	}
};
} // namespace mir_runtime
} // namespace snex
