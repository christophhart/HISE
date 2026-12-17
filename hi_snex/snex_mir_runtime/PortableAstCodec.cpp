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

static_assert(sizeof(void*) == 8 && sizeof(int) == 4 && sizeof(float) == 4 && sizeof(double) == 8 &&
                  std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559,
              "Portable SNEX requires a 64-bit ABI with int32, IEEE binary32, and IEEE binary64 scalars");

// The program payload has its own "LINP" identifier and format version, separate from
// the outer .snob file header. Integers and lengths are explicitly little-endian; floats
// retain their IEEE bit patterns. Changing a table's binary layout requires updating
// both the writer and reader version, rather than guessing which fields an old file has.
struct PortableAst::Wire
{
	bool getNodeName(const String& name) const
	{
		if (!layoutTree)
			return mir::MirVocabularyHelpers::isNodeName(name);
		static const StringArray names{"DataLayout", "Member", "Item", "Method", "Arg", "TemplateParameter"};
		return names.contains(name);
	}

	bool getPropertyName(const String& name) const
	{
		if (!layoutTree)
			return mir::MirVocabularyHelpers::isPropertyName(name);
		static const StringArray names{"ID",          "type",  "size",          "NumBytes", "NumElements",
		                               "ElementSize", "index", "offset",        "default",  "ReturnType",
		                               "IsResolved",  "Type",  "ParameterType", "Value",    "ElementType",
		                               "CanonicalID", "ElementAlignment"};
		return names.contains(name);
	}

	void require(bool condition, const char* message)
	{
		if (!condition)
			throw String("Portable AST framing: ") + message;
	}

	uint64 readInteger(int size)
	{
		require((size_t)size <= length - offset, "truncated field");
		uint64 result = 0;
		for (int i = 0; i < size; ++i)
			result |= (uint64)data[offset++] << (i * 8);
		return result;
	}

	void writeInteger(uint64 value, int size)
	{
		require(output.getDataSize() + (size_t)size <= PortableAst::maxBytes, "payload limit");
		for (int i = 0; i < size; ++i)
			output.writeByte((char)(value >> (i * 8)));
	}

	void checkString(const String& text, size_t limit = PortableAst::maxStringBytes)
	{
		require(text.getNumBytesAsUTF8() <= limit, "string limit");
		for (auto c : text)
			require(c >= 32 && c <= 126, "noncanonical text");
	}

	String readString(size_t limit = PortableAst::maxStringBytes)
	{
		auto size = (size_t)readInteger(4);

		require(size <= limit && size <= length - offset, "string limit/truncation");
		for (size_t i = 0; i < size; ++i)
			require(data[offset + i] >= 32 && data[offset + i] <= 126, "noncanonical text");
		auto text = String::fromUTF8((const char*)data + offset, (int)size);
		offset += size;
		return text;
	}

	void writeString(const String& text, size_t limit = PortableAst::maxStringBytes)
	{
		checkString(text, limit);
		require(output.getDataSize() + text.getNumBytesAsUTF8() + 4 <= PortableAst::maxBytes, "payload limit");
		writeInteger(text.getNumBytesAsUTF8(), 4);
		output.write(text.toRawUTF8(), text.getNumBytesAsUTF8());
	}

	void budget(int depth)
	{
		require(depth <= PortableAst::maxDepth && ++nodes <= PortableAst::maxNodes, "tree depth/node limit");
	}

