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

Result PortableMirExporter::write(jit::Compiler& compiler, const jit::JitObject& object, const String& source,
                                  const StringArray& optimizations, const StringArray& includedLibraries,
                                  int numChannels, MemoryBlock& artifact,
                                  const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables,
                                  const var& preprocessors,
                                  const std::vector<scriptnode::parameter::pod>& parameters)
{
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
}

} // namespace mir_runtime
} // namespace snex
