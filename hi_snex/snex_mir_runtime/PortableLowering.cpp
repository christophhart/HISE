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

struct PortableAst::Helpers
{
	static void MIR_NO_RETURN loweringError(MIR_error_type_t, const char* format, ...)
	{
		char text[1024] = {};
		va_list args;

		va_start(args, format);
		std::vsnprintf(text, sizeof(text), format, args);
		va_end(args);
		throw String(text);
	}

	struct LoweringContext
	{
		LoweringContext() : ctx(MIR_init())
		{
			MIR_set_error_func(ctx, loweringError);
		}

		~LoweringContext()
		{
			_MIR_finish_incomplete(ctx);
		}

		MIR_context_t ctx;
	};

	// Only constant offsets with a known backing declaration can be checked here.
	// The address must start inside that allocation, but this does not account for the
	// width of a later access, dynamic indices, or pointers returned by other functions.
	// Do not treat this limited check as a general guarantee of safe memory access.
	static void checkMemoryStarts(const mir::LoweringInput& input)
	{
		std::map<String, int64> allocations;
		auto key = [](const String& type, const String& id)
		{
			return type + " " + id;
		};

		for (const auto& object : input.nativeObjects)
		{
			const auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(object.second);
			if (info == nullptr)
				throw String("Portable lowering: unknown native allocation");
			allocations.emplace(key(object.second, object.first), (int64)info->size);
		}

		std::function<void(const ValueTree&)> collect = [&](const ValueTree& node)
		{
			if (node.hasType("ComplexTypeDefinition"))
				for (const auto& id : StringArray::fromTokens(node["Ids"].toString(), ",", ""))
					if (id.trim().isNotEmpty())
						allocations.emplace(key(input.getType(node["Type"]).complexId.toString(), id.trim()),
						                    jmax(int64(1), (int64)node["NumBytes"]));
			for (const auto& child : node)
				collect(child);
		};

		collect(input.ast);
		std::function<int64(const ValueTree&)> remaining = [&](const ValueTree& node) -> int64
		{
			if (node.hasType("VariableReference"))
			{
				const auto use = input.getType(node["Symbol"]);
				const auto type = use.complexId.toString();
				auto found = allocations.find(key(type, use.symbolId.toString()));
				if (found == allocations.end())
					found =
					    allocations.find(key(type, mir::MirDescriptorHelpers::getMangledMirIdentifier(use.symbolId)));
				return found == allocations.end() ? -1 : found->second;
			}

			if (node.hasType("MemoryReference") && node.getNumChildren() == 1)
			{
				const auto size = remaining(node.getChild(0));
				const auto offset = (int64)node["Offset"];

				if (size >= 0)
				{
					if (offset < 0 || offset >= size)
						throw String("Portable lowering: address starts outside JIT allocation");
					return size - offset;
				}
			}

			return -1; // Ordinary resolved dataflow, not an allocation/lifetime proof.
		};
		std::function<void(const ValueTree&)> check = [&](const ValueTree& node)
		{
			if (node.hasType("InlinedFunction") && node["ScopeId"].toString().startsWith("index::") &&
			    node["ScopeId"].toString().endsWith("::getFrom"))
				throw String("Portable index policy: expanded getFrom requires an opaque IndexAccess request");
			if (node.hasType("MemoryReference"))
				remaining(node);

			if (node.hasProperty("InitValuesB64"))
			{
				const auto bytes = (int64)node["NumBytes"];
				if (bytes < 0 || bytes > (int64)PortableAst::maxBytes)
					throw String("Portable lowering: initializer extent limit");
				const auto size = (jmax(int64(1), bytes) + 7) & ~int64(7);
				const auto prefix = String(size) + ".";
				const auto encoded = node["InitValuesB64"].toString();
				// Bound JUCE's prefix-driven allocation before its ordinary B64 decoder runs.
				if (!encoded.startsWith(prefix) || encoded.length() != prefix.length() + (size * 8 + 5) / 6)
					throw String("Portable lowering: initializer encoding/extent mismatch");
			}

			for (const auto& child : node)
				check(child);
		};

		check(input.ast);
	}

