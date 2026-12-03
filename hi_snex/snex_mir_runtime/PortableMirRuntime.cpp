#include "PortableMirRuntime.h"
#include "PortableMirSignature.h"
#include "PortableMirValidation.h"
#include "../snex_mir/src/mir-gen.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <map>

namespace snex::mir_runtime
{
namespace
{
using namespace juce;

struct BinaryReader
{
	const uint8_t* bytes = nullptr;
	size_t length = 0;
	size_t offset = 0;
};

thread_local BinaryReader* currentReader = nullptr;
thread_local const std::map<String, void*>* currentImports = nullptr;

int readMirByte(MIR_context_t)
{
	if (currentReader == nullptr || currentReader->offset == currentReader->length)
		return EOF;
	return currentReader->bytes[currentReader->offset++];
}

void MIR_NO_RETURN binaryError(MIR_error_type_t, const char* format, ...)
{
	char text[1024] = {};
	va_list args;
	va_start(args, format);
	std::vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	throw String(text);
}

void* resolveImport(const char* label)
{
	if (currentImports != nullptr)
	{
		auto it = currentImports->find(String(label));
		if (it != currentImports->end())
			return it->second;
	}

	throw String("Unresolved MIR import: ") + label;
}

} // namespace

struct PortableMirRuntime::State
{
	State() : ctx(MIR_init())
	{
		MIR_set_error_func(ctx, binaryError);
	}

	~State()
	{
		if (generatorStarted)
			MIR_gen_finish(ctx);
		// A failed MIR_read can leave an open function or module. Discard it without
		// violating MIR's non-returning error callback contract during destruction.
		_MIR_finish_incomplete(ctx);
	}

