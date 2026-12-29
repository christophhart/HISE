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



Operations::Assignment::Assignment(Location l, Expression::Ptr target, TokenType assignmentType_, Expression::Ptr expr, bool firstAssignment_) :
	Expression(l),
	assignmentType(assignmentType_),
	isFirstAssignment(firstAssignment_)
{
	addStatement(expr);
	addStatement(target); // the target must be evaluated after the expression
}

void Operations::Assignment::process(BaseCompiler* compiler, BaseScope* scope)
{
	if (compiler->getCurrentPass() == BaseCompiler::DataAllocation)
		processBaseWithoutChildren(compiler, scope);
	else
		processBaseWithChildren(compiler, scope);

	auto e = getSubExpr(0);

	COMPILER_PASS(BaseCompiler::ComplexTypeParsing)
	{
		if (getTargetType() == TargetType::Variable && isFirstAssignment && scope->getRootClassScope() == scope)
		{
			auto typeToAllocate = getTargetVariable()->getTypeInfo();

			if (typeToAllocate.isInvalid())
			{
				typeToAllocate = getSubExpr(0)->getTypeInfo();

				if (typeToAllocate.isInvalid())
					location.throwError("Can't deduce type");

				getTargetSymbolStatement()->getSymbol().typeInfo = typeToAllocate;
			}

			scope->getRootData()->enlargeAllocatedSize(getTargetVariable()->getTypeInfo());
		}
	}

	COMPILER_PASS(BaseCompiler::DataAllocation)
	{
		getSubExpr(0)->process(compiler, scope);
		auto targetType = getTargetType();

		if ((targetType == TargetType::Variable || targetType == TargetType::Reference) && isFirstAssignment)
		{
			auto type = getTargetVariable()->getType();

			if (!Types::Helpers::isFixedType(type))
			{
				getSubExpr(0)->tryToResolveType(compiler);

				type = getSubExpr(0)->getType();

				if (!Types::Helpers::isFixedType(type))
				{
					BaseCompiler::ScopedPassSwitcher rs(compiler, BaseCompiler::ResolvingSymbols);
					getSubExpr(0)->process(compiler, scope);

					BaseCompiler::ScopedPassSwitcher tc(compiler, BaseCompiler::TypeCheck);
					getSubExpr(0)->process(compiler, scope);

					type = getSubExpr(0)->getType();

					if (!Types::Helpers::isFixedType(type))
						location.throwError("Can't deduce auto type");
				}

				getTargetSymbolStatement()->getSymbol().typeInfo.setType(type);
			}

			as<VariableReference>(getTargetVariable())->isLocalDefinition = true;

			if (scope->getRootClassScope() == scope)
				scope->getRootData()->allocate(scope, getTargetSymbolStatement()->getSymbol());
		}

		getSubExpr(1)->process(compiler, scope);
	}

	COMPILER_PASS(BaseCompiler::DataInitialisation)
	{
		if (isFirstAssignment)
			initClassMembers(compiler, scope);
	}

	COMPILER_PASS(BaseCompiler::ResolvingSymbols)
	{
		switch (getTargetType())
		{
		case TargetType::Variable:
		{
			auto e = getSubExpr(1);
			auto v = getTargetSymbolStatement();
			
			jassert(v != nullptr);

			if (v->getSymbol().isConst() && !isFirstAssignment)
				throwError("Can't change constant variable");
		}
		case TargetType::Reference:
		case TargetType::ClassMember:
		case TargetType::Span:
			break;
		}
	}


	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		if (auto dot = dynamic_cast<DotOperator*>(getSubExpr(1).get()))
		{
			jassert(getTargetType() == TargetType::ClassMember);

			if (dot->getSubExpr(0)->getTypeInfo().isConst())
				location.throwError("Can't modify const object");
		}

		if (getTargetType() == TargetType::Reference && isFirstAssignment)
		{
			if(!canBeReferenced(getSubExpr(0)))
			{
				location.throwError("Can't assign non-reference");
			}
		}
		

		auto targetType = getSubExpr(1)->getTypeInfo();
		auto assignedType = getSubExpr(0)->getTypeInfo();

		if (targetType.isDynamic() && assignedType.isValid())
		{
			setTypeForChild(1, assignedType);
		}

		List l;
		l.add(getSubExpr(0));

		if ((!isFirstAssignment || !targetType.isRef())
		    && (targetType.isReferenceOnly() || assignedType.isReferenceOnly()))
			location.throwError("Cannot copy-assign a reference-only type");

		if ((!isFirstAssignment || !targetType.isRef()) && assignedType.containsOpaqueStorage()
		    && (targetType.isDynamic() || (targetType.isComplexType()
		        && targetType.getComplexType() == assignedType.getComplexType())))
			location.throwError("Cannot copy-assign an object containing native storage. Use a reference instead");

		if (replaceIfOverloaded(getSubExpr(1), l, FunctionClass::AssignOverload))
			return;

		auto common = TypeInfo::commonNumericType(targetType.getType(), assignedType.getType());
		if (assignmentType != JitTokens::assign_ && common != Types::Dynamic)
		{
			if (assignmentType == JitTokens::modulo && common != Types::Integer)
				throwError("Remainder requires integer operands");

			// The target stays an lvalue. Only narrow the result when writing it back.
			setTypeForChild(0, TypeInfo(common));
			if (common != targetType.getType())
				logWarning("Implicit cast, possible loss of data");
			return;
		}

		checkAndSetType(0, getSubExpr(1)->getTypeInfo());
	}

}