	// A class member declaration describes a type, not a live global instance. Only
	// global native-node declarations become loader-owned objects. Their C++ constructors
	// must run in the loading process; copied initializer bytes cannot recreate them.
	static ValueTree prepareTree(const ValueTree& node, mir::LoweringInput& input, bool inClass = false,
	                             bool inFunction = false)
	{
		const bool classScope = inClass || node.hasType("ClassStatement");
		const bool functionScope = inFunction || node.hasType("Function");

		if (node.hasType("ComplexTypeDefinition") && !classScope && !functionScope)
		{
			const auto type = input.getType(node["Type"]).complexId.toString();

			if (auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(type))
			{
				if (info->construct == nullptr || info->destruct == nullptr)
					throw String("Portable lowering: missing native lifecycle: ") + type;
				for (const auto& id : StringArray::fromTokens(node["Ids"].toString(), ",", ""))
					if (id.trim().isNotEmpty())
						input.nativeObjects.emplace(mir::MirDescriptorHelpers::getMangledMirIdentifier(
						                                NamespacedIdentifier::fromString(id.trim())),
						                            type);
				return ValueTree("Noop");
			}
		}

		ValueTree result(node.getType());

		result.copyPropertiesFrom(node, nullptr);
		for (const auto& child : node)
			result.addChild(prepareTree(child, input, classScope, functionScope), -1, nullptr);
		return result;
	}
};

