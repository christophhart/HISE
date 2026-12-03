#include "PortableMirExporter.h"
#include "PortableMirSignature.h"
#include "PortableMirValidation.h"
#include <algorithm>

namespace snex::mir_runtime
{

juce::Result PortableMirExporter::write(const jit::JitObject& object, const juce::String& source,
	const juce::StringArray& optimizations, const juce::StringArray& includedLibraries,
	int numChannels, const juce::Array<jit::StaticFunctionPointer>& compilerFunctions,
	juce::MemoryBlock& artifact)
{
	using namespace juce;
	const auto* collection = dynamic_cast<const mir::MirFunctionCollection*>(object.getFunctionCollection());
	if (collection == nullptr || numChannels < 1)
		return Result::fail("Portable export requires a compiled MIR object and channel capacity");

	if (!collection->portabilityAudited)
		return Result::fail("Portable MIR violation: module was compiled without typed provenance");
	if (!collection->portabilityViolations.isEmpty())
		return Result::fail("Portable MIR violation: " + collection->portabilityViolations.joinIntoString("; "));

	// Generated wrappers in these libraries may contain process-specific pointer literals.
	for (const auto& library : includedLibraries)
		if (library == "data" || library == "container" || library == "wrap")
			return Result::fail("Portable MIR has not audited #include <" + library + "> for pointer literals");

	if (auto r = detail::validatePortableMir(collection->ctx); r.failed())
		return r;
	if (auto r = detail::validatePortableDspPolicy(collection->ctx); r.failed())
		return r;

	PortableMirArtifact::Metadata metadata;
	metadata.sourceHash = PortableMirArtifact::hashSource(source);
	metadata.optimizations = optimizations;
	metadata.includedLibraries = includedLibraries;
	metadata.numChannels = (uint32_t)numChannels;

	const auto nodeIds = scriptnode::NativeNodeFunctionMap::getRegisteredNodeIds();
	const auto modules = MIR_get_module_list(collection->ctx);
	for (auto module = DLIST_HEAD(MIR_module_t, *modules); module != nullptr;
		module = DLIST_NEXT(MIR_module_t, module))
	{
		for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
			item = DLIST_NEXT(MIR_item_t, item))
		{
			if (item->item_type == MIR_import_item)
			{
				const String label(MIR_item_name(collection->ctx, item));
				metadata.nativeImports.add(label);
				if (label == "Console" || label.startsWith("Console_"))
					return Result::fail("Portable MIR requires removal of Console calls");
				for (const auto& function : compilerFunctions)
					if (function.label == label && function.object != nullptr)
						return Result::fail("Portable MIR cannot serialize a bound object: " + label);

				for (const auto& nodeId : nodeIds)
				{
					String root = nodeId.replace("::", "_").replace("<", "_").replace(">", "_");
					if (label.startsWith(root + "_"))
					{
						const auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(nodeId);
						if (info != nullptr && info->functions.find(label) != info->functions.end())
						{
							const auto found = std::find_if(metadata.nodes.begin(), metadata.nodes.end(),
								[&](const auto& node) { return node.id == nodeId; });
							if (found == metadata.nodes.end())
								metadata.nodes.push_back({ nodeId, (uint32_t)info->size, (uint32_t)info->alignment });
							break;
						}
					}
				}
			}
			else if (item->item_type == MIR_func_item)
			{
				auto name = String(item->u.func->name).upToLastOccurrenceOf("_", false, false);
				const auto signature = detail::getMirSignature(item->u.func);
				if (name.isEmpty() || signature.isEmpty())
					return Result::fail("Unsupported portable MIR function signature: " + name);
				metadata.functions.push_back({ name, signature, String(item->u.func->name) });
			}
		}
	}

	if (metadata.functions.empty())
		return Result::fail("Portable MIR contains no callable functions");

	MemoryOutputStream layout;
	collection->globalData.writeToStream(layout);
	metadata.rootDataLayout = layout.getMemoryBlock();

	MemoryBlock binary;
	if (auto r = mir::MirCompiler::writeBinary(collection, binary); r.failed())
		return r;
	return PortableMirArtifact::write(metadata, binary, artifact);
}

} // namespace snex::mir_runtime
