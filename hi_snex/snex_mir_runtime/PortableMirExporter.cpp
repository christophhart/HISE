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
namespace mir_runtime
{
using namespace juce;
using namespace hise;

#if HISE_INCLUDE_SNEX_PREPROCESSOR
Result PortableMirRuntime::describeSource(const jit::JitObject& object, PortableMirArtifact::Metadata& metadata,
                                          std::map<String, void*>* addresses)
{
	const auto* collection = dynamic_cast<const mir::MirFunctionCollection*>(object.getFunctionCollection());
	if (collection == nullptr || !collection->portabilityAudited)
		return Result::fail("SNOB requires audited compiler provenance");

	metadata.nodeProperties = collection->nodePropertiesFromAst;
	// Use the typed root index, never internal helpers or member functions with a hidden receiver.
	// Match each overload to the actual emitted registers before publishing a callable ABI.
	for (auto module : collection->modules)
	{
		for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr; item = DLIST_NEXT(MIR_item_t, item))
		{
			if (item->item_type != MIR_func_item)
				continue;
			const String name(MIR_item_name(collection->ctx, item));
			auto found = collection->rootFunctions.find(name);
			if (found == collection->rootFunctions.end())
				continue;
			const auto& function = found->second;
			if (!function.id.isInGlobalNamespace())
				continue;
			const auto id = function.id.getIdentifier().toString();
			if (function.unsafeCallPath.isNotEmpty() && (id == "process" || id == "processFrame" ||
			    id == "handleHiseEvent" || id == "handleModulation" || id == "reset" || id.startsWith("setParameter")))
				return Result::fail("SNOB callback " + id + " must be realtime-safe: " + function.unsafeCallPath);
			using Signatures = PortableMirSignatureHelpers;
			auto abi = Signatures::getAbiSignature(function, false, -1);
			if (abi.isEmpty())
				continue;
			String registers = function.returnType.isValid()
			                   ? Signatures::getLoweringRegisterType(function.returnType) : String("void");
			StringArray args;
			for (const auto& arg : function.args)
				args.add(Signatures::getLoweringRegisterType(arg.typeInfo));
			registers << "(" << args.joinIntoString(",") << ")";
			if (registers != Signatures::getMirSignature(item->u.func) || item->u.func->machine_code == nullptr)
				return Result::fail("Unexpected SNOB root ABI: " + name);
			metadata.functions.push_back({ id, registers, abi, name });
			if (addresses != nullptr)
				addresses->emplace(name, item->u.func->machine_code);
		}
	}
	return Result::ok();
}
#endif