	void writeTree(const ValueTree& tree, int depth)
	{
		budget(depth);
		require(tree.isValid() && tree.getNumProperties() <= 16, "node/property limit");
		auto kind = tree.getType().toString();

		require(getNodeName(kind), "unknown lowering node kind");
		writeString(kind);
		StringArray properties;

		for (int i = 0; i < tree.getNumProperties(); ++i)
		{
			auto name = tree.getPropertyName(i).toString();
			// The compiled function address is a diagnostic cache, never portable data.
			// Local JitObject binding diagnostics are not part of the portable execution format.
			if ((kind == "Function" && (name == "FuncPointer" || name == "UnsafeCallPath")) ||
			    (layoutTree && name == "default"))
				continue;
			require(getPropertyName(name), "unknown lowering property");
			properties.add(name);
		}

		properties.sort(false);
		writeInteger(properties.size(), 1);

		for (const auto& name : properties)
		{
			writeString(name);
			auto value = tree.getProperty(Identifier(name));

			if (value.isInt() || value.isInt64())
			{
				writeInteger(1, 1);
				writeInteger((uint64)(int64)value, 8);
			}
			else if (value.isBool())
			{
				writeInteger(2, 1);
				writeInteger((bool)value ? 1 : 0, 1);
			}
			else if (value.isDouble())
			{
				writeInteger(3, 1);
				double number = (double)value;
				uint64 bits;

				std::memcpy(&bits, &number, 8);
				writeInteger(bits, 8);
			}
			else
			{
				require(value.isString(), "unsupported property encoding");
				writeInteger(4, 1);
				writeString(value.toString(), name == "InitValues" || name == "InitValuesB64" || name == "default"
				                                  ? PortableAst::maxBytes
				                                  : PortableAst::maxStringBytes);
			}
		}

		writeInteger(tree.getNumChildren(), 4);
		for (auto child : tree)
			writeTree(child, depth + 1);
		require(output.getDataSize() <= PortableAst::maxBytes, "payload limit");
	}

	ValueTree readTree(int depth)
	{
		budget(depth);
		auto kind = readString();

		require(kind.isNotEmpty(), "empty node kind");
		// Reject names before interning them in JUCE's process-wide Identifier string pool.
		require(getNodeName(kind), "unknown node kind");
		ValueTree tree{Identifier(kind)};
		auto properties = (int)readInteger(1);

		require(properties <= 16, "property limit");
		String previous;

		for (int i = 0; i < properties; ++i)
		{
			auto name = readString();

			require(name.isNotEmpty() && (i == 0 || previous.compare(name) < 0), "duplicate/unsorted property");
			require(getPropertyName(name), "unknown property name");
			previous = name;
			var value;

			switch (readInteger(1))
			{
			case 1:
				value = (int64)readInteger(8);
				break;
			case 2:
			{
				auto number = readInteger(1);

				require(number <= 1, "boolean encoding");
				value = number != 0;
				break;
			}
			case 3:
			{
				auto bits = readInteger(8);
				double number;

				std::memcpy(&number, &bits, 8);
				value = number;
				break;
			}
			case 4:
				value = readString(name == "InitValues" || name == "InitValuesB64" || name == "default"
				                       ? PortableAst::maxBytes
				                       : PortableAst::maxStringBytes);
				break;
			default:
				require(false, "unknown property tag");
			}

			tree.setProperty(Identifier(name), value, nullptr);
		}

		auto children = readInteger(4);

		require(children <= (uint64)(PortableAst::maxNodes - nodes), "child count limit");
		for (uint64 i = 0; i < children; ++i)
			tree.addChild(readTree(depth + 1), -1, nullptr);

		if (!layoutTree)
		{
			// Ordinary parsers assume their fixed operands exist. Reject truncated shapes
			// before those parsers, without attempting program-wide semantic proofs.
			static const StringArray unary{"Function", "LogicalNot", "Negation", "Cast", "PointerAccess", "MemoryReference"};
			static const StringArray binary{"BinaryOp", "Assignment", "Comparison", "Subscript", "Dot", "IndexAccess"};
			if (unary.contains(kind))
				require(children == 1, "unary node shape");
			if (binary.contains(kind))
				require(children == 2, "binary node shape");
			if (kind == "TernaryOp")
				require(children == 3, "ternary node shape");
			if (kind == "IfStatement")
				require(children >= 2 && children <= 3, "conditional node shape");
		}

		return tree;
	}

	MemoryOutputStream output;
	const uint8* data = nullptr;
	size_t length = 0, offset = 0;
	int nodes = 0;
	bool layoutTree = false;
};

/** Transport only. It never resolves addresses or certifies executable input. */
struct PortableAst::InputWire : Wire
{
	void writeCount(size_t count)
	{
		require(count <= 4096, "descriptor count limit");
		writeInteger(count, 4);
	}

	int readCount()
	{
		auto count = readInteger(4);

		require(count <= 4096, "descriptor count limit");
		return (int)count;
	}

	void orderedKey(const String& key, String& previous, int index)
	{
		require(key.isNotEmpty() && (index == 0 || previous.compare(key) < 0), "duplicate/unsorted descriptor key");
		previous = key;
	}

