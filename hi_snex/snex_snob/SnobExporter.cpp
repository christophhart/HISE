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

Result Exporter::write(jit::Compiler& compiler, const jit::JitObject& object, const String& source,
                                  const StringArray& optimizations, const StringArray& includedLibraries,
                                  int numChannels, MemoryBlock& artifact,
                                  const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables,
                                  const var& preprocessors,
                                  const std::vector<scriptnode::parameter::pod>& parameters,
                                  const String& preparedCode, const StringArray& runtimeIds,
                                  const StringArray& parameterUnits)
{
	Artifact::Metadata metadata;
	if (auto r = Runtime::describeSource(object, metadata, nullptr); r.failed())
		return r;
	metadata.wrappedTemplateNode = compiler.wrapsTemplateNode();
	metadata.sourceHash = Artifact::hashSource(source);
	metadata.optimizations = optimizations;
	metadata.includedLibraries = includedLibraries;
	metadata.runtimePreprocessors = runtimeIds;
	metadata.parameters = parameters;
	metadata.parameterUnits = parameterUnits;
	metadata.parameterEnums = compiler.getNamespaceHandler().parameterEnums;
	metadata.numChannels = (uint32)numChannels;
	if (!preprocessors.isVoid())
		metadata.preprocessors = preprocessors;
	for (const auto& cb : runtimeCallables)
	{
		const auto id = cb.classId.toString() + "::" + cb.methodName.toString();
		const auto signature = cb.callback.toSignature().getFunctionSignature(cb.methodName);
		metadata.callbacks.push_back({ id, signature, cb.isDebugCall });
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
	metadata.projectDependencies = obfuscator.projectNodeIds();
	if (auto r = obfuscator.obfuscateVariables(compiler.getNamespaceHandler(), cleaned); r.failed())
		return r;
	return Artifact::write(metadata, MemoryBlock(cleaned.toRawUTF8(), cleaned.getNumBytesAsUTF8()), artifact);
}

} // namespace snob
} // namespace snex
