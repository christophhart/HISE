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

#pragma once

namespace snex {
namespace jit {
using namespace juce;


struct Operations::ClassStatement : public Statement,
	public Operations::ClassDefinitionBase
{
	SET_EXPRESSION_ID(ClassStatement)

	ClassStatement(Location l, ComplexType::Ptr classType_, Statement::Ptr classBlock, const Array<TemplateInstance>& baseClasses);

	~ClassStatement()
	{
		classType = nullptr;
	}

	void addBaseClasses(NamespaceHandler& handler);

	void createMembersAndFinalise(NamespaceHandler& handler);

	Statement::Ptr clone(ParserHelpers::CodeLocation l) const override
	{
		Statement::Ptr copy = new ClassStatement(l, classType, getChildStatement(0)->clone(l), baseClasses);
		copy->closeCharIndex = closeCharIndex;
		return copy;
	}

	ValueTree toValueTree() const override
	{
		auto t = Statement::toValueTree();
		t.setProperty("Type", classType->toString(), nullptr);

		if(auto st = dynamic_cast<StructType*>(classType.get()))
		{
			String memberInfo;

			for (int i = 0; i < st->getNumMembers(); i++)
			{
				auto mId = st->getMemberName(i);
				memberInfo << st->getMemberTypeInfo(mId).toStringWithoutAlias() << " " << mId << "(" << st->getMemberOffset(i) << ")";

				if(i != st->getNumMembers()-1)
					memberInfo << "$";
			}

			t.setProperty("MemberInfo", memberInfo, nullptr);
            
            if(!st->getTemplateInstanceParameters().isEmpty())
            {
                // fix missing template arguments in function call ObjectType property etc..
                // simply replace ClassId:: with ClassId<ARGS...>::
                auto classIdWithoutT = st->id.toString() + "::";
                auto classId = classType->toString() + "::";
                
                Operations::callRecursive(t, [classIdWithoutT, classId](ValueTree& v)
                {
                    if(v.getType() == Identifier("FunctionCall") && v.hasProperty("ObjectType"))
                    {
                        auto objectId = v["ObjectType"].toString();
                        
                        if(objectId.startsWith(classIdWithoutT))
                        {
                            objectId = objectId.replace(classIdWithoutT, classId);
                            v.setProperty("ObjectType", objectId, nullptr);
                            DBG("Replace ObjectType property with " + objectId);
                        }
                    }
                    
                    return false;
                });
            }
		}

        
        
        
		return t;
	}

	bool isTemplate() const override { return false; }

	TypeInfo getTypeInfo() const override { return {}; }

	size_t getRequiredByteSize(BaseCompiler* compiler, BaseScope* scope) const override
	{
		jassert(compiler->getCurrentPass() > BaseCompiler::ComplexTypeParsing);
		return classType->getRequiredByteSize();
	}

	void process(BaseCompiler* compiler, BaseScope* scope);

	StructType* getStructType()
	{
		return dynamic_cast<StructType*>(classType.get());
	}

	Array<TemplateInstance> baseClasses;
	ComplexType::Ptr classType;
	ScopedPointer<ClassScope> subClass;

	Array<ComplexType::Ptr> baseClassTypes;
};


struct Operations::InternalProperty : public Expression
{
	SET_EXPRESSION_ID(InternalProperty);

	InternalProperty(Location l, const Identifier& id_, const var& v_):
		Expression(l),
		id(id_),
		v(v_)
	{

	}

	Ptr clone(Location l) const override
	{
		return new InternalProperty(l, id, v);
	}

	ValueTree toValueTree() const override
	{
		auto t = Expression::toValueTree();

		t.setProperty("ID", id.toString(), nullptr);
		t.setProperty("Value", v.toString(), nullptr);

		return t;
	}

	TypeInfo getTypeInfo() const override
	{
		return TypeInfo(Types::ID::Void);
	}

	void process(BaseCompiler* compiler, BaseScope* scope) override;

