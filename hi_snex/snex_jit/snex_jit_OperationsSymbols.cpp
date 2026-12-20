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


snex::jit::Operations::Statement::Ptr Operations::InlinedParameter::clone(Location l) const
{
	// This will get resolved to an inlined parameter later again...
	return new VariableReference(l, s);
}

void Operations::InlinedParameter::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);


}

Operations::TokenType Operations::VariableReference::getWriteAccessType()
{
	if (auto as = dynamic_cast<Assignment*>(parent.get()))
	{
		if (as->getSubExpr(1).get() == this)
			return as->assignmentType;
	}
	else if (auto inc = dynamic_cast<Operations::Increment*>(parent.get()))
		return inc->isDecrement ? JitTokens::minus : JitTokens::plus;

	return JitTokens::void_;
}

bool BaseCompiler::lacksRootReceiver(BaseScope* scope) const
{
	if (!checkRawCpp)
		return false;

	if (auto* cs = scope->getParentScopeOfType<ClassScope>())
		if (!cs->isRootClass())
			return true;

	if (auto* fs = scope->getParentScopeOfType<FunctionScope>())
		return fs->data.returnType.isStatic();

	return false;
}

void Operations::VariableReference::process(BaseCompiler* compiler, BaseScope* scope)
{
	jassert(parent != nullptr);

	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::DataAllocation)
	{
		if (variableScope != nullptr)
			return;

		if (auto f = getFunctionClassForSymbol(scope))
		{
			id.typeInfo = TypeInfo(Types::ID::Pointer, true);
			return;
		}

		auto nSymbolType = compiler->namespaceHandler.getSymbolType(id.id);

		// Should have been replaced by the resolver...
		jassert(nSymbolType != NamespaceHandler::TemplateConstant);

		if (NamespaceHandler::isConstantSymbol(nSymbolType))
		{
			Ptr n = new Immediate(location, compiler->namespaceHandler.getConstantValue(id.id));

			if (compiler->namespaceHandler.isClassEnumValue(id.id))
			{
				if (auto pCast = dynamic_cast<Cast*>(parent.get()))
				{
					if (pCast->targetType.getType() == Types::ID::Integer)
					{
						pCast->replaceInParent(n);
						return;
					}
				}

				throwError("Can't implicitely cast " + id.id.toString() + " to int");
			}


			replaceInParent(n);
			return;
		}

		if (auto ie = StatementBlock::findInlinedParameterInParentBlocks(this, id))
		{
			auto n = new InlinedParameter(location, ie->getSymbol(), ie->getSubExpr(0));

			replaceInParent(n);
			n->process(compiler, scope);

			return;
		}

		if (auto f = getFunctionClassForParentSymbol(scope))
		{
			if (f->hasConstant(id.id))
			{
				id.constExprValue = f->getConstantValue(id.id);
				variableScope = scope;
				return;
			}
		}

		// walk up the dot operators to get the proper symbol...
		if (auto dp = dynamic_cast<DotOperator*>(parent.get()))
		{
			if (auto st = dp->getDotParent()->getTypeInfo().getTypedIfComplexType<StructType>())
			{
				if (dp->getDotParent().get() == this)
				{
					jassert(id.resolved);
				}
				else
				{
					auto newId = Symbol(st->id.getChildId(id.getName()), st->getMemberTypeInfo(id.getName()));

					// set the type if it's not templated and the existing type is already instantiated...
					if (newId.typeInfo.getTypedIfComplexType<TemplatedComplexType>() == nullptr || !id.resolved)
						id = newId;

					variableScope = scope;
					objectAdress = VariableStorage((int)(st->getMemberOffset(id.id.getIdentifier())));
					objectPtr = st;
					objectExpression = dp->getDotParent();
					return;
				}
			}
			if (auto ss = dynamic_cast<SymbolStatement*>(dp->getDotParent().get()))
			{
				if (compiler->namespaceHandler.isStaticFunctionClass(ss->getSymbol().id))
				{
					if (ss == this)
						return;

					jassert(id.id.isExplicit());
					jassert(!id.resolved);

					auto cId = ss->getSymbol().id.getChildId(id.getName());

					auto fc = scope->getGlobalScope()->getSubFunctionClass(ss->getSymbol().id);

					if (fc == nullptr)
						location.throwError("Can't resolve function class");

					id.constExprValue = fc->getConstantValue(cId);


					// will be replaced with a constant soon...
					return;
				}
			}

		}


		if (!id.resolved)
		{
			if (compiler->namespaceHandler.getSymbolType(id.id) == NamespaceHandler::Unknown)
				throwError("Can't find symbol" + id.toString());

			auto type = compiler->namespaceHandler.getVariableType(id.id);

			if (!type.isDynamic())
			{
				id = Symbol(id.id, type);

				if (!id.resolved)
					throwError("Can't resolve type for symbol" + id.toString());
			}
		}

		jassert(id.resolved || getTypeInfo().isDynamic());

		auto* owner = isLocalDefinition ? scope : scope->getScopeForSymbol(id.id);
		if (!isLocalDefinition && !id.typeInfo.isStatic() && compiler->lacksRootReceiver(scope) &&
		    (owner == scope->getRootClassScope() || (owner == nullptr && id.id.getParent().isNull())))
			throwError(BaseCompiler::cppError("Cannot access root variable " + id.toString() + " without an instance"));

		if (isLocalDefinition)
		{
			variableScope = scope;
		}
		else if (auto vScope = owner)
		{
			if (auto fScope = dynamic_cast<FunctionScope*>(vScope))
				parameterIndex = fScope->parameters.indexOf(id.id.getIdentifier());

			variableScope = vScope;
		}
		else if (auto typePtr = compiler->namespaceHandler.getVariableType(id.id).getTypedIfComplexType<ComplexType>())
		{
			objectAdress = VariableStorage(scope->getRootData()->getDataPointer(id.id), (int)typePtr->getRequiredByteSize());
			objectPtr = typePtr;

			id.typeInfo = TypeInfo(typePtr, id.isConst());
		}
		else
			location.throwError("Can't resolve symbol " + id.toString());

		if (auto cScope = dynamic_cast<ClassScope*>(variableScope.get()))
		{
			if (getType() == Types::ID::Dynamic)
				location.throwError("Use of undefined variable " + id.toString());

			if (auto subClassType = dynamic_cast<StructType*>(cScope->typePtr.get()))
			{
				jassert(subClassType->id == id.id.getParent());

				auto memberId = id.id.getIdentifier();

				objectAdress = VariableStorage((int)subClassType->getMemberOffset(memberId));
				objectPtr = subClassType;

				bool hasAlreadyThisPointer = false;
				bool isClassDefinition = dynamic_cast<ClassScope*>(scope) != nullptr;

				if (auto pDot = as<DotOperator>(parent.get()))
				{
					hasAlreadyThisPointer = pDot->getDotChild().get() == this || 
											as<ThisPointer>(pDot->getDotParent()) != nullptr;
				}

				if (!hasAlreadyThisPointer && !isClassDefinition)
				{
					auto tp = new ThisPointer(location, TypeInfo(subClassType, false, true));
					auto dot = new DotOperator(location, tp, this->clone(location));
					auto p = parent.get();

					Ptr keepAlive(this);
					replaceInParent(dot);
					SyntaxTreeInlineData::processUpToCurrentPass(p, dot);
					return;
				}
			}

		}

		jassert(variableScope != nullptr);
	}

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		jassert(variableScope != nullptr);

		if (objectExpression != nullptr && objectExpression->getType() != Types::ID::Pointer)
			objectExpression->location.throwError("expression must have class type");
	}

}

