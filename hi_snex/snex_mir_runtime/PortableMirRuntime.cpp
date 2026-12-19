#include "PortableMirRuntime.h"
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

#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_INCLUDE_SNEX_PREPROCESSOR
#include "SnobSourceRuntime.cpp"
#else
struct PortableMirRuntime::Helpers
{
	static void MIR_NO_RETURN jitError(MIR_error_type_t, const char* format, ...)
	{
		char text[1024] = {};
		va_list args;

		va_start(args, format);
		std::vsnprintf(text, sizeof(text), format, args);
		va_end(args);
		throw String(text);
	}

	static Result decodeAndLower(const MemoryBlock& artifact, int channelCapacity,
	                             PortableMirArtifact::Metadata& metadata, mir::LoweringInput& input, String& text)
	{
		MemoryBlock payload;
		if (auto r = PortableMirArtifact::read(artifact, metadata, payload); r.failed())
			return r;

		if (metadata.formatVersion != PortableMirArtifact::FormatVersion)
			return Result::fail("Unsupported SNOB format; only portable AST artifacts are accepted");
		if (auto result = PortableAst::decodeLoweringInput(payload, input); result.failed())
			return result;
		if (channelCapacity <= 0 || metadata.numChannels != (uint32)channelCapacity)
			return Result::fail("SNOB channel capacity mismatch");
		if (metadata.abiVersion != 1 || metadata.mirBinaryVersion != 0 || metadata.pointerSize != sizeof(void*))
			return Result::fail("SNOB native ABI version mismatch");
		PortableMirArtifact::Metadata derived;
		if (auto result = PortableAst::lower(input, derived, text); result.failed())
			return result;
		if (metadata.nativeImports != derived.nativeImports || metadata.functions.size() != derived.functions.size() ||
		    metadata.nodes.size() != derived.nodes.size() || metadata.callbacks.size() != derived.callbacks.size())
			return Result::fail("SNOB metadata does not match shared lowering input");

		for (size_t i = 0; i < metadata.functions.size(); ++i)
		{
			const auto& a = metadata.functions[i];
			const auto& b = derived.functions[i];
			if (a.id != b.id || a.mirSignature != b.mirSignature || a.abiSignature != b.abiSignature || a.mirName != b.mirName)
				return Result::fail("SNOB function metadata mismatch");
		}

		for (size_t i = 0; i < metadata.callbacks.size(); ++i)
		{
			const auto& a = metadata.callbacks[i];
			const auto& b = derived.callbacks[i];
			if (a.signatureKey != b.signatureKey || a.id != b.id || a.signature != b.signature ||
			    a.receiverLabel != b.receiverLabel || a.functionLabel != b.functionLabel)
				return Result::fail("SNOB callback metadata mismatch");
		}

		for (size_t i = 0; i < metadata.nodes.size(); ++i)
			if (metadata.nodes[i].id != derived.nodes[i].id)
				return Result::fail("SNOB native factory metadata mismatch");
		return Result::ok();
	}
};

struct PortableMirRuntime::State
{
	State() : ctx(MIR_init())
	{
		MIR_set_error_func(ctx, Helpers::jitError);
	}

	~State()
	{
		// Objects use placement construction in MIR-owned storage. Destroy them before freeing the module.
		for (auto object = nativeObjects.rbegin(); object != nativeObjects.rend(); ++object)
			if (object->constructed)
				object->info->destruct(object->storage);
		if (generatorStarted)
			MIR_gen_finish(ctx);
		// A failed MIR scan can leave an open function or module. Discard it without
		// violating MIR's non-returning error callback contract during destruction.
		_MIR_finish_incomplete(ctx);
	}

	MIR_context_t ctx = nullptr;
	bool generatorStarted = false;
	PortableMirArtifact::Metadata metadata;
	std::map<String, void*> imports;
	std::map<String, void*> functions;
	std::vector<std::unique_ptr<Callable>> callbackReceivers;

	struct NativeObject
	{
		void* storage = nullptr;
		const scriptnode::NativeNodeInfo* info = nullptr;
		bool constructed = false;
	};

	std::vector<NativeObject> nativeObjects;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(State)
};

PortableMirRuntime::PortableMirRuntime() = default;
PortableMirRuntime::~PortableMirRuntime() = default;