	Identifier id;
	var v;
};

struct Operations::ComplexTypeDefinition : public Expression,
	public TypeDefinitionBase
{
	SET_EXPRESSION_ID(ComplexTypeDefinition);

	ComplexTypeDefinition(Location l, const Array<NamespacedIdentifier>& ids_, TypeInfo type_) :
		Expression(l),
		ids(ids_),
		type(type_)
	{}

	void addInitValues(InitialiserList::Ptr l)
	{
		initValues = l;

		int expressionIndex = 0;

		initValues->forEach([this, &expressionIndex](InitialiserList::ChildBase* b)
		{
			if (auto ec = dynamic_cast<InitialiserList::ExpressionChild*>(b))
			{
				ec->expressionIndex = expressionIndex++;
				this->addStatement(ec->expression);
			}

			return false;
		});
	}

	Array<NamespacedIdentifier> getInstanceIds() const override { return ids; }

	Ptr clone(ParserHelpers::CodeLocation l) const override
	{
		Ptr n = new ComplexTypeDefinition(l, ids, type);

		cloneChildren(n);

		if (initValues != nullptr)
			as<ComplexTypeDefinition>(n)->initValues = initValues;

		return n;
	}

	TypeInfo getTypeInfo() const override
	{
		return type;
	}

	ValueTree toValueTree() const override
	{
		auto t = Expression::toValueTree();

		juce::String names;

		for (auto id : ids)
			names << id.toString() << ",";

		t.setProperty("Type", type.toStringWithoutAlias(), nullptr);

		t.setProperty("Ids", names, nullptr);

		const auto size = type.getRequiredByteSize();
		// The interpreter also requires SIMD alignment for objects of at least 16 bytes.
		const auto alignment = jmax(type.getRequiredAlignment(), size >= 16 ? size_t(16) : size_t(1));
		if (size > (size_t)std::numeric_limits<int>::max() - 7 || alignment > (size_t)std::numeric_limits<int>::max()
		    || (alignment & (alignment - 1)) != 0)
			throw String("Invalid storage layout for ") + names;

		t.setProperty("NumBytes", (int)size, nullptr);
		t.setProperty("Alignment", (int)alignment, nullptr);

		if (initValues != nullptr)
		{
			// Keep the padded encoding for stack copies, but initialise at the target alignment.
			const auto numBytes = (jmax(size, size_t(1)) + 7) & ~size_t(7);
			MemoryBlock mb(numBytes + alignment - 1, true);
			auto address = reinterpret_cast<uintptr_t>(mb.getData());
			auto* data = reinterpret_cast<void*>((address + alignment - 1) & ~(alignment - 1));

			ComplexType::InitData d;
			d.callConstructor = false;
			d.dataPointer = data;
			d.initValues = initValues;

			auto initResult = type.getComplexType()->initialise(d);
			if (data != mb.getData())
				std::memmove(mb.getData(), data, numBytes);
			mb.setSize(numBytes);

			// Audit typed values before the textual adapter drops pointer fields or encodes
			// expression indices as pointers. A deferred constructor can leave an incomplete image.
			const bool uncertain = initResult.failed() || initValues->forEach([](InitialiserList::ChildBase* child)
			{
				if (auto* e = dynamic_cast<InitialiserList::ExpressionChild*>(child))
					if (!e->expression->isConstExpr())
						return true;

				VariableStorage value;
				if (!child->getValue(value))
					return true;
				if (value.getType() == Types::ID::Pointer)
					return value.getDataPointer() != nullptr;
				return !Types::Helpers::isNumeric(value.getType());
			});

			t.setProperty("InitShareable", !uncertain, nullptr);
			t.setProperty("InitValues", initValues->toString(), nullptr);
			t.setProperty("InitValuesB64", mb.toBase64Encoding(), nullptr);
		}
			

		return t;
	}

	Array<Symbol> getSymbols() const
	{
		Array<Symbol> symbols;

		for (auto id : ids)
		{
			symbols.add({ id, getTypeInfo() });
		}

		return symbols;
	}

	void process(BaseCompiler* compiler, BaseScope* scope) override;

	bool isStackDefinition(BaseScope* scope) const
	{
		return dynamic_cast<RegisterScope*>(scope) != nullptr;
	}



	Array<NamespacedIdentifier> ids;
	TypeInfo type;



	InitialiserList::Ptr initValues;

};


}
}