bool Operations::VariableReference::isLastVariableReference() const
{
	SyntaxTreeWalker walker(this);

	auto lastOne = walker.getNextStatementOfType<VariableReference>();;

	bool isLast = lastOne == this;

	while (lastOne != nullptr)
	{
		auto isOtherVariable = lastOne->id != id;

		lastOne = walker.getNextStatementOfType<VariableReference>();

		if (isOtherVariable)
			continue;

		isLast = lastOne == this;
	}

	return isLast;
}

int Operations::VariableReference::getNumWriteAcesses()
{
	int numWriteAccesses = 0;

	SyntaxTreeWalker walker(this);

	while (auto v = walker.getNextStatementOfType<VariableReference>())
	{
		if (v->id == id && v->isBeingWritten())
			numWriteAccesses++;
	}

	return numWriteAccesses;
}

bool Operations::VariableReference::isReferencedOnce() const
{
	SyntaxTreeWalker w(this);

	int numReferences = 0;

	while (auto v = w.getNextStatementOfType<VariableReference>())
	{
		if (v->id == id)
			numReferences++;
	}

	return numReferences == 1;
}

bool Operations::VariableReference::isFirstReference()
{
	SyntaxTreeWalker walker(this);

	while (auto v = walker.getNextStatementOfType<VariableReference>())
	{
		if (v->id == id && v->variableScope == variableScope)
			return v == this;
	}

	jassertfalse;
	return true;
}

bool Operations::VariableReference::validateLocalDefinition(BaseCompiler* compiler, BaseScope* scope)
{
	jassert(isLocalDefinition);

	if (auto es = scope->getScopeForSymbol(id.id))
	{
		bool isAlreadyDefinedSubClassMember = false;

		if (auto cs = dynamic_cast<ClassScope*>(es))
		{
			isAlreadyDefinedSubClassMember = cs->typePtr != nullptr;
		}

		juce::String w;
		w << "declaration of " << id.toString() << " hides ";

		switch (es->getScopeType())
		{
		case BaseScope::Class:  w << "class member"; break;
		case BaseScope::Global: w << "global variable"; break;
		default:			    w << "previous declaration"; break;
		}

		if (!isAlreadyDefinedSubClassMember)
			logWarning(w);
	}

	// The type must have been set or it is a undefined variable
	if (getType() == Types::ID::Dynamic)
		location.throwError("Use of undefined variable " + id.toString());

	return true;
}

void Operations::DotOperator::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	if (getDotChild()->isConstExpr())
	{
		replaceInParent(new Immediate(location, getDotChild()->getConstExprValue()));
		return;
	}

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		if (auto fc = dynamic_cast<FunctionCall*>(getDotChild().get()))
		{
			jassertfalse;
			bool isPointer = getDotParent()->getType() == Types::ID::Pointer;

			if (!isPointer)
				throwError("Can't call non-object");
		}
	}

}


void Operations::ThisPointer::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithoutChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::ResolvingSymbols)
	{
		auto cScope = scope->getParentScopeOfType<ClassScope>();

		if(auto currentClass = dynamic_cast<StructType*>(cScope->typePtr.get()))
		{
			auto thisType = dynamic_cast<StructType*>(type.get());

			if(thisType != currentClass && !compiler->isProcessingInlineFunction())
			{
				// Apparently we need to allow different template parameters to go through
				// here so we check the namespaced identifier
				auto differentClass = thisType->id != currentClass->id;

				if(differentClass)
					location.throwError("Can't access outer member from inner class");
			}
		}
		

		
	}

}

void Operations::InlinedArgument::process(BaseCompiler* compiler, BaseScope* scope)
{
	jassert(scope->getScopeType() == BaseScope::Anonymous);

	processBaseWithChildren(compiler, scope);

}

void Operations::Immediate::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithoutChildren(compiler, scope);

}

void Operations::MemoryReference::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

}

}
}