Result PortableMirRuntime::validate(const MemoryBlock& artifact, int channelCapacity,
                                    PortableMirArtifact::Metadata* output)
{
	PortableMirArtifact::Metadata metadata;
	mir::LoweringInput input;
	String text;
	auto result = Helpers::decodeAndLower(artifact, channelCapacity, metadata, input, text);
	if (result.wasOk() && output != nullptr)
		*output = std::move(metadata);
	return result;
}

Result PortableMirRuntime::load(const MemoryBlock& artifact, int channelCapacity)
{
	return load(artifact, channelCapacity, {});
}

Result PortableMirRuntime::load(const MemoryBlock& artifact, int channelCapacity,
                                const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables)
{
	PortableMirArtifact::Metadata metadata;
	mir::LoweringInput input;
	String text;
	if (auto result = Helpers::decodeAndLower(artifact, channelCapacity, metadata, input, text); result.failed())
		return result;

	if (!enableDebugCalls)
	{
		StringArray debugSignatures;
		for (const auto& requirement : metadata.callbacks)
		{
			const SnexCallableObjectBase::RuntimeCallable* match = nullptr;
			for (const auto& callable : runtimeCallables)
				if (callable.classId.toString() + "::" + callable.methodName.toString() == requirement.id)
				{
					if (match != nullptr ||
					    callable.callback.toSignature().getFunctionSignature(callable.methodName) != requirement.signature)
						return Result::fail("Ambiguous or mismatched SNOB callback: " + requirement.id);
					match = &callable;
				}
			if (match == nullptr)
				return Result::fail("Missing SNOB callback: " + requirement.id);
			if (match->isDebugCall)
			{
				if (match->callback.returnType != Types::ID::Void ||
				    input.getFunction(requirement.signatureKey).returnType.getType() != Types::ID::Void)
					return Result::fail("Debug SNOB callback must return void: " + requirement.id);
				debugSignatures.addIfNotAlreadyThere(requirement.signatureKey);
			}
		}

		if (!debugSignatures.isEmpty())
		{
			input.ast = input.ast.createCopy();
			std::function<void(ValueTree)> stripCalls = [&](ValueTree node)
			{
				for (int i = node.getNumChildren(); --i >= 0;)
				{
					auto child = node.getChild(i);
					if (child.hasType("FunctionCall") &&
					    debugSignatures.contains(child["Signature"].toString()))
					{
						node.removeChild(i, nullptr);
						node.addChild(ValueTree("Noop"), i, nullptr);
					}
					else
						stripCalls(child);
				}
			};
			stripCalls(input.ast);
			for (auto it = input.runtimeCallbacks.begin(); it != input.runtimeCallbacks.end();)
				if (debugSignatures.contains(it->first))
					it = input.runtimeCallbacks.erase(it);
				else
					++it;

			PortableMirArtifact::Metadata stripped;
			if (auto result = PortableAst::lower(input, stripped, text); result.failed())
				return result;
			stripped.formatVersion = metadata.formatVersion;
			stripped.numChannels = metadata.numChannels;
			stripped.abiVersion = metadata.abiVersion;
			stripped.mirBinaryVersion = metadata.mirBinaryVersion;
			stripped.pointerSize = metadata.pointerSize;
			stripped.sourceHash = metadata.sourceHash;
			stripped.preprocessors = metadata.preprocessors;
			stripped.nodeProperties = metadata.nodeProperties;
			stripped.parameters = std::move(metadata.parameters);
			stripped.optimizations = metadata.optimizations;
			stripped.includedLibraries = metadata.includedLibraries;
			metadata = std::move(stripped);
		}
	}

	return loadInternal(std::move(metadata), channelCapacity, text, input, &runtimeCallables);
}

std::pair<Result, PortableMirArtifact::Metadata> PortableMirRuntime::parseMetadata(const MemoryBlock& artifact, int channelCapacity)
{
	PortableMirArtifact::Metadata metadata;
	mir::LoweringInput input;
	String text;
	
	auto result = Helpers::decodeAndLower(artifact, channelCapacity, metadata, input, text); 
	
	if (result.failed())
		return { result, {} };


	return { result, std::move(metadata) };
}