void Operations::Assignment::initClassMembers(BaseCompiler* compiler, BaseScope* scope)
{
	if (getSubExpr(0)->isConstExpr() && scope->getScopeType() == BaseScope::Class)
	{
		auto target = getTargetSymbolStatement()->getSymbol();
		auto initValue = getSubExpr(0)->getConstExprValue();

		if (auto st = dynamic_cast<StructType*>(dynamic_cast<ClassScope*>(scope)->typePtr.get()))
		{
			auto ok = st->setDefaultValue(target.id.getIdentifier(), InitialiserList::makeSingleList(initValue));

			if (!ok)
				throwError("Can't initialise default value");
		}
		else
		{
			// this will initialise the class members to constant values...
			auto rd = scope->getRootClassScope()->rootData.get();

			auto ok = rd->initData(scope, target, InitialiserList::makeSingleList(initValue));

			if (!ok.wasOk())
				location.throwError(ok.getErrorMessage());
		}
	}
}

Operations::Assignment::TargetType Operations::Assignment::getTargetType() const
{
	auto target = getSubExpr(1);

	// an auto statement will add a cast to the target
	if (as<Cast>(target) != nullptr)
		target = target->getSubExpr(0);

	if (auto v = dynamic_cast<SymbolStatement*>(target.get()))
	{
		return v->getSymbol().isReference() ? TargetType::Reference : TargetType::Variable;
	}
	else if (dynamic_cast<DotOperator*>(target.get()))
		return TargetType::ClassMember;
	else if (dynamic_cast<Subscript*>(target.get()))
		return TargetType::Span;
	else if (dynamic_cast<MemoryReference*>(target.get()))
		return TargetType::Reference;
	else if (dynamic_cast<StatementBlock*>(target.get()))
	{
		auto t = target->getTypeInfo();

		if(!t.isRef())
			target->throwError("Can't assign to target");

		return TargetType::Reference;
	}
    else if (dynamic_cast<FunctionCall*>(target.get()))
    {
        auto t = target->getTypeInfo();

        if(!t.isRef())
            target->throwError("Can't assign to target");

        return TargetType::Reference;
    }

	getSubExpr(1)->throwError("Can't assign to target");

	jassertfalse;
	return TargetType::numTargetTypes;
}


void Operations::Cast::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		auto sourceType = getSubExpr(0)->getTypeInfo();
		auto targetType = getTypeInfo();

		if (replaceIfOverloaded(getSubExpr(0), {}, FunctionClass::NativeTypeCast))
			return;

		if (sourceType.isComplexType())
			location.throwError("Can't cast " + sourceType.toString() + " to " + targetType.toString());

		if (sourceType == targetType)
		{
			replaceInParent(getSubExpr(0));
			return;
		}

	}

}

void Operations::BinaryOp::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	if (isLogicOp() && getSubExpr(0)->isConstExpr())
	{
		bool isOr1 = op == JitTokens::logicalOr && getSubExpr(0)->getConstExprValue().toInt() == 1;
		bool isAnd0 = op == JitTokens::logicalAnd && getSubExpr(0)->getConstExprValue().toInt() == 0;

		if (isOr1 || isAnd0)
		{
			replaceInParent(getSubExpr(0));
			return;
		}
	}

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		if (op == JitTokens::logicalAnd ||
			op == JitTokens::logicalOr)
		{
			checkAndSetType(0, TypeInfo(Types::ID::Integer));
			return;
		}

		if (auto atb = getSubExpr(0)->getTypeInfo().getTypedIfComplexType<ArrayTypeBase>())
		{
			if (atb->getElementType().getType() == Types::ID::Float)
			{
				LoopOptimiser::replaceWithVectorLoop(compiler, scope, this);
				jassertfalse;
			}
		}

		if (op == JitTokens::modulo && getType() != Types::Integer)
			throwError("Remainder requires integer operands");

		checkAndSetType(0, {});
	}

}