	MIR_context_t ctx = nullptr;
	bool generatorStarted = false;
	PortableMirArtifact::Metadata metadata;
	std::map<String, void*> imports;
	std::map<String, void*> functions;
};

PortableMirRuntime::PortableMirRuntime() = default;
PortableMirRuntime::~PortableMirRuntime() = default;

Result PortableMirRuntime::load(const MemoryBlock& artifact, int channelCapacity)
{
	PortableMirArtifact::Metadata metadata;
	MemoryBlock binary;
	if (auto r = PortableMirArtifact::read(artifact, metadata, binary); r.failed())
		return r;

	if (channelCapacity <= 0 || metadata.numChannels != (uint32_t)channelCapacity)
		return Result::fail("SNOB channel capacity mismatch");
	if (metadata.abiVersion != 1 || metadata.mirBinaryVersion != 1
		|| metadata.pointerSize != sizeof(void*))
		return Result::fail("SNOB MIR or native ABI version mismatch");
	if (!metadata.callables.empty())
		return Result::fail("Runtime callables need per-instance binding (Stage 4)");

	std::unique_ptr<State> next;
	try
	{
		next = std::make_unique<State>();
		next->metadata = std::move(metadata);
		static const auto fixedImports = []
		{
			scriptnode::NativeBuiltinFunctionMap builtins;
			builtins.registerStandardFunctions();
			return builtins.getEntries();
		}();
		next->imports = fixedImports;

		for (const auto& requirement : next->metadata.nodes)
		{
			const auto* node = scriptnode::NativeNodeFunctionMap::getNodeInfo(requirement.id);
			if (node == nullptr)
				return Result::fail("Unknown SNOB native node: " + requirement.id);
			if (node->size != requirement.size || node->alignment != requirement.alignment)
				return Result::fail("SNOB native node layout mismatch: " + requirement.id);
			for (const auto& entry : node->functions)
			{
				auto result = next->imports.emplace(entry);
				if (!result.second && result.first->second != entry.second)
					return Result::fail("Conflicting SNOB native import: " + entry.first);
			}
		}

		next->imports.emplace("PolyHandler_getVoiceIndexStatic_ip", (void*)Types::PolyHandler::getVoiceIndexStatic);
		next->imports.emplace("PolyHandler_getSizeStatic_ip", (void*)Types::PolyHandler::getSizeStatic);

		BinaryReader reader { static_cast<const uint8_t*>(binary.getData()), binary.getSize(), 0 };
		currentReader = &reader;
		try
		{
			MIR_read_with_func(next->ctx, readMirByte);
		}
		catch (...)
		{
			currentReader = nullptr;
			throw;
		}
		currentReader = nullptr;

		if (auto r = detail::validatePortableMir(next->ctx); r.failed())
			return r;
		if (auto r = detail::validatePortableDspPolicy(next->ctx); r.failed())
			return r;

		StringArray actualImports;
		for (auto module = DLIST_HEAD(MIR_module_t, *MIR_get_module_list(next->ctx)); module != nullptr;
			module = DLIST_NEXT(MIR_module_t, module))
		{
			for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
				item = DLIST_NEXT(MIR_item_t, item))
			{
				if (item->item_type == MIR_import_item)
				{
					String label(MIR_item_name(next->ctx, item));
					actualImports.add(label);
					if (label == "Console")
						return Result::fail("SNOB requires Console; export with NoDebugCalls");
					if (next->imports.find(label) == next->imports.end())
						return Result::fail("Missing SNOB native import: " + label);
				}

			}
			MIR_load_module(next->ctx, module);
		}

		if (actualImports.size() != next->metadata.nativeImports.size())
			return Result::fail("SNOB import list does not match the MIR binary");
		for (auto label : actualImports)
			if (!next->metadata.nativeImports.contains(label))
				return Result::fail("Unlisted SNOB native import: " + label);

		MIR_gen_init(next->ctx);
		next->generatorStarted = true;
		MIR_gen_set_optimize_level(next->ctx, 3);
		currentImports = &next->imports;
		try
		{
			MIR_link(next->ctx, MIR_set_gen_interface, resolveImport);
		}
		catch (...)
		{
			currentImports = nullptr;
			throw;
		}
		currentImports = nullptr;

		for (auto module = DLIST_HEAD(MIR_module_t, *MIR_get_module_list(next->ctx)); module != nullptr;
			module = DLIST_NEXT(MIR_module_t, module))
			for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
				item = DLIST_NEXT(MIR_item_t, item))
				if (item->item_type == MIR_func_item)
				{
					auto name = String(item->u.func->name).upToLastOccurrenceOf("_", false, false);
					if (name.isEmpty() || MIR_gen(next->ctx, item) == nullptr)
						return Result::fail("Cannot generate SNOB function: " + name);
					auto inserted = next->functions.emplace(String(item->u.func->name), item->u.func->machine_code);
					if (!inserted.second)
						return Result::fail("Duplicate SNOB MIR function: " + name);
					auto found = std::find_if(next->metadata.functions.begin(), next->metadata.functions.end(),
						[&](const auto& f) { return f.mirName == item->u.func->name; });
					if (found == next->metadata.functions.end() || found->id != name
						|| found->signature != detail::getMirSignature(item->u.func))
						return Result::fail("SNOB function signature mismatch: " + name);
				}

		if (next->functions.size() != next->metadata.functions.size())
			return Result::fail("SNOB function list does not match the MIR binary");
		MIR_gen_finish(next->ctx);
		next->generatorStarted = false;
	}
	catch (const String& error)
	{
		currentReader = nullptr;
		currentImports = nullptr;
		return Result::fail(error);
	}

	state = std::move(next);
	return Result::ok();
}

void* PortableMirRuntime::findFunction(const String& name) const
{
	if (state != nullptr)
	{
		const PortableMirArtifact::ExportedFunction* match = nullptr;
		for (const auto& function : state->metadata.functions)
			if (function.id == name)
			{
				if (match != nullptr)
					return nullptr; // An overloaded entry needs an explicit signature API.
				match = &function;
			}
		if (match != nullptr)
		{
			auto it = state->functions.find(match->mirName);
			if (it != state->functions.end())
				return it->second;
		}
	}
	return nullptr;
}

const PortableMirArtifact::Metadata* PortableMirRuntime::getMetadata() const
{
	return state != nullptr ? &state->metadata : nullptr;
}

} // namespace snex::mir_runtime