Result PortableMirRuntime::loadInternal(PortableMirArtifact::Metadata metadata, int channelCapacity,
                                        const String& mirText, const mir::LoweringInput& input,
                                        const SnexCallableObjectBase::RuntimeCallableList* runtimeCallables)
{
	if (channelCapacity <= 0 || metadata.numChannels != (uint32_t)channelCapacity)
		return Result::fail("SNOB channel capacity mismatch");
	if (metadata.abiVersion != 1 || metadata.mirBinaryVersion != 0 || metadata.pointerSize != sizeof(void*))
		return Result::fail("SNOB MIR or native ABI version mismatch");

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
		const PortableFFT* fft = nullptr;
		const auto analysisImports = PortableAnalysis::imports(input);
		for (const auto& label : next->metadata.nativeImports)
		{
			const auto& heapImports = mir::MirDescriptorHelpers::getHeapImports();
			if (auto entry = heapImports.find(label); entry != heapImports.end())
			{
				next->imports.insert(*entry);
				continue;
			}
			if (auto entry = analysisImports.find(label); entry != analysisImports.end())
			{
				next->imports.insert(*entry);
				continue;
			}
			if (!label.startsWith("FFT"))
				continue;
			const auto& registry = PortableFFT::get();
			auto found = registry.imports.find(label);
			if (found != registry.imports.end())
			{
				fft = &registry;
				next->imports.insert(*found);
			}
		}
		auto placements = PortableInlineRoots::collect(input, next->metadata.nativeImports, fft);

		for (const auto& requirement : next->metadata.nodes)
		{
			const auto* node = scriptnode::NativeNodeFunctionMap::getNodeInfo(requirement.id);
			if (node == nullptr)
				return Result::fail("Unknown SNOB native node: " + requirement.id);

			for (const auto& entry : node->functions)
			{
				auto result = next->imports.emplace(entry);
				if (!result.second && result.first->second != entry.second)
					return Result::fail("Conflicting SNOB native import: " + entry.first);
			}
		}

		next->imports.emplace("PolyHandler_getVoiceIndexStatic_ip", (void*)Types::PolyHandler::getVoiceIndexStatic);
		next->imports.emplace("PolyHandler_getSizeStatic_ip", (void*)Types::PolyHandler::getSizeStatic);

		for (const auto& requirement : next->metadata.callbacks)
		{
			const SnexCallableObjectBase::RuntimeCallable* match = nullptr;
			if (runtimeCallables != nullptr)
				for (const auto& callable : *runtimeCallables)
					if (callable.classId.toString() + "::" + callable.methodName.toString() == requirement.id)
					{
						if (match != nullptr ||
						    callable.callback.toSignature().getFunctionSignature(callable.methodName) != requirement.signature)
							return Result::fail("Ambiguous or mismatched SNOB callback: " + requirement.id);
						match = &callable;
					}
			if (match == nullptr || !match->callback.callback)
				return Result::fail("Missing SNOB callback: " + requirement.id);
			auto thunk = match->callback.getNativeFunctionPointer();
			if (thunk == nullptr)
				return Result::fail("Unsupported SNOB callback signature: " + requirement.id);
			next->callbackReceivers.push_back(std::make_unique<Callable>(match->callback));
			if (!next->imports.emplace(requirement.receiverLabel, next->callbackReceivers.back().get()).second)
				return Result::fail("Conflicting SNOB callback receiver: " + requirement.id);
			if (!next->imports.emplace(requirement.functionLabel, thunk).second)
				return Result::fail("Conflicting SNOB callback function: " + requirement.id);
		}

		MIR_scan_string(next->ctx, mirText.toRawUTF8());

		if (auto r = PortableMirValidationHelpers::validatePortableMir(next->ctx); r.failed())
			return r;
		if (auto r = PortableMirValidationHelpers::validatePortableDspPolicy(next->ctx); r.failed())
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
					if (next->imports.find(label) == next->imports.end() &&
					    input.nativeObjects.count(label) == 0)
						return Result::fail("Missing SNOB native import: " + label);
				}
			}

			MIR_load_module(next->ctx, module);
		}

		if (!input.nativeObjects.empty())
		{
			for (const auto& object : input.nativeObjects)
			{
				const auto& id = object.first;
				const auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(object.second);
				if (info == nullptr || info->construct == nullptr || info->destruct == nullptr)
					return Result::fail("Missing registered native lifecycle wrappers");
				// The emitter reserves alignment slack in module-owned storage. Align using
				// this host's C++ node description, not sizes supplied by the file. Keeping
				// the instance in the module also keeps native receivers in JIT-owned memory.
				void* storage = nullptr;
				for (auto module = DLIST_HEAD(MIR_module_t, *MIR_get_module_list(next->ctx)); module != nullptr;
				     module = DLIST_NEXT(MIR_module_t, module))
					for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
					     item = DLIST_NEXT(MIR_item_t, item))

						if (item->item_type == MIR_bss_item && String(MIR_item_name(next->ctx, item)) ==
						                                           mir::MirDescriptorHelpers::getNativeStorageLabel(id))
						{
							storage = item->addr;
							auto space = (size_t)item->u.bss->len;
							if (std::align(info->alignment, info->size, storage, space) == nullptr)
								storage = nullptr;
						}

				if (storage == nullptr || !next->imports.emplace(id, storage).second)
					return Result::fail("Native object has no aligned JIT root allocation");
				next->nativeObjects.push_back({storage, info, false});
			}
		}

		if (actualImports.size() != next->metadata.nativeImports.size())
			return Result::fail("SNOB import list does not match the MIR binary");
		for (auto label : actualImports)
			if (!next->metadata.nativeImports.contains(label))
				return Result::fail("Unlisted SNOB native import: " + label);

		MIR_gen_init(next->ctx);
		next->generatorStarted = true;
		MIR_gen_set_optimize_level(next->ctx, 3);
		mir::ScopedMirImportResolver resolver(next->imports);

		MIR_link(next->ctx, MIR_set_gen_interface, mir::ScopedMirImportResolver::resolve);

		struct Root { void* address; size_t extent; };
		std::map<String, Root> roots;
		for (auto module = DLIST_HEAD(MIR_module_t, *MIR_get_module_list(next->ctx)); module != nullptr;
		     module = DLIST_NEXT(MIR_module_t, module))
			for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
			     item = DLIST_NEXT(MIR_item_t, item))
				if (!placements.empty() && item->item_type == MIR_data_item && item->u.data->name)
				{
					Root root { item->addr, mir::MirDescriptorHelpers::getDataExtent(next->ctx, item) };
					if (!roots.emplace(String(item->u.data->name), root).second)
						return Result::fail("Duplicate portable MIR data root");
				}
				else if (item->item_type == MIR_func_item)
				{
					auto name = String(item->u.func->name).upToLastOccurrenceOf("_", false, false);
					if (name.isEmpty() || MIR_gen(next->ctx, item) == nullptr)
						return Result::fail("Cannot generate SNOB function: " + name);
					auto inserted = next->functions.emplace(String(item->u.func->name), item->u.func->machine_code);
					if (!inserted.second)
						return Result::fail("Duplicate SNOB MIR function: " + name);
					auto found = std::find_if(next->metadata.functions.begin(), next->metadata.functions.end(),
					                          [&](const auto& f)
					                          {
						                          return f.mirName == item->u.func->name;
					                          });
					if (found == next->metadata.functions.end() ||
					    found->mirSignature != PortableMirSignatureHelpers::getMirSignature(item->u.func))
						return Result::fail("SNOB function signature mismatch: " + name);
				}

		if (next->functions.size() != next->metadata.functions.size())
			return Result::fail("SNOB function list does not match the MIR binary");
		MIR_gen_finish(next->ctx);
		next->generatorStarted = false;

		// Inline native objects live inside ordinary MIR data, not separate native-node BSS allocations.
		for (const auto& p : placements)
		{
			auto found = roots.find(p.root);
			if (found == roots.end() || !found->second.address)
				return Result::fail("Missing portable native root: " + p.root);
			auto extent = found->second.extent;
			if (p.offset > extent || p.info->size > extent - p.offset)
				return Result::fail("Invalid portable native root extent: " + p.root);
			auto address = static_cast<char*>(found->second.address) + p.offset;
			if (reinterpret_cast<uintptr_t>(address) % p.info->alignment != 0)
				return Result::fail("Misaligned portable native root: " + p.root);
			next->nativeObjects.push_back({address, p.info, false});
		}

		// Check repeated owners without quadratic comparisons or changing construction order.
		if (!placements.empty())
		{
			std::vector<std::pair<uintptr_t, size_t>> ranges;
			ranges.reserve(next->nativeObjects.size());
			for (const auto& object : next->nativeObjects)
				ranges.emplace_back(reinterpret_cast<uintptr_t>(object.storage), object.info->size);
			std::sort(ranges.begin(), ranges.end());
			for (size_t i = 1; i < ranges.size(); ++i)
				if (ranges[i].first - ranges[i - 1].first < ranges[i - 1].second)
					return Result::fail("Overlapping portable native roots");
		}

		for (auto& object : next->nativeObjects)
		{
			object.info->construct(object.storage);
			object.constructed = true;
		}
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
	catch (...)
	{
		return Result::fail("Native initialization failed");
	}

	// Keep the old code/data alive until linking, generation and all native constructors
	// have succeeded. Callers may retain function pointers when a replacement load fails.
	state = std::move(next);
	return Result::ok();
}

