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

// Full-compiler export preparation. Never compiled into the minimal runtime.
namespace snex
{
namespace mir
{
using namespace juce;
using namespace hise;

struct CompilerIndexExtraction
{
	using Request = IndexHelperRequest;

	struct ExpressionType
	{
		jit::ComplexType::Ptr complex;
		Types::ID scalar = Types::ID::Dynamic;
	};

	ExpressionType getTypeForKey(const String& key)
	{
		jit::TypeParserBase parser(key);
		ExpressionType type;
		type.scalar = parser.getTypeInfo().getType();
		if (type.scalar == Types::ID::Pointer)
			type.complex = compiler.getNamespaceHandler().getComplexType(parser.getComplexTypeId());
		return type;
	}

	ExpressionType getExpressionType(const ValueTree& node)
	{
		if (node.hasType("InlinedParameter"))
		{
			const auto symbol = node["Symbol"].toString();

			for (auto scope = bindings.rbegin(); scope != bindings.rend(); ++scope)
			{
				auto found = scope->find(symbol);
				if (found != scope->end())
					return found->second;
			}

			return {}; // A getFrom receiver/container must resolve to a complex type below.
		}

		const char* property = nullptr;
		if (node.hasType("VariableReference"))
			property = "Symbol";
		else if (node.hasType("ThisPointer"))
			property = "Type";
		else if (node.hasType("Dot"))
			property = "MemberType";
		else if (node.hasType("FunctionCall"))
			property = "Signature";
		else if (node.hasType("InlinedFunction") || node.hasType("IndexAccess"))
			property = "ReturnType";
		else if (node.hasType("Subscript"))
			property = "ElementType";
		else if (node.hasType("PointerAccess"))
			property = "Type";
		else if (node.hasType("MemoryReference"))
			property = "Type";
		if (property != nullptr && node.hasProperty(property))
			return getTypeForKey(node[property].toString());
		return {}; // Scalar-only expressions do not provide an index/container binding.
	}

	static int getBoundedSize(size_t value)
	{
		if (value > (size_t)std::numeric_limits<int>::max())
			throw String("Index operand layout is too large");
		return (int)value;
	}

