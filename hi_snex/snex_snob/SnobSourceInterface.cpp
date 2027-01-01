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

namespace snex
{
namespace snob
{
using namespace juce;
using namespace hise;

extern "C" void snex_mir_code_bytes(MIR_context_t ctx, size_t* used, size_t* reserved);

Runtime::Program Runtime::shareableProgram(const jit::JitObject& object)
{
	if (auto* collection = dynamic_cast<const mir::MirFunctionCollection*>(object.getFunctionCollection()))
		if (collection->program->eligible)
			return collection->program;
	return {};
}

Result Runtime::instantiateProgram(const Program& program, jit::JitObject& object)
{
	jit::FunctionCollectionBase::Ptr next;
	auto result = mir::MirFunctionCollection::instantiateProgram(program, next);
	if (result.wasOk())
		object = jit::JitObject(next.get());
	return result;
}

Runtime::ProgramMemory Runtime::measureProgram(const jit::JitObject& object)
{
	ProgramMemory result;
	if (auto* collection = dynamic_cast<const mir::MirFunctionCollection*>(object.getFunctionCollection()))
	{
		const auto& program = *collection->program;
		snex_mir_code_bytes(program.ctx, &result.codeUsed, &result.codeReserved);
		result.rootBytes = program.layout.initialBytes.getSize();
	}
	return result;
}

Result Runtime::describeSource(const jit::JitObject& object, Artifact::Metadata& metadata,
                               std::map<String, BoundFunction>* bindings)
{
	const auto* collection = dynamic_cast<const mir::MirFunctionCollection*>(object.getFunctionCollection());
	if (collection == nullptr || !collection->program->hasTypedProvenance)
		return Result::fail("SNOB requires audited compiler provenance");

	const auto& program = *collection->program;
	metadata.nodeProperties = program.nodePropertiesFromAst;
	// Use the typed root index, never internal helpers or member functions with a hidden receiver.
	// Match each overload to the actual emitted registers before publishing a callable ABI.
	for (auto module : program.modules)
	{
		for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr; item = DLIST_NEXT(MIR_item_t, item))
		{
			if (item->item_type != MIR_func_item)
				continue;
			const String name(MIR_item_name(program.ctx, item));
			auto found = program.rootFunctions.find(name);
			if (found == program.rootFunctions.end())
				continue;
			const auto& function = found->second;
			if (!function.id.isInGlobalNamespace())
				continue;
			const auto id = function.id.getIdentifier().toString();
			if (function.unsafeCallPath.isNotEmpty() && (id == "process" || id == "processFrame" ||
			    id == "handleHiseEvent" || id == "handleModulation" || id == "reset" || id.startsWith("setParameter") ||
			    SnexCallableObjectBase::FunctionCollection::isCableFunction(id)))
				return Result::fail("SNOB callback " + id + " must be realtime-safe: " + function.unsafeCallPath);
			using Signatures = SignatureHelpers;
			auto abi = Signatures::getAbiSignature(function);
			if (abi.isEmpty())
				continue;
			String registers = function.returnType.isValid()
			                   ? Signatures::getLoweringRegisterType(function.returnType) : String("void");
			StringArray args;
			for (const auto& arg : function.args)
				args.add(Signatures::getLoweringRegisterType(arg.typeInfo));
			registers << "(" << args.joinIntoString(",") << ")";
			if (registers != Signatures::getRootMirSignature(item->u.func) || item->u.func->machine_code == nullptr)
				return Result::fail("Unexpected SNOB root ABI: " + name);

			// Use the same overload-specific key as MirFunctionCollection::getFunction().
			auto entry = collection->functionMap.find(name.upToLastOccurrenceOf("_", false, false));
			if (entry == collection->functionMap.end() || entry->second.object == nullptr ||
			    entry->second.function != item->u.func->machine_code)
				return Result::fail("Missing SNOB root binding: " + name);

			metadata.functions.push_back({ id, registers, abi, name });
			if (bindings != nullptr)
				bindings->emplace(name, BoundFunction{ entry->second.object, entry->second.function });
		}
	}
	return Result::ok();
}

} // namespace snob
} // namespace snex