	void writeType(const mir::LoweringType& type)
	{
		writeInteger((uint8)type.type, 1);
		writeInteger((type.constant ? 1 : 0) | (type.reference ? 2 : 0) | (type.staticType ? 4 : 0), 1);
	}

	mir::LoweringType readType()
	{
		auto type = (Types::ID)readInteger(1);

		require(type == Types::ID::Void || type == Types::ID::Integer || type == Types::ID::Float ||
		            type == Types::ID::Double || type == Types::ID::Pointer || type == Types::ID::Event ||
		            type == Types::ID::Block || type == Types::ID::Dynamic,
		        "unknown lowering type");
		auto flags = readInteger(1);

		require(flags <= 7, "type flags");
		return {type, (flags & 1) != 0, (flags & 2) != 0, (flags & 4) != 0};
	}

	NamespacedIdentifier readId()
	{
		auto text = readString();

		require(text.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_:<>, -~[]()+.*&="),
		        "invalid identifier encoding");
		return NamespacedIdentifier::fromString(text);
	}

	void writeLayout(const ValueTree& layout)
	{
		writeInteger(layout.isValid() ? 1 : 0, 1);
		if (!layout.isValid())
			return;
		layoutTree = true;
		writeTree(layout, 0);
		layoutTree = false;
	}

	ValueTree readLayout()
	{
		auto present = readInteger(1);

		require(present <= 1, "layout presence flag");
		if (present == 0)
			return {};
		layoutTree = true;
		auto result = readTree(0);
		layoutTree = false;
		return result;
	}

	void writeStrings(const StringArray& strings)
	{
		writeCount(strings.size());
		for (const auto& value : strings)
			writeString(value);
	}

	void writeInput(const mir::LoweringInput& input)
	{
		writeTree(input.ast, 0);
		writeCount(input.types.size());

		for (const auto& entry : input.types)
		{
			writeString(entry.first);
			writeType(entry.second.type);
			writeString(entry.second.symbolId.toString());
			writeString(entry.second.complexId.toString());
			writeString(entry.second.baseComplexId.toString());
		}

		writeCount(input.functions.size());

		for (const auto& entry : input.functions)
		{
			const auto& function = entry.second;

			writeString(entry.first);
			writeString(function.id.toString());
			writeType(function.returnType);
			writeString(function.plainSignature);
			writeString(function.nativeLabel);
			writeCount(function.args.size());
			require(function.args.size() == function.complexArgumentTypes.size(), "argument descriptor count");

			for (int i = 0; i < function.args.size(); ++i)
			{
				writeString(function.args[i].id.toString());
				writeType(function.args[i].typeInfo);
				writeString(function.complexArgumentTypes[i]);
			}

			writeLayout(function.layout);
		}

		writeCount(input.dataLayouts.size());
		for (const auto& layout : input.dataLayouts)
			writeLayout(layout);
		writeCount(input.initialisers.size());

		for (const auto& entry : input.initialisers)
		{
			writeString(entry.first, PortableAst::maxBytes);
			writeCount(entry.second.size());

			for (const auto& value : entry.second)
			{
				require(value.offset <= 64 * 1024 * 1024 && value.expressionIndex >= -1 &&
				            value.expressionIndex < PortableAst::maxNodes,
				        "initializer range");
				writeInteger(value.offset, 4);
				writeType(mir::LoweringType(value.type));
				writeInteger((uint32)value.expressionIndex, 4);
				if (value.expressionIndex >= 0)
					continue;
				require(value.value.getType() == value.type, "initializer value type");
				if (value.type == Types::ID::Integer)
					writeInteger((uint32)value.value.toInt(), 4);
				else if (value.type == Types::ID::Float)
				{
					float number = value.value.toFloat();
					uint32 bits;

					std::memcpy(&bits, &number, 4);
					writeInteger(bits, 4);
				}
				else if (value.type == Types::ID::Double)
				{
					double number = value.value.toDouble();
					uint64 bits;

					std::memcpy(&bits, &number, 8);
					writeInteger(bits, 8);
				}
				else
					require(false, "initializer needs symbolic relocation, not process data");
			}
		}
		// The compiler snapshot includes unused session objects (eg. Console). They must not
		// become bindings or addresses in a portable artifact. A referenced one needs the
		// later explicit host-binding contract; do not silently replace its receiver with null.
		StringArray referenced, external;
		std::function<void(const ValueTree&)> collect = [&](const ValueTree& tree)
		{
			if (tree.hasProperty("Signature"))
				referenced.addIfNotAlreadyThere(tree["Signature"].toString());
			for (auto child : tree)
				collect(child);
		};

		collect(input.ast);

		for (const auto& entry : input.externalObjects)
		{
			if (entry.second != nullptr)
			{
				require(!referenced.contains(entry.first) || input.runtimeCallbacks.count(entry.first) != 0,
				        "session-owned object needs an authorized symbolic binding");
			}

			external.add(entry.first);
		}
		// External classifications carry no addresses; callback receivers are separate imports.
		writeStrings(external);
		writeCount(input.runtimeCallbacks.size());

		for (const auto& entry : input.runtimeCallbacks)
		{
			require(referenced.contains(entry.first) && input.externalObjects.count(entry.first) != 0,
			        "callback has no referenced external function");
			writeString(entry.first);
			writeString(entry.second.id);
			writeString(entry.second.signature);
			writeString(entry.second.receiverLabel);
		}
		writeCount(input.nativeObjects.size());

		for (const auto& entry : input.nativeObjects)
		{
			writeString(entry.first);
			writeString(entry.second);
		}

		writeCount(input.indexHelpers.size());

		for (const auto& request : input.indexHelpers)
		{
			require((int)request.policy >= 0 && (int)request.policy <= 1 && (int)request.shape >= 0 &&
			            (int)request.shape <= 6 && (int)request.object >= 0 && (int)request.object <= 1,
			        "index request enum");
			require(request.indexLimit >= 0 && request.objectLimit >= 0 && request.elementSize >= 0 &&
			            request.frameElements >= 0,
			        "index request integer range");
			writeInteger((int)request.policy, 1);
			writeInteger((int)request.shape, 1);
			writeInteger((int)request.object, 1);
			writeType({request.indexScalar});
			writeType({request.elementScalar});
			writeInteger(request.elementSize, 4);
			writeInteger(request.indexLimit, 4);
			writeInteger(request.objectLimit, 4);
			writeInteger(request.checkOnAssign ? 1 : 0, 1);
			// Version 6 stores logical lanes separately: equal padded strides can describe
			// different frame widths, so the byte stride alone cannot reconstruct the result.
			writeInteger(request.frameElements, 4);
		}
	}