Result PortableAst::prepareLoweringInput(const mir::LoweringInput& source, mir::LoweringInput& output)
{
	try
	{
		auto next = source;
		next.ast = Helpers::prepareTree(source.ast, next);
		output = std::move(next);
		return Result::ok();
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}

Result PortableAst::lower(const mir::LoweringInput& input, PortableMirArtifact::Metadata& metadata, String& text)
{
	try
	{
		Helpers::checkMemoryStarts(input);
		mir::MirBuilder builder(input);
		if (auto result = builder.parse(); result.failed())
			return result;
		if (!builder.getPortabilityViolations().isEmpty())
			return Result::fail("Portable lowering: " + builder.getPortabilityViolations().joinIntoString("; "));
		auto code = builder.getMirText();
		Helpers::LoweringContext context;

		MIR_scan_string(context.ctx, code.toRawUTF8());
		if (auto result = PortableMirValidationHelpers::validatePortableMir(context.ctx); result.failed())
			return result;
		if (auto result = PortableMirValidationHelpers::validatePortableDspPolicy(context.ctx); result.failed())
			return result;
		std::map<String, std::pair<String, String>> entrySignatures;
		std::function<void(const ValueTree&, NamespacedIdentifier)> collect =
		    [&](const ValueTree& node, NamespacedIdentifier classType)
		{
			if (node.hasType("Class"))
			{
				auto nested = NamespacedIdentifier::fromString(node["Type"].toString());
				classType = classType.isValid() ? classType.getChildId(nested.getIdentifier()) : nested;
			}

			if (node.hasType("Function"))
			{
				const auto function = input.getFunction(node["Signature"].toString());
				const bool receiver = classType.isValid() && !function.returnType.isStatic();
				const int returnBlockSize = (int)node.getProperty("ReturnBlockSize", -1);
				auto abi = PortableMirSignatureHelpers::getAbiSignature(function, receiver, returnBlockSize);
				String registers = function.returnType.isValid()
				                       ? PortableMirSignatureHelpers::getLoweringRegisterType(function.returnType)
				                       : String("void");
				registers << "(";
				if (receiver)
					registers << "i64";
				for (int i = 0; i < function.args.size(); ++i)
				{
					if (i != 0 || receiver)
						registers << ",";
					registers << PortableMirSignatureHelpers::getLoweringRegisterType(function.args[i].typeInfo);
				}
				registers << ")";
				auto label = builder.getRootFunctionIndex().getFunctionLabel(classType, function);
				if (entrySignatures.find(label) != entrySignatures.end())
					label = function.toComplexOverloadMirLabel(classType, node["Signature"].toString());
				if (!entrySignatures.emplace(label, std::make_pair(registers, abi)).second)
					entrySignatures[label].second.clear();
			}

			for (auto child : node)
				collect(child, classType);
		};
		collect(input.ast, {});
		const auto& rootFunctions = builder.getRootFunctionIndex().getRootFunctions();
		metadata.functions.clear();
		metadata.callbacks.clear();
		for (const auto& entry : input.runtimeCallbacks)
			metadata.callbacks.push_back({entry.first, entry.second.id, entry.second.signature,
			                              entry.second.receiverLabel, input.getFunction(entry.first).toMirLabel({})});
		metadata.nativeImports.clear();
		metadata.nodes.clear();
		StringArray factories;
		for (const auto& object : input.nativeObjects)
			factories.addIfNotAlreadyThere(object.second);
		scriptnode::NativeBuiltinFunctionMap builtins;

		builtins.registerStandardFunctions();
		const PortableFFT* fft = nullptr;
		const auto analysisImports = PortableAnalysis::imports(input);
		for (auto module = DLIST_HEAD(MIR_module_t, *MIR_get_module_list(context.ctx)); module != nullptr;
		     module = DLIST_NEXT(MIR_module_t, module))

			for (auto item = DLIST_HEAD(MIR_item_t, module->items); item != nullptr;
			     item = DLIST_NEXT(MIR_item_t, item))
			{
				const String name(MIR_item_name(context.ctx, item));
				if (item->item_type == MIR_func_item)
				{
					auto mirSignature = PortableMirSignatureHelpers::getMirSignature(item->u.func);
					String abiSignature;
					if (auto found = entrySignatures.find(name); found != entrySignatures.end())
					{
						// Special constructor/return conventions cannot be inferred as a call ABI.
						if (found->second.first == mirSignature)
							abiSignature = found->second.second;
					}
					auto root = rootFunctions.find(name);
					auto id = root != rootFunctions.end() ? root->second.id.getIdentifier().toString()
					                                   : name.upToLastOccurrenceOf("_", false, false);
					metadata.functions.push_back({id, mirSignature, abiSignature, name});
				}
				else if (item->item_type == MIR_import_item)
				{
					metadata.nativeImports.add(name);
					if (name.startsWith("FFT") && PortableFFT::get().imports.count(name))
					{
						fft = &PortableFFT::get();
						continue;
					}
					bool callbackImport = false;
					for (const auto& binding : metadata.callbacks)
						callbackImport |= binding.receiverLabel == name || binding.functionLabel == name;
					if (callbackImport || analysisImports.count(name) || mir::MirDescriptorHelpers::getHeapImports().count(name) ||
					    input.nativeObjects.find(name) != input.nativeObjects.end() ||
					    builtins.getEntries().find(name) != builtins.getEntries().end() ||
					    name == "PolyHandler_getVoiceIndexStatic_ip" || name == "PolyHandler_getSizeStatic_ip")
						continue;
					String factory;
					if (scriptnode::NativeNodeFunctionMap::findRegisteredFunction(name, &factory) == nullptr)
						return Result::fail("Portable lowering: unregistered native import: " + name);
					factories.addIfNotAlreadyThere(factory);
				}
			}

		for (const auto& factory : factories)
		{
			const auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(factory);
			if (info == nullptr)
				return Result::fail("Portable lowering: unknown native factory: " + factory);
			metadata.nodes.push_back({factory});
		}

		PortableInlineRoots::collect(input, metadata.nativeImports, fft);
		text = std::move(code);
		return Result::ok();
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}
} // namespace mir_runtime
} // namespace snex