Result PortableMirExporter::write(jit::Compiler& compiler, const jit::JitObject& object, const String& source,
                                  const StringArray& optimizations, const StringArray& includedLibraries,
                                  int numChannels, MemoryBlock& artifact,
                                  const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables,
                                  const var& preprocessors,
                                  const std::vector<scriptnode::parameter::pod>& parameters,
                                  const String& preparedCode, const StringArray& runtimeIds)
{
#if HISE_INCLUDE_SNEX_PREPROCESSOR
	PortableMirArtifact::Metadata metadata;
	if (auto r = PortableMirRuntime::describeSource(object, metadata, nullptr); r.failed())
		return r;
	metadata.sourceHash = PortableMirArtifact::hashSource(source);
	metadata.optimizations = optimizations;
	metadata.includedLibraries = includedLibraries;
	metadata.runtimePreprocessors = runtimeIds;
	metadata.parameters = parameters;
	metadata.numChannels = (uint32)numChannels;
	if (!preprocessors.isVoid())
		metadata.preprocessors = preprocessors;
	for (const auto& cb : runtimeCallables)
	{
		const auto id = cb.classId.toString() + "::" + cb.methodName.toString();
		const auto signature = cb.callback.toSignature().getFunctionSignature(cb.methodName);
		metadata.callbacks.push_back({ {}, id, signature, {}, {}, cb.isDebugCall });
	}
	// A process-bound host object cannot be recreated from source without a binding contract.
	std::set<String> unbound;
	for (const auto& entry : compiler.getGlobalScope().getMap())
	{
		if (entry.object == nullptr)
			continue;
		const auto id = entry.signature.upToFirstOccurrenceOf("(", false, false).fromLastOccurrenceOf(" ", false, false);
		if (std::none_of(metadata.callbacks.begin(), metadata.callbacks.end(),
		                 [&](const auto& requirement) { return requirement.id == id; }))
			unbound.insert(id);
	}
	if (!unbound.empty())
	{
		String missing;
		std::function<void(const ValueTree&)> visit = [&](const ValueTree& node)
		{
			if (node.hasType("FunctionCall"))
			{
				const auto signature = node["Signature"].toString().upToFirstOccurrenceOf("(", false, false);
				const auto id = signature.fromLastOccurrenceOf(" ", false, false);
				if (unbound.count(id))
					missing = id;
			}
			for (auto child : node)
				visit(child);
		};
		visit(compiler.getAST());
		if (missing.isNotEmpty())
			return Result::fail("Unbound SNOB host function: " + missing);
	}
	const auto code = preparedCode.isEmpty() ? jit::Preprocessor::stripComments(compiler.getPreprocessedCode())
	                                         : preparedCode;
	String cleaned;
	jit::Preprocessor obfuscator(code);
	if (auto r = obfuscator.obfuscateVariables(compiler.getNamespaceHandler(), cleaned); r.failed())
		return r;
	return PortableMirArtifact::write(metadata, MemoryBlock(cleaned.toRawUTF8(), cleaned.getNumBytesAsUTF8()), artifact);
#else
	const auto* collection = dynamic_cast<const mir::MirFunctionCollection*>(object.getFunctionCollection());
	if (collection == nullptr || !collection->portabilityAudited)
		return Result::fail("Portable AST export: module lacks audited compiler provenance");
	try
	{
		auto input = mir::MirCompiler::createLoweringInput(
		    compiler.getAST(), compiler.getNamespaceHandler().createDataLayouts(), compiler.getFunctionMap());
		std::set<String> referencedCalls;
		std::function<void(const ValueTree&)> collectCalls = [&](const ValueTree& node)
		{
			if (node.hasType("FunctionCall"))
			{
				const auto key = node["Signature"].toString();
				referencedCalls.insert(key);
				referencedCalls.insert(input.getFunction(key).plainSignature);
			}
			for (auto child : node)
				collectCalls(child);
		};
		collectCalls(input.ast);
		for (const auto& callback : runtimeCallables)
		{
			String id = callback.classId.toString() + "::" + callback.methodName.toString();
			int matches = 0;
			for (const auto& function : compiler.getFunctionMap())
			{
				if (function.object == nullptr || !function.signature.contains(id) ||
				    referencedCalls.count(function.signature) == 0)
					continue;
				const auto descriptor = input.getFunction(function.signature);
				if (descriptor.id.toString() != id)
					continue;
				mir::RuntimeCallbackRequirement requirement;
				requirement.signatureKey = function.signature;
				requirement.id = id;
				requirement.signature = callback.callback.toSignature().getFunctionSignature(callback.methodName);
				requirement.receiverLabel = "snex_callback_receiver_" + String((int)input.runtimeCallbacks.size());
				input.runtimeCallbacks.emplace(function.signature, requirement);
				++matches;
			}
			if (matches > 1)
				return Result::fail("Ambiguous portable callback: " + id);
		}
		mir::LoweringInput extracted;
		if (auto result = mir::extractCompilerIndexHelpers(compiler, input, extracted); result.failed())
			return result;
		mir::LoweringInput normalized;
		if (auto result = PortableAst::prepareLoweringInput(extracted, normalized); result.failed())
			return result;
		PortableMirArtifact::Metadata metadata;
		String text;

		SnexCallableObjectBase::FunctionCollection fc;

		object.getFunctionCollection()->initialiseScriptnodeFunctions(fc);


		// Describe the code this portable conversion actually emits, including generated
		// index helpers. Reusing the original compiled object's function/import lists would
		// miss those changes. The loader independently derives the same lists before linking.
		if (auto result = PortableAst::lower(normalized, metadata, text); result.failed())
			return result;
		metadata.mirBinaryVersion = 0;
		metadata.sourceHash = PortableMirArtifact::hashSource(source);
		if (!preprocessors.isVoid())
			metadata.preprocessors = preprocessors;
		metadata.optimizations = optimizations;
		metadata.includedLibraries = includedLibraries;
		metadata.parameters = parameters;
		metadata.numChannels = (uint32)numChannels;
		metadata.nodeProperties = fc.nodeProperties;
		MemoryBlock payload;
		if (auto result = PortableAst::encodeLoweringInput(normalized, payload); result.failed())
			return result;
		return PortableMirArtifact::write(metadata, payload, artifact);
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
#endif
}

} // namespace mir_runtime
} // namespace snex