void Operations::VectorOp::initChildOps()
{
	if (!isChildOp)
	{
		forEachRecursive([this](Ptr p)
		{
			if (this->isChildOp)
				return true;

			if (this == p.get())
				return false;

			if (auto pt = as<VectorOp>(p))
				pt->isChildOp = true;

			return false;
		}, IterationType::NoChildInlineFunctionBlocks);
	}
}

void Operations::VectorOp::process(BaseCompiler* compiler, BaseScope* scope)
{
	initChildOps();

	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		// Span assignments bypass Assignment and would otherwise overwrite native elements.
		if (getSubExpr(1)->getTypeInfo().containsOpaqueStorage())
			location.throwError("Cannot copy-assign a span containing native storage. Use a reference instead");

		if (!BlockParser::isVectorOp(opType, getSubExpr(0)))
		{
			if (auto span = getSubExpr(1)->getTypeInfo().getTypedIfComplexType<SpanType>())
			{
				if (getSubExpr(0)->getType() != span->getElementType().getType())
					throwError("Scalar operand must match the span element type");
			}
			setTypeForChild(0, TypeInfo(Types::ID::Float));
		}
	}

}

void Operations::VectorOp::emitVectorOp(BaseCompiler* compiler, BaseScope* scope)
{
}

void Operations::Increment::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		tryToResolveType(compiler);

		auto s = getOperatorId();

		if (replaceIfOverloaded(getSubExpr(0), {}, s))
			return;

		if (dynamic_cast<Increment*>(getSubExpr(0).get()) != nullptr)
			throwError("Can't combine incrementors");

		auto operand = getSubExpr(0)->getTypeInfo();
		auto type = compiler->getRegisterType(operand);
		if (operand.isConst() || TypeInfo::commonNumericType(type, Types::Integer) == Types::Dynamic)
			throwError("Increment requires a mutable numeric variable");
	}

}

void Operations::Increment::getOrSetIncProperties(Array<TemplateParameter>& tp, bool& isPre, bool& isDec)
{
	if (tp.isEmpty())
	{
		TemplateParameter d;
		d.constant = (int)isDec;
		TemplateParameter p;
		p.constant = (int)isPre;

		tp.add(d);
		tp.add(p);
	}
	else
	{
		isDec = tp[0].constant;
		isPre = tp[1].constant;
	}
}

bool Operations::Increment::tryToResolveType(BaseCompiler* c)
{
	if (resolvedType.isValid())
		return true;

	auto s = getSubExpr(0);

	if (s->tryToResolveType(c))
	{
		resolvedType = s->getTypeInfo();

		if (resolvedType.isComplexType())
		{
			// The operator overload might return a reference
			// so we need to make sure the type has the correct
			// ref specifier

			FunctionClass::Ptr fc = resolvedType.getComplexType()->getFunctionClass();

			auto overloadedFunction = fc->getSpecialFunction(getOperatorId());

			if (!overloadedFunction.isValid())
				location.throwError(fc->getClassName().getChildId(fc->getSpecialSymbol({}, getOperatorId())).toString() + " not found");

			resolvedType = overloadedFunction.returnType;
		}

		return true;
	}

	return false;
}

snex::jit::FunctionClass::SpecialSymbols Operations::Increment::getOperatorId() const
{
	if (isPreInc && isDecrement)
		return FunctionClass::SpecialSymbols::DecOverload;
	if (isPreInc && !isDecrement)
		return FunctionClass::SpecialSymbols::IncOverload;
	if (!isPreInc && isDecrement)
		return FunctionClass::SpecialSymbols::PostDecOverload;
	if (!isPreInc && !isDecrement)
		return FunctionClass::SpecialSymbols::PostIncOverload;

	jassertfalse;
	return FunctionClass::numOperatorOverloads;
}

bool Operations::DotOperator::tryToResolveType(BaseCompiler* compiler)
{
	if (Statement::tryToResolveType(compiler))
		return true;

	if (getDotChild()->getTypeInfo().isInvalid())
	{
		if (auto st = getDotParent()->getTypeInfo().getTypedIfComplexType<StructType>())
		{
			if (auto ss = dynamic_cast<Operations::SymbolStatement*>(getDotChild().get()))
			{
				auto id = ss->getSymbol().getName();

				if (st->hasMember(id))
				{
					auto fullId = st->id.getChildId(id);

					location.test(compiler->namespaceHandler.checkVisiblity(fullId, st));

					resolvedType = st->getMemberTypeInfo(id);
					return true;
				}
			}
		}
	}

	return false;
}

