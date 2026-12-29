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


void Operations::ClassStatement::process(BaseCompiler* compiler, BaseScope* scope)
{
	if (subClass == nullptr)
	{
		subClass = new ClassScope(scope, getStructType()->id, classType);
	}

	processBaseWithChildren(compiler, subClass);

	COMPILER_PASS(BaseCompiler::ComplexTypeParsing)
	{
		jassert(getStructType()->isFinalised());
	}

	COMPILER_PASS(BaseCompiler::DataAllocation)
	{
		getStructType()->finaliseAlignment();
	}
}

Operations::ClassStatement::ClassStatement(Location l, ComplexType::Ptr classType_, Statement::Ptr classBlock, const Array<TemplateInstance>& baseClasses_) :
	Statement(l),
	classType(classType_),
	baseClasses(baseClasses_)
{
	addStatement(classBlock);

	classBlock->forEachRecursive([this](Ptr p)
	{
		if (auto ip = as<InternalProperty>(p))
		{
			if (findParentStatementOfType<ClassStatement>(ip) == this)
				getStructType()->setInternalProperty(ip->id, ip->v);
		}

		return false;
	}, IterationType::AllChildStatements);
}

void Operations::ClassStatement::addBaseClasses(NamespaceHandler& handler)
{
	for (const auto& c : baseClasses)
	{
		auto r = Result::ok();
		auto base = c.tp.isEmpty() ? handler.getComplexType(c.id)
		                           : handler.createTemplateInstantiation({ c.id, {} }, c.tp, r);
		location.test(r);
		if (base == nullptr) location.throwError("Can't resolve base class " + c.toString());

		// Resolve dependent bases before computing the derived layout, just like member types.
		TypeInfo type(base);
		TemplateParameterResolver resolver(getStructType()->getTemplateInstanceParameters());
		location.test(resolver.processType(type));
		auto st = type.getTypedIfComplexType<StructType>();
		if (st == nullptr) location.throwError("Can't resolve base class " + c.toString());
		if (st->isReferenceOnly())
			location.throwError("Cannot inherit from a reference-only type");
		baseClassTypes.add(st);
		getStructType()->addBaseClass(st);
	}
}

void Operations::ClassStatement::createMembersAndFinalise(NamespaceHandler& handler)
{
	auto cType = getStructType();

	addBaseClasses(handler);

	forEachRecursive([cType, this](Ptr p)
	{
		if (auto f = as<Function>(p))
		{
			if (f->data.id.getParent() == cType->id)
			{
				// Publish a shared identity before the first member lookup can copy this descriptor.
				if (f->data.realtimeSafety == nullptr)
					f->data.initialiseRealtimeSafety();

				// Only source bodies participate here. Synthesized member forwarding is already scheduled.
				if (f->data.args.isEmpty())
				{
					cType->hasConstructorBody |= FunctionClass::isConstructor(f->data.id);
					cType->hasDestructorBody |= FunctionClass::isDestructor(f->data.id);
				}
				cType->addJitCompiledMemberFunction(f->data);
			}
		}

		if (auto tf = as<TemplatedFunction>(p))
		{
			auto fData = tf->data;
			fData.templateParameters = tf->templateParameters;

			cType->addJitCompiledMemberFunction(fData);
		}

		return false;
	}, IterationType::AllChildStatements);

	for (auto bc : baseClassTypes)
		bc->finaliseAlignment();


	addMembersFromStatementBlock(getStructType(), getChildStatement(0));
}

void Operations::ComplexTypeDefinition::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::ComplexTypeParsing)
	{
		if (auto tcd = type.getTypedComplexType<TemplatedComplexType>())
		{
			jassertfalse;
		}

		if (type.isReferenceOnly() && (!type.isRef() || type.isBorrowedOpaque() || !isStackDefinition(scope)))
			location.throwError("Cannot store a reference-only type");

		if (!type.isRef() && initValues != nullptr && type.requiresPersistentStorage())
			location.throwError("Cannot use an explicit initialiser for owning storage. "
			                    "Declare a persistent member and initialise its contents during setup");

		if (!type.isRef() && getSubExpr(0) != nullptr && type.containsOpaqueStorage())
			location.throwError("Cannot copy-initialise " + type.toString()
			                    + ": contains native storage. Use a reference instead");

		if (type.isComplexType())
			type.getComplexType()->finaliseAlignment();

		if (!isStackDefinition(scope) && scope->getRootClassScope() == scope)
			scope->getRootData()->enlargeAllocatedSize(type);
	}
	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		if (type.isReferenceOnly() && (getSubExpr(0) == nullptr
		    || !type.canBindReferenceOnly(getSubExpr(0)->getTypeInfo())))
			location.throwError("Reference-only locals require a matching reference initialiser");
	}
	COMPILER_PASS(BaseCompiler::DataAllocation)
	{
		for (auto s : getSymbols())
		{
			if (isStackDefinition(scope))
			{

			}
			else if (scope->getRootClassScope() == scope)
				scope->getRootData()->allocate(scope, s);
		}
	}
	COMPILER_PASS(BaseCompiler::DataInitialisation)
	{
		if (getNumChildStatements() == 0 && initValues == nullptr)
		{
			initValues = type.makeDefaultInitialiserList();
		}

		// Override the init values for the constructor here...
		// (They should have been passed to the constructor call afterwards
		if (isStackDefinition(scope) &&					// only stack created objects
			type.getComplexType()->hasConstructor() &&  // only objects with a constructor
			as<FunctionCall>(getSubExpr(0)) == nullptr) // only definitions that do not have a function call as sub expression:
														// auto x = MyObject(...);
		{
			initValues = type.makeDefaultInitialiserList();
		}
			

		if (!isStackDefinition(scope))
		{
			for (auto s : getSymbols())
			{
				if (scope->getRootClassScope() == scope)
				{
					auto r = scope->getRootData()->initData(scope, s, initValues);

					if (!r.wasOk())
						location.throwError(r.getErrorMessage());
				}
				else if (auto cScope = dynamic_cast<ClassScope*>(scope))
				{
					if (auto st = dynamic_cast<StructType*>(cScope->typePtr.get()))
						st->setDefaultValue(s.id.getIdentifier(), initValues);
				}
			}
		}
	}

}

void Operations::InternalProperty::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::ComplexTypeParsing)
	{
		if (auto cs = findParentStatementOfType<ClassStatement>(this))
		{
			if (auto st = cs->getStructType())
			{
				if (!st->hasInternalProperty(id))
					location.throwError("Internal property not found");

				
			}
		}
	}

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		if (auto cs = findParentStatementOfType<ClassStatement>(this))
		{
			if (auto st = cs->getStructType())
			{
				// Only declared parameters and actual indexed calls require a setter.
				if (id == scriptnode::PropertyIds::NodeId)
				{
					if (st->id.getIdentifier( ).toString() != "metadata")
					{
						if (v.toString() != st->id.getIdentifier().toString())
						{
							location.throwError(st->toString() + ": node id mismatch: " + v.toString());
						}
					}
				}
			}
		}
		
	}
}

}
}