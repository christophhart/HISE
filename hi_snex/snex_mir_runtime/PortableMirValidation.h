#pragma once

#include "../snex_mir/src/mir.h"

namespace snex::mir_runtime::detail
{

/** Structural checks shared by export and replay. Pointer provenance is audited during SNEX lowering.
 *  This does not certify arbitrary externally authored MIR as safe to execute.
 */
inline juce::Result validatePortableMir(MIR_context_t ctx)
{
	using namespace juce;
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

} // namespace snex::mir_runtime::detail