	mir::LoweringInput readInput()
	{
		mir::LoweringInput result;
		result.ast = readTree(0);
		String previous;

		for (int i = 0, count = readCount(); i < count; ++i)
		{
			auto key = readString();

			orderedKey(key, previous, i);
			mir::LoweringTypeUse use;
			use.type = readType();
			use.symbolId = readId();
			use.complexId = readId();
			use.baseComplexId = readId();
			result.types.emplace(key, use);
		}

		for (int i = 0, count = readCount(); i < count; ++i)
		{
			auto key = readString();

			orderedKey(key, previous, i);
			mir::LoweringFunction function;
			function.id = readId();
			function.returnType = readType();
			function.plainSignature = readString();
			function.nativeLabel = readString();

			for (int a = 0, argc = readCount(); a < argc; ++a)
			{
				auto id = readId();
				auto type = readType();

				function.args.add({id, type});
				function.complexArgumentTypes.add(readString());
			}

			function.layout = readLayout();
			result.functions.emplace(key, std::move(function));
		}

		for (int i = 0, count = readCount(); i < count; ++i)
			result.dataLayouts.add(readLayout());

		for (int i = 0, count = readCount(); i < count; ++i)
		{
			auto key = readString(PortableAst::maxBytes);

			orderedKey(key, previous, i);
			Array<mir::LoweringInitialiser> entries;

			for (int v = 0, size = readCount(); v < size; ++v)
			{
				mir::LoweringInitialiser entry;
				entry.offset = (size_t)readInteger(4);
				entry.type = readType().type;
				entry.expressionIndex = (int)(int32)(uint32)readInteger(4);
				require(entry.offset <= 64 * 1024 * 1024 && entry.expressionIndex >= -1 &&
				            entry.expressionIndex < PortableAst::maxNodes,
				        "initializer range");

				if (entry.expressionIndex < 0)
				{
					if (entry.type == Types::ID::Integer)
						entry.value = (int)(int32)(uint32)readInteger(4);
					else if (entry.type == Types::ID::Float)
					{
						auto bits = (uint32)readInteger(4);
						float number;

						std::memcpy(&number, &bits, 4);
						entry.value = number;
					}
					else if (entry.type == Types::ID::Double)
					{
						auto bits = readInteger(8);
						double number;

						std::memcpy(&number, &bits, 8);
						entry.value = number;
					}
					else
						require(false, "invalid scalar initializer encoding");
				}

				entries.add(entry);
			}

			result.initialisers.emplace(key, std::move(entries));
		}

		for (int i = 0, count = readCount(); i < count; ++i)
		{
			auto key = readString();

			orderedKey(key, previous, i);
			result.externalObjects.emplace(key, nullptr);
		}

		for (int i = 0, count = readCount(); i < count; ++i)
		{
			auto key = readString();

			orderedKey(key, previous, i);
			mir::RuntimeCallbackRequirement binding;
			binding.signatureKey = key;
			binding.id = readString();
			binding.signature = readString();
			binding.receiverLabel = readString();
			require(result.externalObjects.count(key) != 0 && binding.id.isNotEmpty() &&
			            binding.signature.isNotEmpty() && binding.receiverLabel.isNotEmpty(), "invalid callback requirement");
			result.runtimeCallbacks.emplace(key, std::move(binding));
		}

		for (int i = 0, count = readCount(); i < count; ++i)
		{
			auto key = readString();

			orderedKey(key, previous, i);
			auto factory = readString();

			result.nativeObjects.emplace(key, factory);
		}

		for (int i = 0, count = readCount(); i < count; ++i)
		{
			mir::IndexHelperRequest request;
			auto policy = readInteger(1), shape = readInteger(1), object = readInteger(1);

			require(policy <= 1 && shape <= 6 && object <= 1, "index request enum");
			request.policy = (mir::IndexHelperRequest::Policy)policy;
			request.shape = (mir::IndexHelperRequest::Shape)shape;
			request.object = (mir::IndexHelperRequest::Object)object;
			auto indexType = readType(), elementType = readType();

			require(!indexType.constant && !indexType.reference && !indexType.staticType && !elementType.constant &&
			            !elementType.reference && !elementType.staticType,
			        "index request scalar flags");
			request.indexScalar = indexType.type;
			request.elementScalar = elementType.type;
			auto stride = readInteger(4), indexLimit = readInteger(4), objectLimit = readInteger(4);

			require(stride <= 0x7fffffff && indexLimit <= 0x7fffffff && objectLimit <= 0x7fffffff,
			        "index request integer range");
			request.elementSize = (int)stride;
			request.indexLimit = (int)indexLimit;
			request.objectLimit = (int)objectLimit;
			auto flag = readInteger(1);

			require(flag <= 1, "index request flag");
			request.checkOnAssign = flag != 0;
			auto lanes = readInteger(4);

			require(lanes <= 0x7fffffff, "frame element count");
			request.frameElements = (int)lanes;
			result.indexHelpers.add(request);
		}

		return result;
	}
};

Result PortableAst::encodeLoweringInput(const mir::LoweringInput& input, MemoryBlock& bytes)
{
	try
	{
		InputWire wire;

		wire.writeInteger(0x504e494c, 4); // LINP, production shared lowering input.
		wire.writeInteger(7, 2);
		wire.writeInput(input);
		bytes = wire.output.getMemoryBlock();
		return Result::ok();
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}

Result PortableAst::decodeLoweringInput(const MemoryBlock& bytes, mir::LoweringInput& input)
{
	try
	{
		InputWire wire;
		wire.data = (const uint8*)bytes.getData();
		wire.length = bytes.getSize();
		wire.require(bytes.getSize() <= maxBytes, "payload limit");
		wire.require(wire.readInteger(4) == 0x504e494c && wire.readInteger(2) == 7, "input schema version/magic");
		auto decoded = wire.readInput();

		wire.require(wire.offset == wire.length, "trailing bytes");
		input = std::move(decoded);
		return Result::ok();
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}

} // namespace mir_runtime
} // namespace snex