#endif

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

void* PortableMirRuntime::findFunction(const String& name, const String& abiSignature) const
{
	if (state == nullptr || abiSignature.isEmpty())
		return nullptr;

	const PortableMirArtifact::ExportedFunction* match = nullptr;
	for (const auto& function : state->metadata.functions)
		if (function.id == name && function.abiSignature == abiSignature)
		{
			if (match != nullptr)
				return nullptr;
			match = &function;
		}

	if (match != nullptr)
	{
		auto it = state->functions.find(match->mirName);
		if (it != state->functions.end())
			return it->second;
	}

	return nullptr;
}

const PortableMirArtifact::Metadata* PortableMirRuntime::getMetadata() const
{
	return state != nullptr ? &state->metadata : nullptr;
}



PortableMirExpression::PortableMirExpression(const MemoryBlock& snobData, const UriLocation& baseLocation, UriErrorLogger* logger) :
	ExpressionBase(baseLocation)
{
	auto ok = rt.validate(snobData, 1);

	if (!ok.wasOk() && logger != nullptr)
	{
		auto e = UriError::fromResult(ok, nullptr);
		e.fillLocation(baseLocation);
		logger->logUriError(UriError::SourceType::Compilation, e);
		return;
	}

	ok = rt.load(snobData, 1);

	if (!ok.wasOk() && logger != nullptr)
	{
		auto e = UriError::fromResult(ok, nullptr);
		e.fillLocation(baseLocation);
		logger->logUriError(UriError::SourceType::Compilation, e);
		return;
	}

	functionPtr = rt.findFunction("get");

	if (auto mt = rt.getMetadata())
	{
		if (!mt->functions.empty())
		{
			auto fd = rt.getMetadata()->functions.front();
			auto sig = Callable::parseSignature(fd.abiSignature);
			valueType = sig.returnType;

			if (valueType == Types::ID::Float)
			{
				processFunctionPtr = rt.findFunction("process");

				if (processFunctionPtr == nullptr)
				{
					functionPtr = nullptr;
					valueType = Types::ID::Void;
				}
			}
		}
	}
}

