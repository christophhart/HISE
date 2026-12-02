#pragma once

#include "../snex_mir/src/mir.h"
#include <limits>

namespace snex::mir_runtime::detail
{

/** Reject process addresses and host-dependent values before binary export or linking. */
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
					if (data->el_type == MIR_T_I64
						&& (reinterpret_cast<int64_t*>(data->u.els)[i] < std::numeric_limits<int32_t>::min()
							|| reinterpret_cast<int64_t*>(data->u.els)[i] > std::numeric_limits<int32_t>::max()))
						return Result::fail("Portable MIR contains nonportable 64-bit integer data");
					if (data->el_type == MIR_T_U64
						&& reinterpret_cast<uint64_t*>(data->u.els)[i] > std::numeric_limits<uint32_t>::max())
						return Result::fail("Portable MIR contains nonportable 64-bit unsigned data");
				}
			}
			else if (item->item_type == MIR_func_item)
			{
				for (auto insn = DLIST_HEAD(MIR_insn_t, item->u.func->insns); insn != nullptr;
					insn = DLIST_NEXT(MIR_insn_t, insn))
					for (unsigned int i = 0; i < insn->nops; ++i)
					{
						const auto& op = insn->ops[i];
						// SNEX integers are 32-bit; a wider literal may be an inlined address.
						if ((op.mode == MIR_OP_INT && (op.u.i < std::numeric_limits<int32_t>::min()
							|| op.u.i > std::numeric_limits<int32_t>::max()))
							|| (op.mode == MIR_OP_UINT && op.u.u > std::numeric_limits<uint32_t>::max())
							|| op.mode == MIR_OP_LDOUBLE)
							return Result::fail("Portable MIR contains a nonportable integer or long double literal");
					}
			}
		}
	return Result::ok();
}

} // namespace snex::mir_runtime::detail