	ValueTree extract(const ValueTree& node)
	{
		ValueTree buffer, index;

		for (const auto& child : node)
		{
			if (!child.hasType("InlinedArgument") || child.getNumChildren() != 1)
				continue;
			if ((int)child["Arg"] == 0)
				buffer = child.getChild(0);
			if ((int)child["Arg"] == -1)
				index = child.getChild(0);
		}

		if (!buffer.isValid() || !index.isValid())
			throw String("Index getFrom has invalid operand bindings");
		auto indexType = getExpressionType(index);
		auto bufferType = getExpressionType(buffer);
		auto* st = dynamic_cast<jit::StructType*>(indexType.complex.get());
		auto* array = dynamic_cast<jit::ArrayTypeBase*>(bufferType.complex.get());
		if (st == nullptr || array == nullptr)
			throw String("Index getFrom operands lack resolved index/array types");
		jit::IndexBuilder::MetaDataExtractor metadata(st);
		Request request;
		auto policy = metadata.getWrapType();
		using Logic = jit::IndexBuilder::MetaDataExtractor::WrapLogicType;
		if (policy == Logic::Wrapped)
			request.policy = Request::Policy::Wrapped;
		else if (policy == Logic::Clamped)
			request.policy = Request::Policy::Clamped;
		else
			throw String("Index policy has no trusted portable getFrom helper");
		request.indexScalar = metadata.getIndexType();
		request.indexLimit = metadata.getStaticBounds();
		request.checkOnAssign = metadata.checkOnAssignRequested();
		if (metadata.isIntegerType())
			request.shape = Request::Shape::Integer;
		else
		{
			bool normalised = metadata.isNormalisedFloat();
			if (!metadata.isInterpolationType())
				request.shape = normalised ? Request::Shape::Normalised : Request::Shape::Unscaled;
			else if (st->id.getIdentifier() == jit::IndexIds::lerp)
				request.shape = normalised ? Request::Shape::LerpNormalised : Request::Shape::LerpUnscaled;
			else
				request.shape = normalised ? Request::Shape::HermiteNormalised : Request::Shape::HermiteUnscaled;
		}
		IndexHelperUse use;
		use.policy = request.policy;
		use.shape = request.shape;
		use.indexLimit = metadata.getStaticBounds();
		use.checkOnAssign = metadata.checkOnAssignRequested();

		if (auto* span = dynamic_cast<jit::SpanType*>(array))
		{
			request.object = use.object = Request::Object::Span;
			use.spanCapacity = span->getNumElements();
			if (request.indexLimit == 0)
				request.objectLimit = use.spanCapacity;
		}
		else if (dynamic_cast<jit::DynType*>(array) != nullptr)
			request.object = use.object = Request::Object::Dyn;
		else
			throw String("Array type has no trusted portable getFrom helper");
		auto element = array->getElementType();
		request.elementSize = use.elementSize = getBoundedSize(element.getRequiredByteSizeNonZero());
		use.elementScalar = element.getType();

		if (request.isInterpolating())
		{
			request.elementScalar = element.getType();

			if (auto* frame = element.getTypedIfComplexType<jit::SpanType>())
			{
				request.frameElements = use.frameElements = frame->getNumElements();
				request.elementScalar = use.elementScalar = frame->getElementType().getType();
				if (frame->getElementType().isComplexType())
					throw String("Interpolation requires a scalar-lane span frame");
			}
		}

		use.indexScalar = request.indexScalar;
		use.indexStorageSize = getBoundedSize(st->getRequiredByteSize());

		if (metadata.isInterpolationType())
		{
			use.indexValueOffset = getBoundedSize(st->getMemberOffset(Identifier("idx")));
			auto* nested = st->getMemberTypeInfo(Identifier("idx")).getTypedIfComplexType<jit::StructType>();
			if (nested == nullptr)
				throw String("Interpolator has no resolved scalar index representation");
			use.indexValueOffset += getBoundedSize(nested->getMemberOffset(Identifier("value")));
		}
		else
			use.indexValueOffset = getBoundedSize(st->getMemberOffset(Identifier("value")));
		if (auto result = validateIndexHelperUse(request, use); result.failed())
			throw result.getErrorMessage();
		int id = next.indexHelpers.indexOf(request);

		if (id < 0)
		{
			if (next.indexHelpers.size() >= 4096)
				throw String("Too many sampled index specializations");
			id = next.indexHelpers.size();
			next.indexHelpers.add(request);
		}

		ValueTree operation("IndexAccess");

		operation.setProperty("RequestId", id, nullptr);
		operation.setProperty("ReturnType", node["ReturnType"], nullptr);
		operation.setProperty("First", node.indexOf(index.getParent()) < node.indexOf(buffer.getParent()) ? 1 : 0,
		                      nullptr);
		operation.addChild(visit(buffer), -1, nullptr);
		operation.addChild(visit(index), -1, nullptr);
		return operation;
	}

	ValueTree visit(const ValueTree& original)
	{
		// A failed match must abort the conversion. Retaining the original inline body here
		// would let an unsupported index operation bypass the built-in helper restrictions.
		if (original.hasType("InlinedFunction") && original["ScopeId"].toString().startsWith("index::") &&
		    original["ScopeId"].toString().endsWith("::getFrom"))
			return extract(original);
		ValueTree result(original.getType());

		result.copyPropertiesFrom(original, nullptr);

		if (original.hasType("InlinedFunction"))
		{
			std::map<String, ExpressionType> scope;
			for (const auto& child : original)
				if (child.hasType("InlinedArgument") && child.getNumChildren() == 1)
					scope.emplace(child["ParameterName"].toString(), getExpressionType(child.getChild(0)));
			// Arguments belong to the caller's lexical binding context, not the callee's.
			// Cache their transformed trees, but preserve every original child's position.
			Array<ValueTree> arguments;
			for (const auto& child : original)
				arguments.add(child.hasType("InlinedArgument") ? visit(child) : ValueTree());
			bindings.push_back(std::move(scope));
			for (int i = 0; i < original.getNumChildren(); ++i)
				result.addChild(arguments[i].isValid() ? arguments[i] : visit(original.getChild(i)), -1, nullptr);
			bindings.pop_back();
		}
		else
			for (const auto& child : original)
				result.addChild(visit(child), -1, nullptr);
		return result;
	}

	jit::Compiler& compiler;
	LoweringInput next;
	std::vector<std::map<String, ExpressionType>> bindings;
};

Result extractCompilerIndexHelpers(jit::Compiler& compiler, const LoweringInput& source, LoweringInput& output)
{
	try
	{
		if (!source.indexHelpers.isEmpty())
			return Result::fail("Index extraction requires ordinary compiler input");
		CompilerIndexExtraction pass{compiler, source, {}};
		pass.next.ast = pass.visit(source.ast);
		output = std::move(pass.next);
		return Result::ok();
	}
	catch (const String& error)
	{
		return Result::fail("Index extraction: " + error);
	}
}
} // namespace mir
} // namespace snex