bool Operations::Subscript::tryToResolveType(BaseCompiler* compiler)
{
	if (Statement::tryToResolveType(compiler) && subscriptType != ArrayStatementBase::Undefined)
		return true;

	auto parentType = getSubExpr(0)->getTypeInfo();

	if (auto td = parentType.getTypedIfComplexType<TemplatedComplexType>())
	{
		jassertfalse;
	}
	else if (auto ts = parentType.getTypedIfComplexType<SpanType>())
	{
		spanType = ts;
		subscriptType = Span;
		elementType = spanType->getElementType().withModifiers(parentType.isConst(), true);
		return true;
	}
	else if (auto ds = parentType.getTypedIfComplexType<DynType>())
	{
		dynType = ds;
		subscriptType = Dyn;
		elementType = dynType->elementType.withModifiers(parentType.isConst(), true);
		return true;
	}
	else if (getSubExpr(0)->getType() == Types::ID::Block)
	{
		subscriptType = Dyn;
		elementType = TypeInfo(Types::ID::Float, false, true);
		return true;
	}
	else if (auto st = parentType.getTypedIfComplexType<StructType>())
	{
		FunctionClass::Ptr fc = st->getFunctionClass();

		if (fc->hasSpecialFunction(FunctionClass::Subscript))
		{
			subscriptOperator = fc->getSpecialFunction(FunctionClass::Subscript);
			subscriptType = CustomObject;
			elementType = subscriptOperator.returnType;
			return true;
		}
	}

	return false;
}

void Operations::Subscript::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::DataAllocation)
	{
		tryToResolveType(compiler);
	}

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		tryToResolveType(compiler);
		getSubExpr(1)->tryToResolveType(compiler);

		List args;
		args.add(getSubExpr(0));

		if(subscriptType != ArrayStatementBase::CustomObject)
		{
			BaseCompiler::ScopedUnsafeBoundChecker sb(compiler);

			if (replaceIfOverloaded(getSubExpr(1), args, FunctionClass::SpecialSymbols::GetFrom))
				return;
		}
		
		auto indexType = getSubExpr(1)->getTypeInfo();

		if (indexType.getType() == Types::ID::Float || indexType.getType() == Types::ID::Double)
		{
			getSubExpr(1)->throwError("subscript index must be integer type");
		}

		if (subscriptType != ArrayStatementBase::CustomObject && dynType == nullptr && !getSubExpr(1)->isConstExpr() && !compiler->allowUnsafeIndexes())
		{
			auto idx = getSubExpr(1);
			idx->logWarning("unsafe index access.");
		}

		if (spanType != nullptr)
		{
			auto size = spanType->getNumElements();

			if (getSubExpr(1)->isConstExpr())
			{
				int index = getSubExpr(1)->getConstExprValue().toInt();

				if (!isPositiveAndBelow(index, size))
					getSubExpr(1)->throwError("constant index out of bounds");
			}
		}
		else if (dynType != nullptr)
		{
			// nothing to do here...
			return;
		}
		else if (subscriptType == CustomObject)
		{
			List l;
			l.add(getSubExpr(1));

			BaseCompiler::ScopedUnsafeBoundChecker subc(compiler);

			if (replaceIfOverloaded(getSubExpr(0), l, FunctionClass::Subscript))
				return;

			// nothing to do here, the type check will be done in the function itself...
			return;
		}
		else
		{
			if (getSubExpr(0)->getType() == Types::ID::Block)
				elementType = TypeInfo(Types::ID::Float, false, true);
			else
				getSubExpr(1)->throwError("Can't use []-operator");
		}
	}

}

void Operations::Compare::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		auto l = getSubExpr(0);
		auto r = getSubExpr(1);

		if (l->getType() != r->getType())
		{
			auto common = TypeInfo::commonNumericType(l->getType(), r->getType());
			if (common != Types::Dynamic)
				checkAndSetType(0, TypeInfo(common));
			else
				setTypeForChild(1, l->getTypeInfo());
		}
	}

}

void Operations::LogicalNot::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		if (getSubExpr(0)->getType() != Types::ID::Integer)
			throwError("Wrong type for logic operation");
	}

}

void Operations::PointerAccess::process(BaseCompiler* compiler, BaseScope* s)
{
	Statement::processBaseWithChildren(compiler, s);

	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		auto t = getTypeInfo();

		if (!t.isComplexType())
			throwError("Can't dereference non-complex type");
	}

}

void Operations::Negation::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

}

}
}
