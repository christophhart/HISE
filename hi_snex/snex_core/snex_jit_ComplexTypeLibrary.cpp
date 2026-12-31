/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/


namespace snex {
namespace jit {
using namespace juce;

SpanType::SpanType(const TypeInfo& t, int size_, int alignment_) :
	elementType(t),
	size(size_),
	alignment(alignment_)
{
	jassert(alignment > 0);
	if(!t.isComplexType() || t.getComplexType()->isFinalised())
		finaliseAlignment();
}


SpanType::~SpanType()
{
}

void SpanType::finaliseAlignment()
{
	if (elementType.isComplexType())
		elementType.getComplexType()->finaliseAlignment();

	ComplexType::finaliseAlignment();
}

bool SpanType::forEach(const TypeFunction& t, ComplexType::Ptr typePtr, void* dataPointer)
{
	if (elementType.isComplexType())
	{
		// must be aligned already...
		jassert((uint64_t)dataPointer % getRequiredAlignment() == 0);

		for (size_t i = 0; i < size; i++)
		{
			auto mPtr = ComplexType::getPointerWithOffset(dataPointer, getElementSize() * i);

			if (elementType.getComplexType()->forEach(t, typePtr, mPtr))
				return true;
		}
	}

	return false;
}

juce::Result SpanType::callDestructor(InitData& d)
{
	for (int i = 0; i < getNumElements(); i++)
	{
		if (auto typePtr = getElementType().getComplexType())
		{
			if (typePtr->hasDestructor())
			{
				InitData sd;
				ScopedPointer<SyntaxTreeInlineData> inner;
				sd.t = ComplexType::InitData::Type::Desctructor;

				auto offset = getElementSize() * i;

				if (d.dataPointer != nullptr)
				{
					sd.dataPointer = ComplexType::getPointerWithOffset(d.dataPointer, offset);
				}
				else
				{
					auto outer = d.functionTree->toSyntaxTreeData();
					jassert(outer != nullptr);
					inner = new SyntaxTreeInlineData(*outer);
					inner->object = new Operations::MemoryReference(outer->location, outer->object, elementType, (int)offset);
				}

				auto r = typePtr->callDestructor(sd);

				if (!r.wasOk())
					return r;
			}
		}
	}

	return Result::ok();
}

snex::jit::FunctionClass* SpanType::getFunctionClass()
{
	NamespacedIdentifier sId("span");
	auto st = new FunctionClass(sId);

	int numElements = getNumElements();

	auto& subscript = st->createSpecialFunction(FunctionClass::Subscript);
	subscript.returnType = getElementType();
	subscript.addArgs("index", TypeInfo(Types::ID::Dynamic));

	{
		auto sizeFunction = new FunctionData();
		sizeFunction->id = NamespacedIdentifier("size");
		sizeFunction->returnType = TypeInfo(Types::ID::Integer);
		sizeFunction->inliner = Inliner::createHighLevelInliner(sizeFunction->id, [numElements](InlineData* d)
		{
			auto s = d->toSyntaxTreeData();
			auto value = VariableStorage(Types::ID::Integer, numElements);
			s->target = new Operations::Immediate(s->expression->location, value);
			return Result::ok();
		});

		st->addFunction(sizeFunction);
	}

	SET_SNEX_DOCS(st, span);
	return st;
}

snex::jit::TypeInfo SpanType::getElementType() const
{
	return elementType;
}

int SpanType::getNumElements() const
{
	return size;
}

size_t SpanType::getRequiredByteSize() const
{
	auto byteSize = getElementSize() * size;
	auto alignment = getRequiredAlignment();
	auto remainder = byteSize % alignment;

	return remainder == 0 ? byteSize : byteSize + alignment - remainder;
}

size_t SpanType::getRequiredAlignment() const
{
	return jmax((size_t)alignment, elementType.getRequiredAlignment());
}

snex::InitialiserList::Ptr SpanType::makeDefaultInitialiserList() const
{
	if (elementType.isComplexType())
	{
		auto c = elementType.getComplexType()->makeDefaultInitialiserList();

		InitialiserList::Ptr n = new InitialiserList();
		n->addChildList(c);
		return n;
	}
	else
		return InitialiserList::makeSingleList(VariableStorage(getElementType().getType(), var(0.0)));
}

var SpanType::dumpAsJSON(void* dataStart, void* complexTypeStartPointer) const
{
	Array<var> items;

	for (int i = 0; i < getNumElements(); i++)
	{
		auto address = ComplexType::getPointerWithOffset(complexTypeStartPointer, i * getElementSize());
		items.add(elementType.readAsVar(address));
	}

	return var(items);
}

void SpanType::dumpTable(juce::String& s, int& intendLevel, void* dataStart, void* complexTypeStartPointer) const
{
	intendLevel++;

    int sizeToDump = jmin(128, size);
    
	for (int i = 0; i < sizeToDump; i++)
	{
		juce::String symbol;

		auto address = ComplexType::getPointerWithOffset(complexTypeStartPointer, i * getElementSize());

		s << "\n";

		if (elementType.isComplexType())
		{
			symbol << Types::Helpers::getIntendation(intendLevel);

			if (hasAlias())
				symbol << toString();
			else
				symbol << "Span";

			symbol << "[" << juce::String(i) << "]: \n";

			s << symbol;
			elementType.getComplexType()->dumpTable(s, intendLevel, dataStart, address);
		}
		else
		{
			symbol << "[" << juce::String(i) << "]";

			Types::Helpers::dumpNativeData(s, intendLevel, symbol, dataStart, address, getElementSize(), elementType.getType());
		}
	}

	intendLevel--;
}

juce::String SpanType::toStringInternal() const
{
	std::string s;
	appendTypeStringInternal(s);
	return juce::String::fromUTF8(s.data(), (int)s.size());
}

void SpanType::appendTypeStringInternal(std::string& dest) const
{
	dest += "span<";
	elementType.appendTypeString(dest);
	dest += ", ";
	dest += std::to_string(size);

	if (alignment != Types::span<int, 1>::alignment())
	{
		dest += ", ";
		dest += std::to_string(alignment);
	}

	dest += '>';
}

juce::Result SpanType::initialise(InitData d)
{
	juce::String e;

	if (d.initValues == nullptr)
	{
		return Result::fail("no init values");
	}

	if (d.initValues->size() != size && d.initValues->size() != 1)
	{

		e << "initialiser list size mismatch. Expected: " << juce::String(size);
		e << ", Actual: " << juce::String(d.initValues->size());

		return Result::fail(e);
	}

	for (int i = 0; i < size; i++)
	{
		auto indexToUse = d.initValues->size() == 1 ? 0 : i;

		if (elementType.isComplexType())
		{
			InitData c;

			auto offset = getElementSize() * i;

			c.dataPointer = getPointerWithOffset(d.dataPointer, offset);


			c.initValues = d.initValues->createChildList(indexToUse);

			c.callConstructor = d.callConstructor;

			if (c.callConstructor)
			{
				if (!elementType.getComplexType()->hasDefaultConstructor())
				{
					String s;
					s << elementType.toString() << ": no default constructor";
					return Result::fail(s);
				}
			}

			auto ok = elementType.getComplexType()->initialise(c);

			if (!ok.wasOk())
				return ok;
		}
		else
		{
			VariableStorage valueToUse;
			auto ok = d.initValues->getValue(indexToUse, valueToUse);

			if (!ok.wasOk())
				return ok;

			if (valueToUse.getType() != elementType.getType())
			{
				e << "type mismatch at index " + juce::String(i) << ": " << Types::Helpers::getTypeName(valueToUse.getType());
				return Result::fail(e);
			}

			ComplexType::writeNativeMemberType(d.dataPointer, (int)getElementSize() * i, valueToUse);
			
		}
	}

	return Result::ok();
}

size_t SpanType::getElementSize() const
{
	if (elementType.isComplexType())
	{
		jassert(elementType.getComplexType()->isFinalised());

		int childSize = elementType.getRequiredByteSizeNonZero();

		auto alignment = elementType.getRequiredAlignment();
		
		if (alignment != 0)
		{
			jassert(alignment != 0);

			size_t elementPadding = 0;

			if (childSize % alignment != 0)
			{
				elementPadding = alignment - (size_t)childSize % alignment;
			}

			childSize += (int)elementPadding;
		}

		return childSize;
	}
	else
		return elementType.getRequiredByteSize();
}

DynType::DynType(const TypeInfo& elementType_, Storage storage_) :
	elementType(elementType_)
{
	jassert(storage_ == Storage::Borrowed || storage_ == Storage::Owned);
	storage = storage_;
	ComplexType::finaliseAlignment();
}

size_t DynType::getRequiredByteSize() const
{
	return sizeof(VariableStorage);
}

size_t DynType::getRequiredAlignment() const
{
	return 16;
}



var DynType::dumpAsJSON(void* dataStart, void* complexTypeStartPointer) const
{
	auto bytePtr = (uint8*)complexTypeStartPointer;

	int numElements = *reinterpret_cast<int*>(bytePtr + 4);
	uint8* actualDataPointer = *reinterpret_cast<uint8**>(bytePtr + 8);

	Array<var> childItems;
	childItems.ensureStorageAllocated(numElements);

	for (int i = 0; i < numElements; i++)
	{
		childItems.add(elementType.readAsVar(actualDataPointer));
		actualDataPointer += elementType.getRequiredByteSize();
	}
	
	return var(childItems);
}

void DynType::dumpTable(juce::String& s, int& intentLevel, void* dataStart, void* complexTypeStartPointer) const
{
	auto bytePtr = (uint8*)complexTypeStartPointer;

	int numElements = *reinterpret_cast<int*>(bytePtr + 4);
	uint8* actualDataPointer = *reinterpret_cast<uint8**>(bytePtr + 8);

	s << "\t{ size: " << juce::String(numElements);

#if SNEX_INCLUDE_MEMORY_ADDRESS_IN_DUMP
	s << ", data: 0x" << String::toHexString(reinterpret_cast<uint64_t>(actualDataPointer)).toUpperCase();
#endif
	//s << "\t Absolute: " << String::toHexString(reinterpret_cast<uint64_t>(bytePtr) + 8) << "\n";
	
	s << " }\n";

	intentLevel++;

	auto numElementsToDump = jmin(64, numElements);

	for (int i = 0; i < numElementsToDump; i++)
	{
		if (elementType.isComplexType())
		{
			elementType.getComplexType()->dumpTable(s, intentLevel, dataStart, actualDataPointer);
		}
		else
		{
			juce::String idx = "[";
			idx << juce::String(i) << "]";

			Types::Helpers::dumpNativeData(s, intentLevel, idx, dataStart, actualDataPointer, elementType.getRequiredByteSize(), elementType.getType());
			if (!s.endsWithChar('\n'))
				s << '\n';
		}

		actualDataPointer += elementType.getRequiredByteSize();
	}

	if (numElementsToDump != numElements)
	{
		s << "[...]\n";
	}

	intentLevel--;
}




snex::jit::FunctionClass* DynType::getFunctionClass()
{
	auto dynOperators = new FunctionClass(NamespacedIdentifier(getContainerName()));

	// These hooks run in final backend storage, not in the serialised initialiser bytes.
	if (ownsStorage())
	{
		using Owner = Types::HeapStorage;
		auto& ctor = dynOperators->createSpecialFunction(FunctionClass::Constructor);
		ctor.returnType = TypeInfo(Types::ID::Void);
		ctor.function = (void*)+[](void* address) { new (address) Owner(); };

		auto& dtor = dynOperators->createSpecialFunction(FunctionClass::Destructor);
		dtor.returnType = TypeInfo(Types::ID::Void);
		dtor.function = (void*)+[](void* address) { static_cast<Owner*>(address)->~Owner(); };

		for (auto name : { "size", "isEmpty" })
		{
			auto query = new FunctionData();
			query->id = dynOperators->getClassName().getChildId(name);
			query->returnType = TypeInfo(Types::ID::Integer);
			query->setConst(true);
			dynOperators->addFunction(query);
		}

		auto resize = new FunctionData();
		resize->id = dynOperators->getClassName().getChildId("setSize");
		resize->returnType = TypeInfo(Types::ID::Void);
		resize->addArgs("count", TypeInfo(Types::ID::Integer));
		resize->markRealtimeUnsafe();
		dynOperators->addFunction(resize);

		for (Identifier method : { "makeCopyOf", "copyFrom", "copyTo" })
		{
			const bool to = method == Identifier("copyTo");
			auto copy = new FunctionData();
			copy->id = dynOperators->getClassName().getChildId(method);
			copy->returnType = TypeInfo(Types::ID::Void);
			copy->addArgs(to ? "destination" : "source", TypeInfo(Types::ID::Pointer, !to));
			copy->setConst(to);
			if (method == Identifier("makeCopyOf"))
				copy->markRealtimeUnsafe();
			dynOperators->addFunction(copy);
		}
		SET_SNEX_DOCS(dynOperators, heap);
		return dynOperators;
	}

	auto assignFunction = new FunctionData();
	assignFunction->id = dynOperators->getClassName().getChildId("referTo");
	//assignFunction->addArgs("this", TypeInfo(this));
	assignFunction->addArgs("other", TypeInfo(Types::ID::Pointer, true));
	assignFunction->addArgs("size", TypeInfo(Types::ID::Integer));
	assignFunction->addArgs("offset", TypeInfo(Types::ID::Integer));

	//assignFunction->setDefaultParameter("size", VariableStorage(-1));
	assignFunction->setDefaultParameter("offset", VariableStorage(0));

	assignFunction->returnType = TypeInfo(this);


	dynOperators->addFunction(assignFunction);


	{
		auto sizeFunction = new FunctionData();
		sizeFunction->id = dynOperators->getClassName().getChildId("size");
		sizeFunction->returnType = TypeInfo(Types::ID::Integer);


		dynOperators->addFunction(sizeFunction);
	}

	{
		auto& subscriptFunction = dynOperators->createSpecialFunction(FunctionClass::Subscript);
		subscriptFunction.returnType = elementType.withModifiers(false, true, false);
		subscriptFunction.addArgs("this", TypeInfo(this));
		subscriptFunction.addArgs("index", TypeInfo(Types::ID::Integer));

		auto t = elementType;

	}


	SET_SNEX_DOCS(dynOperators, dyn);
	return dynOperators;
}

snex::InitialiserList::Ptr DynType::makeDefaultInitialiserList() const
{
	InitialiserList::Ptr n = new InitialiserList();

	n->addImmediateValue(VariableStorage(nullptr, 0));
	n->addImmediateValue(VariableStorage(0));

	return n;
}

juce::Result DynType::initialise(InitData d)
{
	if (ownsStorage())
	{
		if (d.callConstructor)
			new (d.dataPointer) Types::HeapStorage();
		else
			memset(d.dataPointer, 0, getRequiredByteSize());

		return Result::ok();
	}

	VariableStorage ptr;
	d.initValues->getValue(0, ptr);

	jassert(ptr.getType() == Types::ID::Pointer);
	
	VariableStorage s;
	d.initValues->getValue(1, s);

	memset(d.dataPointer, 0, 4);

	ComplexType::writeNativeMemberType(d.dataPointer, 4, s);
	ComplexType::writeNativeMemberType(d.dataPointer, 8, ptr);

	return Result::ok();
}

juce::String DynType::toStringInternal() const
{
	std::string s;
	appendTypeStringInternal(s);
	return juce::String::fromUTF8(s.data(), (int)s.size());
}

void DynType::appendTypeStringInternal(std::string& dest) const
{
	dest += getContainerName();
	dest += '<';
	elementType.appendTypeString(dest);
	dest += '>';
}

StructType::StructType(const NamespacedIdentifier& s, const Array<TemplateParameter>& tp) :
	id(s),
	templateParameters(tp)
{
#if JUCE_DEBUG
	for (auto& p : templateParameters)
	{
		jassert(!p.isTemplateArgument());
		jassert(p.argumentId.isValid());
	}
#endif
}

StructType::~StructType()
{
}

size_t StructType::getRequiredByteSize() const
{
	if (externalyDefinedSize != 0)
		return externalyDefinedSize;

	size_t s = 0;

	for (auto m : memberData)
	{
		jassert(m->typeInfo.getTypedIfComplexType<TemplatedComplexType>() == nullptr);
			

		s += (m->typeInfo.getRequiredByteSize() + m->padding);
	}

	auto alignment = getRequiredAlignment();

	if (alignment > 0)
	{
		auto missingBytesForAlignment = s % alignment;

		if (missingBytesForAlignment != 0)
		{
			s += (alignment - missingBytesForAlignment);
		}
	}

	

	return s;
}

juce::String StructType::toStringInternal() const
{
	std::string s;
	appendTypeStringInternal(s);
	return juce::String::fromUTF8(s.data(), (int)s.size());
}

void StructType::appendTypeStringInternal(std::string& dest) const
{
	auto parts = id.getIdList();

	NamespacedIdentifier current;

	for (int i = 0; i < parts.size(); i++)
	{
		current = current.getChildId(parts[i]);

		dest += parts.getReference(i).toString().toRawUTF8();

		auto filtered = TemplateParameter::ListOps::filter(templateParameters, current);
		TemplateParameter::ListOps::appendTypeString(dest, filtered, false);

		if (i != parts.size() - 1)
			dest += "::";
	}
}

snex::jit::FunctionClass* StructType::getFunctionClass()
{
	auto mf = new FunctionClass(id);

	if (!templateParameters.isEmpty() || (bool)getInternalProperty("UseMirLabels", false))
		mf->setExternalObjectType(this);

	for (auto b : baseClasses)
	{
		jassert(b->baseClass != nullptr);

		for (const auto& f : b->baseClass->memberFunctions)
		{
			auto copy = new FunctionData(f);
			//copy->id = id.getChildId(f.id.getIdentifier());
			mf->addFunction(copy);
		}
	}

	for (const auto& f : memberFunctions)
	{
		mf->addFunction(new FunctionData(f));
	}

	return mf;
}



juce::Result StructType::initialise(InitData d)
{
	int index = 0;

	if (!d.callConstructor && d.initValues->size() != memberData.size())
	{
		String s;
		s << "initialiser mismatch: ";
		s << d.initValues->toString();
		s << " (expected " << memberData.size() << ")";

		return Result::fail(s);
	}

	for (auto m : memberData)
	{
		if (isPositiveAndBelow(index, d.initValues->size()))
		{
			if (m->typeInfo.isComplexType())
			{
				auto memberHasConstructor = m->typeInfo.getComplexType()->hasConstructor();

				

				InitData c;
				c.initValues = d.initValues->createChildList(index);
				c.callConstructor = d.callConstructor && memberHasConstructor;

				c.dataPointer = getMemberPointer(m, d.dataPointer);

				auto ok = m->typeInfo.getComplexType()->initialise(c);

				if (!ok.wasOk())
				{
					if (memberHasConstructor && !d.callConstructor)
						continue;

					return ok;
				}
			}
			else if(!d.callConstructor) // don't write native members when there's a constructor...
			{
				auto mPtr = getMemberPointer(m, d.dataPointer);

				VariableStorage childValue;
				d.initValues->getValue(index, childValue);

				if (m->typeInfo.getType() != childValue.getType())
					return Result::fail("type mismatch at index " + juce::String(index));

				ComplexType::writeNativeMemberType(mPtr, 0, childValue);
			}
		}

		index++;
	}

	if (d.callConstructor)
	{
		return callConstructor(d);
	}

	return Result::ok();
}



bool StructType::hasZeroHeapDefault(const TypeInfo& type, InitialiserList::Ptr values)
{
	if (values == nullptr || values->size() == 0)
		return false;

	// Only a borrowed descriptor may have a pointer default. Match its complete initialiser.
	if (auto view = type.getTypedIfComplexType<DynType>())
	{
		VariableStorage address, length;
		return !view->ownsStorage() && values->size() == 2 && values->getValue(0, address).wasOk()
		       && address.getType() == Types::ID::Pointer && address.toPtr() == nullptr
		       && values->getValue(1, length).wasOk() && length.getType() == Types::ID::Integer
		       && length.toInt() == 0;
	}

	if (auto span = type.getTypedIfComplexType<SpanType>())
	{
		// A single child can supply the default for the entire span.
		for (int i = 0; i < values->size(); ++i)
			if (!hasZeroHeapDefault(span->getElementType(), values->createChildList(i)))
				return false;
		return true;
	}

	if (auto record = type.getTypedIfComplexType<StructType>())
	{
		if (values->size() > record->memberData.size())
			return false;
		for (int i = 0; i < values->size(); ++i)
			if (!hasZeroHeapDefault(record->memberData[i]->typeInfo, values->createChildList(i)))
				return false;
		return true;
	}

	return !values->forEach([](InitialiserList::ChildBase* child)
	{
		VariableStorage value;
		if (!child->getValue(value))
			return true;
		switch (value.getType())
		{
			case Types::ID::Integer: return value.toInt() != 0;
			case Types::ID::Float: return value.toFloat() != 0.0f || std::signbit(value.toFloat());
			case Types::ID::Double: return value.toDouble() != 0.0 || std::signbit(value.toDouble());
			default: return true;
		}
	});
}

Result StructType::canBeHeapElement(const TypeInfo& type, bool checkDefaults, const String& path, HeapLayout layout)
{
	const auto here = path.isEmpty() ? type.toStringWithoutAlias() : path;
	auto reject = [&](const String& reason)
	{
		return Result::fail("Unsupported heap element " + here + ": " + reason);
	};

	if (type.isRef() || type.isConst())
		return reject("references and const storage are not supported");

	if (!type.isComplexType())
	{
		auto id = type.getType();
		if (id == Types::ID::Integer || id == Types::ID::Float || id == Types::ID::Double)
			return Result::ok();
		return reject("expected int, float or double");
	}

	if (!type.getComplexType()->isFinalised())
		return reject("incomplete layout");

	if (auto view = type.getTypedIfComplexType<DynType>())
	{
		// Only the descriptor is inline. Its pointee is not part of this allocation.
		if (view->ownsStorage() || layout == HeapLayout::Numeric)
			return reject("dynamic containers are not supported in this layout");
	}
	else if (auto span = type.getTypedIfComplexType<SpanType>())
	{
		auto child = span->getElementType();
		auto result = canBeHeapElement(child, checkDefaults, here + "[]", layout);
		if (result.failed())
			return result;
		if (span->getNumElements() <= 0 || (size_t)span->getNumElements() > INT_MAX / child.getRequiredByteSize())
			return reject("invalid span extent");
	}
	else if (auto st = type.getTypedIfComplexType<StructType>())
	{
		if ((st->isExternalDefinition && !st->allowHeap) || st->externalyDefinedSize != 0)
			return reject("native storage is not supported");
		if (!st->baseClasses.isEmpty())
			return reject("expected a plain numerical struct without base classes");

		for (auto m : st->memberData)
		{
			auto memberPath = here + "." + m->id.toString();
			auto result = canBeHeapElement(m->typeInfo, checkDefaults, memberPath, layout);
			if (result.failed())
				return result;

			// Check aggregate overrides as well as each nested type's own defaults.
			if (checkDefaults && !hasZeroHeapDefault(m->typeInfo, m->defaultList))
				return Result::fail("Unsupported heap element " + memberPath + ": expected a zero default");
		}

		if (st->hasConstructor())
			return reject("constructor is not supported");
		if (st->hasDestructor())
			return reject("destructor is not supported");
	}
	else
		return reject("expected a numerical struct or fixed span");

	if (!Types::HeapStorage::supportsLayout(type.getRequiredByteSize(), type.getRequiredAlignment()))
		return reject("unsupported stride or alignment");
	return Result::ok();
}

bool StructType::visitOpaqueMembers(const TypeInfo& type, const OpaqueVisitor& visit, size_t offset)
{
	return visitLifetime(type, visit, {}, offset);
}

bool StructType::visitLifetime(const TypeInfo& type, const OpaqueVisitor& visit, const BodyVisitor& body,
                              size_t offset)
{
	if (auto leaf = type.getTypedIfComplexType<ComplexType>())
		if (leaf->ownsStorage()) return visit(*leaf, offset);

	if (auto st = type.getTypedIfComplexType<StructType>())
	{
		if (st->externalyDefinedSize != 0)
			return visit(*st, offset);

		// Layout flattens base members. Visit each base once, not its flattened copies as well.
		int firstMember = 0;
		if (body)
		{
			for (auto b : st->baseClasses)
			{
				auto base = b->baseClass.get();
				auto start = base->getNumMembers() == 0 ? 0 : st->getMemberOffset(b->memberOffset);
				if (visitLifetime(TypeInfo(base), visit, body, offset + start)) return true;
				firstMember += base->getNumMembers();
			}
		}
		for (int i = firstMember; i < st->memberData.size(); ++i)
		{
			auto m = st->memberData[i];
			if (m->typeInfo.isComplexType() && !m->typeInfo.isRef() &&
			    visitLifetime(m->typeInfo, visit, body, offset + m->offset + m->padding))
				return true;
		}
		return body && (st->hasConstructorBody || st->hasDestructorBody) && body(*st, offset);
	}
	else if (auto span = type.getTypedIfComplexType<SpanType>())
	{
		auto element = span->getElementType();
		if (element.isComplexType() && (element.getComplexType()->hasConstructor() ||
		                                (body && element.getComplexType()->hasDestructor())))
		{
			for (int i = 0; i < span->getNumElements(); ++i)
				if (visitLifetime(element, visit, body, offset + i * span->getElementSize()))
					return true;
		}
	}
	return false;
}

bool StructType::forEach(const TypeFunction& t, ComplexType::Ptr typePtr, void* dataPointer)
{
	if (typePtr.get() == this)
	{
		return t(this, dataPointer);
	}

	for (auto m : memberData)
	{
		if (m->typeInfo.isComplexType())
		{
			auto mPtr = getMemberPointer(m, dataPointer);

			if (m->typeInfo.getComplexType()->forEach(t, typePtr, mPtr))
				return true;
		}
	}

	return false;
}

var StructType::dumpAsJSON(void* dataStart, void* complexTypeStartPointer) const 
{ 
	if (customDumpFunction)
		return customDumpFunction(complexTypeStartPointer);

	DynamicObject::Ptr obj = new DynamicObject();

	for (auto m : memberData)
	{
		auto memberPtr = (uint8*)complexTypeStartPointer + getMemberOffset(m->id);
		obj->setProperty(m->id, m->typeInfo.readAsVar(memberPtr));
	}

	return var(obj.get());
}

void StructType::dumpTable(juce::String& s, int& intendLevel, void* dataStart, void* complexTypeStartPointer) const
{
	intendLevel++;

	if (customDumpFunction)
	{
		for (int i = 0; i < intendLevel; i++)
			s << " ";

		s << customDumpFunction(complexTypeStartPointer).toString();
		return;
	}

	for (auto m : memberData)
	{
		if (m->typeInfo.isComplexType())
		{
			s << "\n|" << Types::Helpers::getIntendation(intendLevel) << m->typeInfo.toString() << " " << id.toString() << "::" << m->id;
			m->typeInfo.getComplexType()->dumpTable(s, intendLevel, dataStart, (uint8*)complexTypeStartPointer + getMemberOffset(m->id));
		}
		else
		{
			s << "\n";
			Types::Helpers::dumpNativeData(s, intendLevel, id.getChildId(m->id).toString(), dataStart, (uint8*)complexTypeStartPointer + getMemberOffset(m->id), m->typeInfo.getRequiredByteSize(), m->typeInfo.getType());
		}
	}


	intendLevel--;
}

snex::InitialiserList::Ptr StructType::makeDefaultInitialiserList() const
{
	jassert(isFinalised());

	InitialiserList::Ptr n = new InitialiserList();

	if (externalyDefinedSize != 0)
	{
		//n->addChild(new InitialiserList::ExternalInitialiser());
		return n;
	}

	

	for (auto m : memberData)
	{
		if (m->typeInfo.isComplexType() && m->defaultList == nullptr)
		{
			if(auto childList = m->typeInfo.getComplexType()->makeDefaultInitialiserList())
				n->addChildList(childList);
		}
			
		else if (m->defaultList != nullptr)
			n->addChildList(m->defaultList);
		else
		{
			// Look in the base class for a default initialiser...
			for (auto b : baseClasses)
			{
				for (auto bm : *b)
				{
					if (bm->id == m->id)
					{
						jassert(bm->defaultList != nullptr);
						n->addChildList(bm->defaultList);
					}
				}
			}
		}
	}

	return n;
}

bool StructType::createDefaultConstructor()
{
	if (hasConstructor())
		return false;

	return true;
}

void StructType::registerTemplateMethod(NamespaceHandler& handler, const TemplateObject& method)
{
	handler.addTemplateFunction(method);
#if HISE_INCLUDE_SNEX_API_DOCS
	apiTemplateMethods.add(method);
#endif
}

void StructType::addTemplateSpecialisation(FunctionData& method)
{
#if HISE_INCLUDE_SNEX_API_DOCS
	for (const auto& declaration : apiTemplateMethods)
	{
		if (declaration.id.id == method.id && declaration.apiMetadata != nullptr)
		{
			auto result = method.applyDocumentation(declaration.apiMetadata);
			jassert(result.wasOk());
		}
	}
#endif
	addJitCompiledMemberFunction(method);
}

#if HISE_INCLUDE_SNEX_API_DOCS
void StructType::setApiMetadata(FunctionData::DocItem::Ptr metadata)
{
	jassert(metadata->id == id.getIdentifier() || metadata->id.toString() == id.toString());
	apiDescription = docs::Helpers::classHelp(*metadata);
	internalApi = metadata->isInternal();
	internalApiFields.clear();
	isImportedApiType = docs::Helpers::find(*metadata, "$include") != nullptr &&
	                    docs::Helpers::find(*metadata, "$templateParameters") == nullptr;
	ApiDeclarationChecks checks;
	for (auto& f : memberFunctions) checks.candidates.add(&f);

	for (auto item : metadata->children)
	{
		if (item->id.toString().startsWithChar('$'))
			continue;

		if (!item->matchesType(FunctionData::DocItem::DataType::Function))
		{
			if (item->availability.isNotEmpty() && !hasMember(item->id)) continue;
			jassert(hasMember(item->id) && getMemberVisibility(item->id) == NamespaceHandler::Visibility::Public);
			for (auto m : memberData)
			{
				if (m->id == item->id)
				{
					jassert(FunctionData::matchesApiType(item->typeString, m->typeInfo, *item, *metadata));
					m->comment = item->description;
					if (item->isInternal() && !internalApi) internalApiFields.add(item->id);
				}
			}
			continue;
		}

		FunctionData* match = nullptr;
		if (!checks.findMethod(*item, *metadata, match)) return;

		if (match == nullptr && docs::Helpers::find(*item, "$templateParameters") != nullptr)
		{
			TemplateObject* direct = nullptr;
			for (auto& declaration : apiTemplateMethods)
			{
				if (declaration.id.id.getIdentifier() != item->id) continue;
				if (direct != nullptr || declaration.apiMetadata != nullptr)
				{
					jassertfalse;
					return;
				}
				direct = &declaration;
			}
			if (direct != nullptr && getMethodVisibility(item->id) == NamespaceHandler::Visibility::Public)
			{
				direct->setApiMetadata(item);
				continue;
			}
		}
		if (match != nullptr && getMethodVisibility(item->id) != NamespaceHandler::Visibility::Public)
		{
			jassertfalse;
			continue;
		}
		checks.bindMethod(match, item, *metadata);
	}
}
#endif

void StructType::registerExternalAtNamespaceHandler(NamespaceHandler* handler, const String& description)
{
	if (handler->getComplexType(id))
		return;

	if (isExternalDefinition && templateParameters.isEmpty())
	{
		NamespaceHandler::ScopedNamespaceSetter sns(*handler, id.getParent());

		handler->addSymbol(id, TypeInfo(this), NamespaceHandler::Struct, {});
		NamespaceHandler::ScopedNamespaceSetter sns2(*handler, id);

		Array<TypeInfo> subList;

		for (auto m : memberData)
		{
			if (auto subClass = m->typeInfo.getTypedIfComplexType<StructType>())
			{
				subClass->registerExternalAtNamespaceHandler(handler, description);
			}
		}

		for (auto m : memberData)
		{
			auto mId = id.getChildId(m->id);
			auto mType = m->typeInfo;

			handler->addSymbol(mId, mType, NamespaceHandler::Variable, NamespaceHandler::SymbolDebugInfo::fromString(m->comment, m->visibility));
		}

		FunctionClass::Ptr fc = getFunctionClass();

		for (auto fId : fc->getFunctionIds())
		{
			Array<FunctionData> data;
			fc->addMatchingFunctions(data, fId);

			for (auto d : data)
			{
				handler->addSymbol(d.id, d.returnType, NamespaceHandler::Function, 
					NamespaceHandler::SymbolDebugInfo::fromString(d.description, getMethodVisibility(d.id.getIdentifier())));
				handler->setSymbolCode(d.id, d.getCodeToInsert());
			}
		}
	}

	ComplexType::registerExternalAtNamespaceHandler(handler, {});
}

bool StructType::setDefaultValue(const Identifier& id, InitialiserList::Ptr defaultList)
{
	jassert(hasMember(id));

	for (auto& m : memberData)
	{
		if (m->id == id)
		{
			if (!m->typeInfo.isComplexType())
			{
				VariableStorage dv;
				defaultList->getValue(0, dv);


				auto memberType = m->typeInfo.getType();
				auto defaultType = dv.getType();

				if (memberType != defaultType)
				{
					dv = VariableStorage(memberType, dv.toDouble());

					defaultList = new InitialiserList();
					defaultList->addImmediateValue(dv);
				}
			}

			m->defaultList = defaultList;
			return true;
		}
	}

	return false;
}

bool StructType::setTypeForDynamicReturnFunction(FunctionData& functionDataWithReturnType)
{
	for (auto& m : memberFunctions)
	{
		if (!m.returnType.isDynamic())
			continue;

		if(m.id == functionDataWithReturnType.id &&
		   m.matchesTemplateArguments(functionDataWithReturnType.templateParameters) &&
		   m.matchesArgumentTypes(functionDataWithReturnType, false))
		{
			m = functionDataWithReturnType;
			return true;
		}
	}

	return false;
}

bool validMemberType(const TypeInfo& member, const TypeInfo& t)
{
	if (member == t)
		return true;

	if (auto st = member.getTypedIfComplexType<StructType>())
	{
		WrapBuilder::InnerData mId(st, WrapBuilder::OpaqueType::GetSelfAsObject);

		if (mId.resolve())
		{
			WrapBuilder::InnerData tId(t.getTypedIfComplexType<StructType>(), WrapBuilder::OpaqueType::GetSelfAsObject);

			if (tId.resolve())
			{
				return tId.st == mId.st;
			}
		}
	}

	if (auto sp = member.getTypedIfComplexType<SpanType>())
	{
		return sp->getElementType() == t;
	}

	return false;
}

bool StructType::hasMemberAtOffset(int offset, const TypeInfo& type) const
{
	bool ok = false;

	for (auto m : memberData)
	{
		if (m->offset + m->padding == offset)
		{
			ok |= validMemberType(m->typeInfo, type);
		}
	}

	return ok;
}

snex::jit::ComplexType::Ptr StructType::createSubType(SubTypeConstructData* sd)
{
	auto cId = sd->id;

	if (cId.isExplicit())
		cId = id.getChildId(cId.getIdentifier());

	auto st = sd->handler->getSymbolType(cId);

	if (st == NamespaceHandler::Struct || st == NamespaceHandler::TemplatedClass)
	{
		if (st == NamespaceHandler::Struct)
		{
			jassertfalse;
			ComplexType::Ptr p = new StructType(cId, {});
			p = sd->handler->registerComplexTypeOrReturnExisting(p);
			return p;
		}
		else
		{
			TemplateParameter::List l = getTemplateInstanceParameters();
			l.addArray(sd->l);
			return sd->handler->createTemplateInstantiation({ cId, {} }, l, sd->r);
		}
	}

	return {};
}

bool StructType::hasMember(const Identifier& id) const
{
	for (auto m : memberData)
		if (m->id == id)
			return true;

	return false;
}

bool StructType::hasMember(int index) const
{
	return isPositiveAndBelow(index, memberData.size());
}

snex::jit::TypeInfo StructType::getMemberTypeInfo(const Identifier& id) const
{
	for (auto m : memberData)
	{
		if (m->id == id)
			return m->typeInfo;
	}


	jassertfalse;
	return {};
}

void* StructType::getMemberPointer(Member* m, void* dataPointer)
{
	jassert(dataPointer != nullptr);
	return ComplexType::getPointerWithOffset(dataPointer, m->offset + m->padding);
}

size_t StructType::getRequiredAlignment() const
{
	if (externalyDefinedSize != 0)
		return isBorrowedOpaque() ? borrowedAlignment : 16;

	size_t alignment = 1;

	for (auto m : memberData)
		alignment = jmax(alignment, getRequiredAlignment(m));

	return alignment;
}

size_t StructType::getRequiredAlignment(Member* m)
{
	return jmax(size_t(1), m->typeInfo.getRequiredAlignment());
}

bool StructType::hasDestructor()
{
	if (ComplexType::hasDestructor())
		return true;

	for (auto m : memberData)
	{
		if (auto p = m->typeInfo.getTypedIfComplexType<ComplexType>())
		{
			if (p->hasDestructor())
				return true;
		}
	}

	return false;
}

juce::Result StructType::callDestructor(InitData& d)
{
	if (ComplexType::hasDestructor())
	{
		auto r = ComplexType::callDestructor(d);

		if (!r.wasOk())
			return r;
	}

	// Deinitialize in the reverse order...
	for (int i = memberData.size() - 1; i >= 0; i--)
	{
		if (auto typePtr = memberData[i]->typeInfo.getTypedIfComplexType<ComplexType>())
		{
			if (typePtr->hasDestructor())
			{
				ScopedPointer<SyntaxTreeInlineData> inner;
				
				InitData sd;
				sd.t = ComplexType::InitData::Type::Desctructor;

				auto offset = memberData[i]->offset + memberData[i]->padding;

				if (d.dataPointer != nullptr)
				{
					sd.dataPointer = ComplexType::getPointerWithOffset(d.dataPointer, offset);
				}
				else
				{
					jassert(d.functionTree != nullptr);
					auto outer = d.functionTree->toSyntaxTreeData();
					inner = new SyntaxTreeInlineData(*d.functionTree->toSyntaxTreeData());
					inner->expression = new Operations::MemoryReference(outer->location, outer->expression, memberData[i]->typeInfo, (int)offset);
				}

				sd.functionTree = inner.get();
				auto r = typePtr->callDestructor(sd);

				if (!r.wasOk())
					return r;
			}
		}
	}
	
	return Result::ok();
}

bool StructType::hasConstructor()
{
	// You need to supply a constructor that fills the data pointer with the structure
	if (externalyDefinedSize != 0)
	{
		// If this isn't specified, you will not be able to intialise the opaque data set...
		jassert(ComplexType::hasConstructor());
		return true;
	}

	if (ComplexType::hasConstructor())
		return true;

	for (auto m : memberData)
	{
		if (auto t = m->typeInfo.getTypedIfComplexType<ComplexType>())
		{
			if (t->hasConstructor())
				return true;
		}
	}

	return false;
}

bool StructType::hasDefaultConstructor()
{
	if (!ComplexType::hasDefaultConstructor())
		return false;

	for (auto& m : memberData)
	{
		if (auto c = m->typeInfo.getTypedIfComplexType<ComplexType>())
		{
			if (!c->hasDefaultConstructor())
				return false;
		}
	}

	return true;
}

juce::Identifier StructType::getConstructorId()
{
	if (hasConstructor())
		return id.getIdentifier();
	else
		return {};
}

void StructType::finaliseAlignment()
{
	if (externalyDefinedSize != 0)
	{
		ComplexType::finaliseAlignment();
		return;
	}
		
	if (isFinalised())
		return;


	// Base arguments participate in member layout, not the derived specialization's
	// identity. Appending them to templateParameters breaks its registered method keys.
	auto layoutParameters = templateParameters;
	int baseIndex = 0;

	for (auto b : baseClasses)
	{
		layoutParameters.addArray(b->baseClass->templateParameters);

		jassert(b->baseClass->isFinalised());

		b->memberOffset = baseIndex;

		for (auto m : *b)
			memberData.insert(baseIndex++, new Member(*m));
	}

	size_t offset = 0;

	for (auto m : memberData)
	{
		if (auto tcd = m->typeInfo.getTypedIfComplexType<TemplatedComplexType>())
		{
			Operations::TemplateParameterResolver resolver(layoutParameters);

			auto r = resolver.processType(m->typeInfo);
		}

		if (m->typeInfo.isComplexType())
			m->typeInfo.getComplexType()->finaliseAlignment();

		m->offset = offset;

		auto alignment = getRequiredAlignment(m);

		if (alignment != 0)
			m->padding = (alignment - offset % alignment) % alignment;

		offset += m->padding + m->typeInfo.getRequiredByteSize();
	}
	
	if (hasConstructor() && !ComplexType::hasConstructor())
	{
		// One of the members has a constructor, so we need to create an 
		// artificial one for this struct.

		FunctionClass::Ptr fc = getFunctionClass();

		FunctionData f;
		f.id = fc->getClassName().getChildId(FunctionClass::getSpecialSymbol(fc->getClassName(), FunctionClass::Constructor));
		f.returnType = TypeInfo(Types::ID::Void);
		
		struct SubConstructorData
		{
			WeakReference<ComplexType> childType;
			size_t offset;
		};

		Array<SubConstructorData> subConstructors;

		for (auto m : memberData)
		{
			if (auto ct = m->typeInfo.getTypedIfComplexType<ComplexType>())
			{
				if (ct->hasConstructor())
				{
					FunctionClass::Ptr sfc = ct->getFunctionClass();

					SubConstructorData sd;

					sd.childType = m->typeInfo.getComplexType().get();
					sd.offset = m->offset + m->padding;

					subConstructors.add(std::move(sd));
				}
			}
		}
		
		f.inliner = Inliner::createHighLevelInliner(f.id, [subConstructors](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();

			using namespace Operations;

			auto ab = new AnonymousBlock(d->location);

			for (auto sc : subConstructors)
			{
				auto parent = d->object->clone(d->location);

				FunctionClass::Ptr sfc = sc.childType->getFunctionClass();

				auto f = sfc->getSpecialFunction(FunctionClass::Constructor);

				auto call = new FunctionCall(d->location, nullptr, Symbol(f.id, TypeInfo(Types::ID::Void)), f.templateParameters);
				call->setObjectExpression(new MemoryReference(d->location, parent, TypeInfo(sc.childType.get()), (int)sc.offset));

				

				if (f.canBeInlined())
				{
					SyntaxTreeInlineData sd(call, {}, f);
					sd.object = call->getObjectExpression();

					call->currentCompiler = d->object->currentCompiler;
					call->currentScope = d->object->currentScope;

					sd.templateParameters = f.templateParameters;
					
					auto r = f.inlineFunction(&sd);
					d->location.test(r);
					ab->addStatement(sd.target);
				}
				else
				{
					ab->addStatement(call);
				}
			}

			d->target = ab;

			return Result::ok();
		});

		addJitCompiledMemberFunction(f);
	}

	auto alignment = getRequiredAlignment();

	if (alignment != 0)
	{
		auto missingBytesForAlignment = offset % getRequiredAlignment();

		if (missingBytesForAlignment != 0)
		{
			offset += (getRequiredAlignment() - missingBytesForAlignment);
		}
	}

	jassert(offset == getRequiredByteSize());

	ComplexType::finaliseAlignment();
}

snex::Types::ID StructType::getMemberDataType(const Identifier& id) const
{
	for (auto m : memberData)
	{
		if (m->id == id)
			return m->typeInfo.getType();
	}

	jassertfalse;
	return Types::ID::Void;
}

bool StructType::isNativeMember(const Identifier& id) const
{
	for (auto m : memberData)
	{
		if (m->id == id)
			return !m->typeInfo.isComplexType();
	}

	return false;
}

snex::jit::ComplexType::Ptr StructType::getMemberComplexType(const Identifier& id) const
{
	for (auto m : memberData)
	{
		if (m->id == id)
			return m->typeInfo.getComplexType();
	}

	jassertfalse;
	return nullptr;
}

size_t StructType::getMemberOffset(const Identifier& id) const
{
	// Save ya some trouble...
	jassert(isFinalised());

	for (auto m : memberData)
	{
		if (m->id == id)
			return m->padding + m->offset;
	}
	jassertfalse;
	return 0;
}

size_t StructType::getMemberOffset(int index) const
{
	if (isPositiveAndBelow(index, memberData.size()))
	{
		auto m = memberData[index];
		return m->offset + m->padding;
	}

	jassertfalse;
	return 0;
}

snex::jit::NamespaceHandler::Visibility StructType::getMemberVisibility(const Identifier& id) const
{
	for (auto m : memberData)
	{
		if (m->id == id)
			return m->visibility;
	}

	return NamespaceHandler::Visibility::Private;
}

juce::Identifier StructType::getMemberName(int index) const
{
	if (isPositiveAndBelow(index, memberData.size()))
	{
		return memberData[index]->id;
	}

	return {};
}

void StructType::addJitCompiledMemberFunction(const FunctionData& f)
{
	if (id != f.id.getParent())
	{
		jassertfalse;
	}

	for (auto& existing : memberFunctions)
	{
		if (existing.matchIdArgsAndTemplate(f))
		{
			existing = f;
			return;
		}
			
	}

	jassert(f.function == nullptr);

	if (TemplateParameter::ListOps::isParameter(f.templateParameters))
	{
		for (auto& existing : memberFunctions)
		{
			if (existing.matchIdArgs(f))
			{
				if (TemplateParameter::ListOps::isArgument(existing.templateParameters))
				{
					existing = f;
					return;
				}
			}
		}
	}

	memberFunctions.add(f);
}

bool StructType::injectInliner(const FunctionData& f)
{
	// Yeah, right...
	jassert(f.inliner != nullptr);
	
	for (auto& existing : memberFunctions)
	{
		if (existing.matchIdArgsAndTemplate(f))
		{
			existing.function = f.function;
			existing.inliner = f.inliner;
			return true;
		}
	}

	return false;
}

int StructType::injectInliner(const Identifier& functionId, Inliner::InlineType type, const Inliner::Func& func, const TemplateParameter::List& functionParameters)
{
	int numReplaced = 0;
	Inliner::Ptr i = Inliner::createFromType(id.getChildId(functionId), type, func);

	for (auto& f : memberFunctions)
	{
		if (f.id.getIdentifier() == functionId)
		{
			auto overrideInliner = functionParameters.isEmpty() || 
				TemplateParameter::ListOps::match(f.templateParameters, functionParameters);

			if (overrideInliner)
			{
				f.inliner = i;
				numReplaced++;
			}
		}
	}
		
	return numReplaced;
}

juce::MemoryBlock StructType::createByteBlock() const
{
	auto list = makeDefaultInitialiserList();

	Array<short> bytes;

	list->forEach([&bytes](InitialiserList::ChildBase* p)
		{
			VariableStorage v;

			if (p->getValue(v))
			{
				auto iData = static_cast<short>(v.toInt());
				bytes.add(iData);
			}

			return false;
		});

	MemoryOutputStream mos;

	for (auto& b : bytes)
		mos.writeShort(b);

	return mos.getMemoryBlock();
}

snex::jit::Symbol StructType::getMemberSymbol(const Identifier& mId) const
{
	if (hasMember(mId))
	{
		return Symbol(id.getChildId(mId), getMemberTypeInfo(mId));
	}

	return {};
}

TemplateInstance StructType::getTemplateInstanceId() const
{
	return TemplateInstance(id, templateParameters);
}

bool StructType::injectMemberFunctionPointer(const FunctionData& f, void* fPointer)
{
	for (auto& m : memberFunctions)
	{
		if (m.matchIdArgsAndTemplate(f))
		{
			m.function = fPointer;
			return true;
		}
	}

	return false;
}

void StructType::addWrappedMemberMethod(const Identifier& memberId, FunctionData wrapperFunction)
{
	auto functionId = wrapperFunction.id.getIdentifier();
	wrapperFunction.id = id.getChildId(functionId);

	for (auto& m : memberFunctions)
	{

		if (m.matchIdArgsAndTemplate(wrapperFunction))
		{
			// Already in there...
			return;
		}
	}

	if (wrapperFunction.inliner == nullptr)
	{
		wrapperFunction.inliner = Inliner::createHighLevelInliner(wrapperFunction.id, [this, memberId, functionId](InlineData* b)
		{
			using namespace Operations;

			auto d = b->toSyntaxTreeData();

			auto newCall = d->expression->clone(d->location);

			auto p = d->expression->getSubExpr(0)->clone(d->location);
			auto c = new VariableReference(d->location, getMemberSymbol(memberId));
			auto dot = new DotOperator(d->location, p, c);
			auto nf = dynamic_cast<FunctionCall*>(newCall.get());

			nf->setObjectExpression(dot);

			FunctionClass::Ptr fc = getMemberComplexType(memberId)->getFunctionClass();

			auto fId = fc->getClassName().getChildId(functionId);
			
			if (!fc->hasFunction(fId))
			{
				juce::String s;
				s << getMemberComplexType(memberId)->toString() << " does not have function " << functionId;
				return Result::fail(s);
			}
			

			Array<FunctionData> matches;

			fc->addMatchingFunctions(matches, fId);

			if (matches.size() == 1)
				nf->function = matches[0];
			else
			{
				Array<TypeInfo> argTypes;

				for (auto a : d->args)
					argTypes.add(a->getTypeInfo());

				for (auto& m : matches)
				{
					if (m.matchesArgumentTypes(argTypes))
					{
						nf->function = m;
						break;
					}
				}
			}

#if 0
			if (!nf->function.isResolved())
			{
				return Result::fail("Non overloaded function detected");
			}
#endif
				

			d->target = newCall;

			return Result::ok();
		});
	}

	memberFunctions.add(wrapperFunction);
}

TemplateParameter::List StructType::getTemplateInstanceParametersForFunction(NamespacedIdentifier& functionId)
{
	int unused;
	ComplexType::Ptr c;
	Array<FunctionData> u;

	findMatchesFromBaseClasses(u, functionId, unused, c);

	if(auto st = dynamic_cast<StructType*>(c.get()))
	{
		functionId.relocateSelf(id, st->id);

		return st->getTemplateInstanceParameters();
	}

	return getTemplateInstanceParameters();
}

int StructType::getBaseClassIndexForMethod(const FunctionData& f) const
{
	for (auto b : baseClasses)
	{
		auto idToUse = b->baseClass->id.getChildId(f.id.getIdentifier());
		FunctionClass::Ptr fc = b->baseClass->getFunctionClass();

		if (fc->hasFunction(idToUse))
			return b->memberOffset;
	}

	return -1;
}

juce::Array<snex::jit::FunctionData> StructType::getBaseSpecialFunctions(FunctionClass::SpecialSymbols s, TypeInfo returnType, const Array<TypeInfo>& args)
{
	Array<FunctionData> matches;

	for (auto b : baseClasses)
	{
		FunctionClass::Ptr fc = b->baseClass->getFunctionClass();

		matches.add(fc->getSpecialFunction(s, returnType, args));
	}

	return matches;
}

void StructType::findMatchesFromBaseClasses(Array<FunctionData>& possibleMatches,
	const NamespacedIdentifier& idWithDerivedParent, int& baseOffset, ComplexType::Ptr& baseClass)
{
	for(auto b: baseClasses)
	{
		FunctionClass::Ptr fc = b->baseClass->getFunctionClass();

		NamespacedIdentifier s;
		s = idWithDerivedParent.relocate(idWithDerivedParent.getParent(), b->baseClass->id);

		fc->addMatchingFunctions(possibleMatches, s);

		if(!possibleMatches.isEmpty())
		{
			baseClass = b->baseClass.get();

			if(!memberData.isEmpty())
				baseOffset = (int)getMemberOffset(b->memberOffset);

			return;
		}
	}
}

Result StructType::redirectAllOverloadedMembers(const Identifier& id, TypeInfo::List mainArgs)
{
	Inliner::Ptr iToUse = nullptr;
	void* fToUse = nullptr;
	bool found = false;

	for (auto& m : memberFunctions)
	{
		if(m.id.id == id && m.matchesArgumentTypes(mainArgs))
		{
			fToUse = m.function;
			iToUse = m.inliner;
			found = true;
			break;
		}
	}

	if (found)
	{
		for (auto& m : memberFunctions)
		{
			if (m.id.id == id)
			{
				m.function = fToUse;
				m.inliner = iToUse;
			}
		}

		return Result::ok();
	}
	else
	{
		String s;

		s << toString() << "::" << id << "(";

		for (auto& a : mainArgs)
		{
			s << a.toString() << ", ";
		}

		s = s.upToLastOccurrenceOf(", ", false, false);
		s << ") not found";

		return Result::fail(s);
	}
		
	
}

void StructType::addBaseClass(StructType* b)
{
	jassert(!isFinalised());

	baseClasses.add(new BaseClass(b));

	for (auto& p : b->internalProperties)
	{
		if (!internalProperties.contains(p.name))
			internalProperties.set(p.name, p.value);
	}
}

bool StructType::canBeMember(const NamespacedIdentifier& possibleMemberId) const
{
	auto parent = possibleMemberId.getParent();

	if (id == parent)
		return true;

	for (auto b : baseClasses)
	{
		if (b->baseClass->id == parent)
			return true;
	}

	return false;
}



}
}