double PortableMirExpression::getValueUnchecked(double input) const
{
	auto typed = reinterpret_cast<double(*)(double)>(functionPtr);
	return typed(input);
}

float PortableMirExpression::getFloatValueWithInputUnchecked(float input, float value) const
{
	auto typed = reinterpret_cast<float(*)(float, float)>(functionPtr);
	return typed(input, value);
}

void PortableMirExpression::processUnchecked(dyn<float>& data, float value) const
{
	auto typed = reinterpret_cast<void(*)(void*, float)>(processFunctionPtr);
	typed(&data, value);
}

bool PortableMirExpression::isValid() const { return functionPtr != nullptr; }

std::pair<Result, MemoryBlock> PortableMirExpression::exportSnob(const String& expression, Types::ID valueType)
{
#if HISE_INCLUDE_SNEX
	juce::String code = wrapInFunctionCall(expression, valueType);

	GlobalScope memory;

	for (auto s : snex::jit::OptimizationIds::Helpers::getAllIds())
		memory.addOptimization(s);

	snex::jit::Compiler c(memory);
	c.setUseInterpreter(false);
	auto object = c.compileJitObject(code);

	auto r = c.getCompileResult();

	if (!r.wasOk())
		return { r, MemoryBlock() };

	const StringArray optimizations;
	const StringArray includedLibraries;
	int numChannels = 1;
	MemoryBlock artifact;
	const SnexCallableObjectBase::RuntimeCallableList runtimeCallables;

	auto ok = PortableMirExporter::write(c, object, code, optimizations, includedLibraries, numChannels, artifact, runtimeCallables);

	return { ok, artifact };
#else
	return { Result::fail("Can't export SNOB without SNEX compiler"), MemoryBlock() };
#endif
}

} // namespace mir_runtime
} // namespace snex
