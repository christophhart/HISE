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



struct ReturnTypeInlineData : public InlineData
{
	ReturnTypeInlineData(FunctionData& f_) :
		f(f_)
	{
		templateParameters = f.templateParameters;
	};

	bool isHighlevel() const override { return true; }

	Operations::Expression::Ptr object;
	FunctionData& f;
};


struct PreCodeGenInlineData : public InlineData
{
	struct Item
	{
		FunctionData functionToCompile; // the function that is supposed to be compiled
		ComplexType::Ptr objType;	    // the object type that is being compiled
		int offsetFromRoot;				// the byte offset for the type from the object
	};

	PreCodeGenInlineData()
	{

	}

	bool isHighlevel() const override { return true; }
	
	Operations::Expression::Ptr rootObject; // This will be a reference to the called object
	Array<Item> functionsToCompile;		    // Fill this with the functions you need to compile
};


struct SyntaxTreeInlineData : public InlineData
{
	SyntaxTreeInlineData(Operations::Statement::Ptr e_, const NamespacedIdentifier& path_, const FunctionData& originalFunction_) :
		expression(e_),
		location(e_->location),
		path(path_),
		originalFunction(originalFunction_)
	{

	}

	NamespacedIdentifier getFunctionId() const
	{
		if (auto fc = dynamic_cast<const Operations::FunctionCall*>(expression.get()))
		{
			return fc->function.id;
		}

		return NamespacedIdentifier("anonymous function");
	}

	bool isHighlevel() const override
	{
		return true;
	}

	/** Adds the function parameters as inlined parameters and converts the given syntax tree to a statement
	    block that will act as inlined function. 
	*/
	Result makeInlinedStatementBlock(SyntaxTree* syntaxTree, const Array<Symbol>& functionParameters)
	{
		hise::UriErrorLogger::SimpleProfiler build("build inline block");
		using namespace Operations;
		
		auto fc = as<FunctionCall>(expression);


		if (syntaxTree->getReturnType() == TypeInfo(Types::ID::Dynamic))
		{
			return Result::fail("must set return type before passing here");
		}

		{
			hise::UriErrorLogger::SimpleProfiler cloneTree("clone inline tree");
			target = syntaxTree->clone(location);
		}
		auto cs = as<StatementBlock>(target);

		cs->setReturnType(syntaxTree->getReturnType());

		jassert(cs != nullptr);

		if (object != nullptr)
		{
			auto thisSymbol = Symbol("this");
			auto receiver = object->clone(location);
			Statement::Ptr e = new InlinedParameter(location, thisSymbol, receiver);

			if (auto b = as<StatementBlock>(e))
			{
				jassert(b->isInlinedFunction);

				e = b->getThisExpression();
			}

			if (auto st = e->getTypeInfo().getTypedIfComplexType<StructType>())
			{
				// If the expression is already the this pointer (or a PointerAccess
				// probably resulting from a high-level inliner "this->" expression
				// it must not wrap it into a dot parent to avoid a wrong byte offset
				auto shouldAddObjectAsDotParent = [](Statement::Ptr p)
				{
					if (as<ThisPointer>(p))
						return false;

					if (as<PointerAccess>(p))
						return false;

					if (as<MemoryReference>(p))
					{
						return p->forEachRecursive([](Statement::Ptr p)
						{
							if (as<VariableReference>(p))
								return true;

							return false;
						}, Operations::IterationType::AllChildStatements);
					}

					return true;
				};

				if (shouldAddObjectAsDotParent(e))
				{
					target->forEachRecursive([st, e](Statement::Ptr p)
					{
						if (auto v = as<VariableReference>(p))
						{
							auto canBeMember = st->canBeMember(v->id.id);
							auto hasMember = canBeMember && st->hasMember(v->id.id.getIdentifier());

							

							if (hasMember)
							{
								Operations::Statement::Ptr statementToReplace = v;

								if (auto dot = as<DotOperator>(v->parent.get()))
								{
									if (as<ThisPointer>(dot->getDotParent()))
										statementToReplace = dot;
									else if (dot->getDotChild().get() == v)
										return false; // Already qualified by a different receiver.
								}

								auto newParent = e->clone(v->location);
								auto newChild = v->clone(v->location);
								statementToReplace->replaceInParent(new DotOperator(v->location, newParent, newChild));
							}
						}

						return false;
					}, IterationType::AllChildStatements);
				}
			}

			// The receiver belongs to the caller. Never rewrite its member accesses as
			// references to the callee when both have the same template class name.
			cs->addInlinedParameter(-1, thisSymbol, receiver);
		}

		if (fc != nullptr)
		{
			for (int i = 0; i < fc->getNumArguments(); i++)
			{
				auto pVarSymbol = functionParameters[i];
				Operations::Expression::Ptr e = dynamic_cast<Operations::Expression*>(fc->getArgument(i)->clone(fc->location).get());
				cs->addInlinedParameter(i, pVarSymbol, e);
			}
		}

		return Result::ok();
	}

	static void processUpToCurrentPass(Operations::Statement::Ptr currentStatement, Operations::Statement::Ptr e)
	{
		hise::UriErrorLogger::SimpleProfiler replay("replay compiler passes");
		auto c = currentStatement->currentCompiler;
        
        if(c == nullptr)
            currentStatement->throwError("No compiler");
            
		auto s = currentStatement->currentScope;

		if (auto t = dynamic_cast<Operations::StatementBlock*>(e.get()))
			s = t->createOrGetBlockScope(s);

		for (int i = 0; i <= currentStatement->currentPass; i++)
		{
			ScopedValueSetter<bool> ip(c->isProcessingInlineFunction(), true);

			auto thisPass = (BaseCompiler::Pass)i;
			BaseCompiler::ScopedPassSwitcher svs(c, thisPass);
			c->executePass(thisPass, s, e.get());
		};

		jassert(e->currentPass == currentStatement->currentPass);
	}

	bool replaceIfSuccess()
	{
		if (target != nullptr)
		{
			expression->replaceInParent(target);
			processUpToCurrentPass(expression, target);
			return true;
		}

		return false;
	}

	ParserHelpers::CodeLocation location;
	Operations::Statement::Ptr expression;
	Operations::Statement::Ptr target;
	Operations::Statement::Ptr object;
	ReferenceCountedArray<Operations::Expression> args;
	NamespacedIdentifier path;
	FunctionData originalFunction;
};

SyntaxTreeInlineData* InlineData::toSyntaxTreeData() const
{
	jassert(isHighlevel());
	return dynamic_cast<SyntaxTreeInlineData*>(const_cast<InlineData*>(this));
}

Inliner* Inliner::createConstantInt(int value)
{
	auto result = new Inliner([value](InlineData* b)
	{
		auto d = b->toSyntaxTreeData();
		d->target = new Operations::Immediate(d->location, value);
		return Result::ok();
	});
	result->constantResult = VariableStorage(value);
	return result;
}

juce::Result Inliner::process(InlineData* d) const
{
	if (dynamic_cast<ReturnTypeInlineData*>(d))
	{
		return returnTypeFunction(d);
	}

	if (d->isHighlevel() && highLevelFunc)
		return highLevelFunc(d);


	return Result::fail("Can't inline function");
}



}
}
