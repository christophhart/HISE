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


void Operations::Function::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithoutChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::FunctionTemplateParsing)
	{
		hise::UriErrorLogger::SimpleProfiler setup("function scope setup");
		bool hasBorrowedParameter = false;
		for (const auto& arg : data.args)
		{
			if (arg.typeInfo.isBorrowedOpaque())
			{
				hasBorrowedParameter = true;
				if (!arg.typeInfo.isConst() || !arg.typeInfo.isRef())
					location.throwError("Reference-only parameters require a const reference");
			}

			if (arg.typeInfo.isReferenceOnly() && !arg.typeInfo.isRef())
				location.throwError(arg.typeInfo.toString() + " is reference-only. Pass it by reference");

			if (!arg.typeInfo.isRef() && arg.typeInfo.containsOpaqueStorage())
				location.throwError("Cannot pass " + arg.typeInfo.toString()
				                    + " by value: contains native storage. Use a reference instead");
		}

		// Check each exported overload before references are lowered to pointer arguments.
		if (compiler->validateExport && scope->getRootClassScope() == scope && data.id.isInGlobalNamespace())
			location.test(compiler->validateExport(data));

		data.description = comment;

		if (data.realtimeSafety == nullptr)
			data.initialiseRealtimeSafety();

		functionScope = new FunctionScope(scope, data.id, isHardcodedFunction);

		if (isHardcodedFunction)
			functionScope->setHardcodedClassType(hardcodedObjectType);
		
		{
			NamespaceHandler::ScopedNamespaceSetter(compiler->namespaceHandler, data.id);

			for (int i = 0; i < data.args.size(); i++)
				data.args.getReference(i).id = data.id.getChildId(parameters[i]);
		}

		functionScope->data = data;

		functionScope->parameters.addArray(parameters);
		functionScope->parentFunction = dynamic_cast<ReferenceCountedObject*>(this);

		classData = new FunctionData(data);

		if (scope->getRootClassScope() == scope)
			scope->getRootData()->addFunction(classData);
		else
			ownedMemberFunction = classData;

		setup.flush();
		if (statements == nullptr)
		{
			try
			{
				hise::UriErrorLogger::SimpleProfiler setupParser("function parser setup");
				FunctionParser p(compiler, *this);

				auto ssb = findParentStatementOfType<ScopeStatementBase>(this);

				BlockParser::ScopedScopeStatementSetter svs(&p, ssb);

				p.currentScope = functionScope;

				{
					NamespaceHandler::ScopedNamespaceSetter sns(compiler->namespaceHandler, data.id);

					
					sns.clearCurrentNamespace();

					auto fNamespace = compiler->namespaceHandler.getCurrentNamespaceIdentifier();

					

					for (auto arg : classData->args)
					{
                        compiler->namespaceHandler.addSymbol(fNamespace.getChildId(arg.id.id), arg.typeInfo, NamespaceHandler::Variable, NamespaceHandler::SymbolDebugInfo());
					}

					setupParser.flush();
					// Might be set manually from a precodegen function
					if (statements == nullptr)
					{
						hise::UriErrorLogger::SimpleProfiler body("parse function body");
						statements = p.parseStatementList();
					}

					auto specialFunctionType = (FunctionClass::SpecialSymbols)classData->getSpecialFunctionType();

					// Default constructor bodies are separate lifecycle steps. Their callers already
					// construct bases and members in declaration order, including for stack objects.
					if (specialFunctionType == FunctionClass::Constructor && !classData->args.isEmpty())
					{
						if (auto cs = dynamic_cast<ClassScope*>(scope))
						{
							if (auto st = dynamic_cast<StructType*>(cs->typePtr.get()))
							{
								auto baseSpecialFunctions = st->getBaseSpecialFunctions(specialFunctionType);

								if (!baseSpecialFunctions.isEmpty())
								{
									List l;

									for (auto& m : baseSpecialFunctions)
									{
										auto fc = new FunctionCall(location, nullptr, {m.id, m.returnType}, {});
										fc->setObjectExpression(new ThisPointer(location, TypeInfo(st, false, true)));

										l.add(fc);
									}

									for (int i = l.size() - 1; i >= 0; i--)
										statements->addStatement(l[i], true);
								}
							}
						}
					}

					// Now we might set the return type...
					if (classData->returnType.isDynamic())
					{
						hise::UriErrorLogger::SimpleProfiler deduction("deduce return type");
						Array<TypeInfo> returnTypes;

						statements->forEachRecursive([&returnTypes, compiler](Ptr s)
						{
							if (auto rt = as<ReturnStatement>(s))
							{
								if (auto r = rt->getSubExpr(0))
								{
									if (r->tryToResolveType(compiler))
									{
										returnTypes.addIfNotAlreadyThere(r->getTypeInfo());
									}
								}
							}

							return false;
						}, IterationType::NoChildInlineFunctionBlocks);

						switch (returnTypes.size())
						{
						case 0: location.throwError("expected return statement with type");
						case 1: 
						{
							auto prevT = data.returnType;

							auto newT = returnTypes[0].withModifiers(prevT.isConst(), prevT.isRef(), prevT.isStatic());

							newT.setRefCounted(false);

							classData->returnType = newT;
							data.returnType = newT;
							compiler->namespaceHandler.setTypeInfo(fNamespace, NamespaceHandler::Function, newT);

							if (auto cs = dynamic_cast<ClassScope*>(scope))
							{
								if (auto st = dynamic_cast<StructType*>(cs->typePtr.get()))
									st->setTypeForDynamicReturnFunction(data);
							}

							break;
						}
						default: location.throwError("Ambigous return types");
						}
					}
				}
			}
			catch (ParserHelpers::Error& e)
			{
				statements = nullptr;
				functionScope = nullptr;

				throw e;
			}
		}

		// Check after return type deduction so auto and explicit returns follow the same policy.
		if (data.returnType.isBorrowedOpaque() || (data.returnType.isReferenceOnly() && !data.returnType.isRef()))
			location.throwError("Cannot return a reference-only type");

		if (!data.returnType.isRef() && data.returnType.containsOpaqueStorage())
			location.throwError("Cannot return " + data.returnType.toString()
			                    + " by value: contains native storage. Use a reference instead");

		if (!data.templateParameters.isEmpty())
		{
			hise::UriErrorLogger::SimpleProfiler resolve("resolve function template parameters");
			TemplateParameterResolver resolver(collectParametersFromParentClass(this, data.templateParameters));
			resolver.process(statements);
		}

		// Check the authored use before optimisations can discard an unused alias or expression.
		if (hasBorrowedParameter)
		{
			statements->forEachRecursive([](Ptr s)
			{
				if (auto ref = as<VariableReference>(s))
				{
					if (!ref->getTypeInfo().isBorrowedOpaque())
						return false;

					if (auto call = dynamic_cast<FunctionCall*>(ref->parent.get()))
					{
						for (int i = 0; i < call->getNumArguments(); ++i)
							if (call->getArgument(i) == ref)
								return false;
					}

					ref->location.throwError("Reference-only parameters can only be forwarded directly");
				}
				return false;
			}, IterationType::NoChildInlineFunctionBlocks);
		}
	}

	COMPILER_PASS(BaseCompiler::FunctionParsing)
	{
		try
		{
			auto sTree = dynamic_cast<SyntaxTree*>(statements.get());

			sTree->setReturnType(classData->returnType);

            {
                NamespaceHandler::ScopedNamespaceSetter sns(compiler->namespaceHandler, classData->id);
                
                compiler->executePass(BaseCompiler::PreSymbolOptimization, functionScope, sTree);
            }
            
            compiler->executePass(BaseCompiler::DataAllocation, functionScope, sTree);
            compiler->executePass(BaseCompiler::DataInitialisation, functionScope, sTree);
        
			if (classData->isConst())
			{
				sTree->forEachRecursive([](Ptr p)
				{
					if (auto a = as<Assignment>(p))
					{
						if (auto dp = as<DotOperator>(a->getSubExpr(1)))
						{
							if (as<ThisPointer>(dp->getDotParent()) != nullptr)
							{
								dp->location.throwError("Can't modify const object variables");
							}
						}
					}

					return false;
				}, IterationType::AllChildStatements);
			}

            {
                NamespaceHandler::ScopedNamespaceSetter sns(compiler->namespaceHandler, classData->id);
                
                compiler->executePass(BaseCompiler::ResolvingSymbols, functionScope, sTree);
            }
            
			compiler->executePass(BaseCompiler::TypeCheck, functionScope, sTree);
			compiler->executePass(BaseCompiler::PostSymbolOptimization, functionScope, sTree);

			compiler->setCurrentPass(BaseCompiler::FunctionParsing);

			WeakReference<Statement> statementCopy = statements.get();

			classData->templateParameters = data.templateParameters;

			auto fParameters = classData->args;

			auto createInliner = scope->getGlobalScope()->shouldInlineFunction(classData->id.getIdentifier());

			auto inlineScore = sTree->getInlinerScore();

			createInliner &= isPositiveAndBelow(inlineScore, InlineScoreThreshhold);

			if (createInliner || isHardcodedFunction)
			{
				classData->inliner = Inliner::createHighLevelInliner(data.id, [sTree, fParameters](InlineData* b)
				{
					return b->toSyntaxTreeData()->makeInlinedStatementBlock(sTree, fParameters);
				});
			}

			if (!isHardcodedFunction)
			{
				if (auto st = dynamic_cast<StructType*>(dynamic_cast<ClassScope*>(scope)->typePtr.get()))
					st->addJitCompiledMemberFunction(*classData);
			}
		}
		catch (ParserHelpers::Error& e)
		{
			statements = nullptr;
			functionScope = nullptr;

			throw e;
		}
	}

	COMPILER_PASS(BaseCompiler::FunctionCompilation)
	{
		if (data.function != nullptr)
		{
			// this function is already compiled (maybe because of reordering
			// of variadic function calls)
			return;
		}

		statements->forEachRecursive([&](Statement::Ptr p)
		{
			if (auto fc = as<FunctionCall>(p))
			{
				auto inliner = fc->function.inliner;
				
				if (fc->function.function == nullptr && inliner != nullptr && inliner->precodeGenFunc)
				{
					PreCodeGenInlineData d;

					d.rootObject = fc->getObjectExpression();
					d.templateParameters = fc->function.templateParameters;
					
					auto ok = inliner->precodeGenFunc(&d);
					location.test(ok);

					for (auto f : d.functionsToCompile)
					{
						// These wrapper dependencies are discovered after ordinary call resolution.
						if (auto safety = f.functionToCompile.realtimeSafety)
							safety->addCaller(*data.realtimeSafety, data.id.toString() + ":" + String(fc->location.getLine()));

						ScopedPointer<ClassScope> internalClassScope = new ClassScope(scope, f.functionToCompile.id.getParent(), f.objType);

						ScopedPointer<Function> inf = new Function(location, f.functionToCompile.toSymbol());

						inf->data = f.functionToCompile;
						inf->hardcodedObjectType = f.objType;
						inf->isHardcodedFunction = true;
						

						auto stree = new SyntaxTree(location, f.functionToCompile.id);

						auto innerFunc = new FunctionCall(location, nullptr, f.functionToCompile.toSymbol(), {});

						auto obj = new MemoryReference(location, d.rootObject->clone(location), TypeInfo(f.objType, false, true), f.offsetFromRoot);
						innerFunc->setObjectExpression(obj);

						for (auto& a: f.functionToCompile.args)
						{
							inf->parameters.add(a.id.getIdentifier());
							auto realId = f.functionToCompile.id.getChildId(a.id.getIdentifier());
							auto p = new VariableReference(location, { realId, a.typeInfo });
							innerFunc->addArgument(p);
						}

#if 0
						for (int i = 0; i < fc->getNumArguments(); i++)
						{
							innerFunc->addArgument(fc->getArgument(i)->clone(location));
						}
#endif

						stree->addStatement(innerFunc);

						inf->statements = stree;

						compiler->executeScopedPass(BaseCompiler::FunctionTemplateParsing, internalClassScope, inf);
						compiler->executeScopedPass(BaseCompiler::FunctionParsing, internalClassScope, inf);
						compiler->executeScopedPass(BaseCompiler::FunctionCompilation, internalClassScope, inf);
						
						fc->function.function = inf->data.function;
					}
				};
			}

			return false;
		}, IterationType::AllChildStatements);

		if (scope->getRootClassScope() == scope)
		{
			auto ok = scope->getRootData()->injectFunctionPointer(data);
			jassertEqual(ok, true);
		}
		else
		{
			if (auto cs = findParentStatementOfType<ClassStatement>(this))
			{
				dynamic_cast<StructType*>(cs->classType.get())->injectMemberFunctionPointer(data, data.function);
			}
			else if (auto asClassScope = dynamic_cast<ClassScope*>(scope))
			{
				if (auto st = dynamic_cast<StructType*>(asClassScope->typePtr.get()))
				{
					st->injectMemberFunctionPointer(data, data.function);
				}
			}
			else
			{
				// Should have been catched by the other branch...
				jassertfalse;
			}
		}

		

		jassert(scope->getScopeType() == BaseScope::Class);

		compiler->setCurrentPass(BaseCompiler::FunctionCompilation);
	}
}

void FunctionCall::resolveBaseClassMethods()
{
	if(possibleMatches.isEmpty())
	{
		if(auto st = getObjectExpression()->getTypeInfo().getTypedIfComplexType<StructType>())
		{
			st->findMatchesFromBaseClasses(possibleMatches, function.id, baseOffset, baseClass);

			if(fc->isConstructor(function.id))
				possibleMatches = st->getBaseSpecialFunctions(FunctionClass::SpecialSymbols::Constructor);

			if(fc->isDestructor(function.id))
				possibleMatches = st->getBaseSpecialFunctions(FunctionClass::SpecialSymbols::Destructor);

			if(!possibleMatches.isEmpty())
				callType = BaseMemberFunction;
		}
	}
}

void Operations::FunctionCall::process(BaseCompiler* compiler, BaseScope* scope)
{
	processBaseWithChildren(compiler, scope);

	COMPILER_PASS(BaseCompiler::ResolvingSymbols)
	{
		tryToResolveType(compiler);

		if (callType != Unresolved)
			return;

		if (!hasObjectExpression)
		{
			// Functions without parent

			auto id = scope->getRootData()->getClassName().getChildId(function.id.getIdentifier());

			if (!function.id.isExplicit())
			{
				auto scopeId = scope->getScopeSymbol();
				auto fP = function.id.getParent();

				if (fP.isParentOf(scopeId))
				{
					// Nested namespace calls (eg. ranges::to0To1Step -> ranges::to0To1) can resolve
					// to the root class. It has no receiver; continue to built-in lookup below.
					auto cs = dynamic_cast<ClassScope*>(scope->getScopeForSymbol(function.id));
					if (cs != nullptr && !cs->isRootClass())
					{
						fc = cs->typePtr->getFunctionClass();
						ownedFc = fc;
						fc->addMatchingFunctions(possibleMatches, function.id);
						callType = MemberFunction;

						TypeInfo thisType(cs->typePtr.get());

						setObjectExpression(new ThisPointer(location, thisType));

						resolveBaseClassMethods();

						return;
					}
				}
			}

			if (auto nfc = compiler->getInbuiltFunctionClass())
			{
				if (nfc->hasFunction(function.id))
				{
					fc = compiler->getInbuiltFunctionClass();
					fc->addMatchingFunctions(possibleMatches, function.id);
					callType = InbuiltFunction;

					if (!function.isResolved() && possibleMatches.size() == 1)
					{
						function = possibleMatches[0];
					}

					jassert(function.isResolved());
					return;
				}
			}
			if (scope->getRootData()->hasFunction(id))
			{
				fc = scope->getRootData();
				fc->addMatchingFunctions(possibleMatches, id);
				callType = RootFunction;
				return;
			}
			else if (scope->getRootData()->hasFunction(function.id))
			{
				fc = scope->getRootData();
				fc->addMatchingFunctions(possibleMatches, function.id);
				callType = RootFunction;
				return;
			}
			else if (scope->getGlobalScope()->hasFunction(function.id))
			{
				fc = scope->getGlobalScope();
				fc->addMatchingFunctions(possibleMatches, function.id);
				callType = ApiFunction;
				return;
			}
			

			if (function.returnType.isStatic())
			{
				if (auto cs = dynamic_cast<ClassScope*>(scope->getScopeForSymbol(function.id)))
				{
					ComplexType::Ptr p;

					if (cs->isRootClass())
						p = compiler->namespaceHandler.getComplexType(function.id.getParent());
					else
						p = cs->typePtr;

					fc = p->getFunctionClass();
					ownedFc = fc;
					fc->addMatchingFunctions(possibleMatches, function.id);
					callType = StaticFunction;
					return;
				}
			}

			throwError("Unknown function " + function.getSignature());
		}

		if (getObjectExpression()->getTypeInfo().isComplexType())
		{
			if ((fc = getObjectExpression()->getTypeInfo().getComplexType()->getFunctionClass()))
			{
				ownedFc = fc.get();

				// Native placement hooks are for root construction and teardown, never user calls.
				if (getObjectExpression()->getTypeInfo().getComplexType()->ownsStorage() &&
				    (fc->isConstructor(function.id) || fc->isDestructor(function.id)))
					location.throwError("Owner lifetime is managed automatically");

				if (function.id.isExplicit())
				{
					function.id = fc->getClassName().getChildId(function.id.getIdentifier());
				}

				fc->addMatchingFunctions(possibleMatches, function.id);
				callType = MemberFunction;

				resolveBaseClassMethods();

				return;
			}
		}

		if (auto ss = dynamic_cast<SymbolStatement*>(getObjectExpression().get()))
		{
			auto symbol = ss->getSymbol();

			if ((fc = scope->getRootData()->getSubFunctionClass(symbol.id)))
			{
				// Function with registered parent object (either API class or JIT callable object)

				auto id = function.id;
				fc->addMatchingFunctions(possibleMatches, id);

				callType = ss->isApiClass(scope) ? ApiFunction : ExternalObjectFunction;
				return;
			}
			if (scope->getGlobalScope()->hasFunction(symbol.id))
			{
				jassert(function.id.isExplicit());

				// Function with globally registered object (either API class or JIT callable object)
				fc = scope->getGlobalScope()->getGlobalFunctionClass(symbol.id);

				auto id = fc->getClassName().getChildId(function.id.getIdentifier());
				fc->addMatchingFunctions(possibleMatches, id);

				callType = ss->isApiClass(scope) ? ApiFunction : ExternalObjectFunction;
				return;
			}
		}

		location.throwError("Can't resolve function call " + function.getSignature());
	}


	COMPILER_PASS(BaseCompiler::TypeCheck)
	{
		hise::UriErrorLogger::SimpleProfiler checkCall("check function call");
		jassert(fc != nullptr);

		if (callType == InbuiltFunction)
		{
			if (!function.canBeInlined())
			{
				checkBorrowedArguments(function);
				recordRealtimeDependency(function);
				jassert(function.isResolved());
				return;	
			}
		}

		if (possibleMatches.isEmpty())
		{
			String s;

			s << "Can't resolve function " << function.id.toString();

			throwError(s);
		}

		hise::UriErrorLogger::SimpleProfiler arguments("resolve argument types");
		Array<TypeInfo> parameterTypes;

		for (int i = 0; i < getNumArguments(); i++)
		{
			auto e = getArgument(i);
			e->tryToResolveType(compiler);
			parameterTypes.add(compiler->convertToNativeTypeIfPossible(e->getTypeInfo()));
		}

		arguments.flush();
		// Check the resolved SNEX types before the generic pointer ABI erases the source element type.
		if (getObjectExpression() != nullptr && getNumArguments() > 0)
		{
			if (auto dest = getObjectExpression()->getTypeInfo().getTypedIfComplexType<DynType>())
			{
				auto source = getArgument(0)->getTypeInfo().getTypedIfComplexType<ArrayTypeBase>();
				auto sourceDyn = dynamic_cast<DynType*>(source);
				auto method = function.id.getIdentifier();
				const bool to = method == Identifier("copyTo");
				const bool copy = dest->ownsStorage() && (to || method == Identifier("copyFrom")
				                                           || method == Identifier("makeCopyOf"));
				if (copy && to && getArgument(0)->getTypeInfo().isConst())
					location.throwError("Cannot copyTo a const destination");
				if (dest->ownsStorage() && getObjectExpression()->getTypeInfo().isConst()
				    && ((copy && !to) || method == Identifier("setSize")))
					location.throwError("Cannot modify a const heap");
				const bool borrow = method == Identifier("referTo") && sourceDyn != nullptr
				                    && sourceDyn->ownsStorage();
				if (borrow && getArgument(0)->getTypeInfo().isConst())
					location.throwError("Cannot bind a mutable view to a const heap");
				if ((copy || borrow) && (source == nullptr || source->getElementType() != dest->getElementType()))
					location.throwError(method.toString() + " requires an array with matching element type "
					                    + dest->getElementType().toString());
			}
		}

		if (possibleMatches.size() > 0)
		{
			FunctionClass::ResolveSorter sorter;
			possibleMatches.sort(sorter);
		}
		

		hise::UriErrorLogger::SimpleProfiler match("match overloads");
		for (auto& f : possibleMatches)
		{
			if (f.templateParameters.size() != function.templateParameters.size())
			{
				bool foundBetterMatch = false;

				for (auto& of : possibleMatches)
				{
					if (of.matchesArgumentTypes(parameterTypes) && of.matchesTemplateArguments(function.templateParameters))
					{
						// This is a better candidate with a template amount match so we'll skip this...
						foundBetterMatch = true;
						break;
					}
				}

				if (foundBetterMatch)
					continue;

				TypeInfo::List originalList;
				for (auto a : f.args)
					originalList.add(a.typeInfo);

				auto r = Result::ok();
				auto resolved = TemplateParameter::ListOps::mergeWithCallParameters(f.templateParameters, function.templateParameters, originalList, parameterTypes, r);

				location.test(r);

				f.templateParameters = resolved;
				function.templateParameters = resolved;
			}


			if (TemplateParameter::ListOps::isArgument(f.templateParameters))
			{
				// Externally defined functions don't have a specialized instantiation, so we
				// need to resolve the template parameters here...
				jassert(TemplateParameter::ListOps::isParameter(function.templateParameters));

				auto r = Result::ok();
				f.templateParameters = TemplateParameter::ListOps::merge(f.templateParameters, function.templateParameters, r);
				location.test(r);

				for (auto& a : f.args)
				{
					if (auto tcd = a.typeInfo.getTypedIfComplexType<TemplatedComplexType>())
					{
						a.typeInfo = TypeInfo(tcd->createTemplatedInstance(f.templateParameters, r), a.typeInfo.isConst(), a.typeInfo.isRef());

						location.test(r);
					}
				}
			}

			for (auto& a : f.args)
				a.typeInfo = compiler->convertToNativeTypeIfPossible(a.typeInfo);

			jassert(function.id.getIdentifier() == f.id.getIdentifier());

			if (f.matchesArgumentTypes(parameterTypes) && f.matchesTemplateArguments(function.templateParameters))
			{
				match.flush();
				recordRealtimeDependency(f);

				if (f.constexpr_ && getNumArguments() != 0 &&
					(getObjectExpression() == nullptr || !getObjectExpression()->hasSideEffect()))
				{
					bool constantArguments = true;

					for (int i = 0; i < getNumArguments(); i++)
						constantArguments &= getArgument(i)->isConstExpr();

					if (constantArguments)
					{
						if (auto classCompiler = dynamic_cast<ClassCompiler*>(compiler))
						{
							if (classCompiler->syntaxTree != nullptr)
							{
								ClassParser parser(compiler, location, 0);
								parser.currentScope = scope;
								BlockParser::ScopedScopeStatementSetter svs(&parser,
									dynamic_cast<ScopeStatementBase*>(classCompiler->syntaxTree.get()));
								auto folded = parser.evaluateConstexprCall(this, 0, false);

								if (folded->isConstExpr())
								{
									replaceInParent(new Immediate(location, folded->getConstExprValue()));
									return;
								}
							}
						}
					}
				}

				if (f.constexpr_ && getNumArguments() == 0 &&
					(getObjectExpression() == nullptr || !getObjectExpression()->hasSideEffect()))
				{
					Statement::Ptr copy = clone(location);
					auto expression = as<Expression>(copy.get());
					expression->currentCompiler = compiler;
					expression->currentScope = scope;
					auto folded = Operations::evalConstExpr(expression);

					if (folded->isConstExpr())
					{
						replaceInParent(new Immediate(location, folded->getConstExprValue()));
						return;
					}
				}

				inlineAndSetType(compiler, f);
				return;
			}
		}

		jassert(compiler == currentCompiler);

		match.flush();
		if (resolveWithParameters(parameterTypes))
			return;
			

		

		String s;
		
		s << "Can't resolve " << function.id.toString() << "(";

		for (auto pt : parameterTypes)
		{
			s << pt.toString() << ", ";
		};

		s = s.upToLastOccurrenceOf(", ", false, false);
		s << ")";

		throwError(s);
	}

}


bool Operations::FunctionCall::shouldInlineFunctionCall(BaseCompiler* compiler, BaseScope* scope) const
{
	if (!allowInlining)
		return false;

	if (callType == InbuiltFunction)
		return true;

	if (function.inliner == nullptr)
		return false;

	return scope->getGlobalScope()->getOptimizationPassList().contains(OptimizationIds::Inlining);
}

snex::jit::TypeInfo Operations::FunctionCall::getTypeInfo() const
{
	return TypeInfo(function.returnType);
}

bool Operations::FunctionCall::tryToResolveType(BaseCompiler* compiler)
{
	hise::UriErrorLogger::SimpleProfiler resolveCall("resolve call type");
	auto object = getObjectExpression();
	auto* receiver = object != nullptr ? object->getTypeInfo().getTypedIfComplexType<StructType>() : nullptr;
	location.test(compiler->namespaceHandler.checkVisiblity(function.id, receiver));

	bool ok = Statement::tryToResolveType(compiler);

	if (function.returnType.isTemplateType())
	{
		if (TemplateParameter::ListOps::readyToResolve(function.templateParameters))
		{
			auto l = collectParametersFromParentClass(this, function.templateParameters);

			TemplateParameterResolver resolver(l);
			auto r = resolver.process(function);
			location.test(r);

			ok = !function.returnType.isTemplateType() && !function.returnType.isDynamic();
		}
	}

	if (function.returnType.isDynamic())
	{
		auto prevTemplateParameters = function.templateParameters;

		if (hasObjectExpression)
		{
			auto objectType = getObjectExpression()->getTypeInfo().getComplexType();
			FunctionClass::Ptr objectFunctions = objectType->getFunctionClass();
			function = objectFunctions->getNonOverloadedFunction(function.id);
		}
		else
		{
			if (auto cType = compiler->namespaceHandler.getComplexType(function.id))
			{
				// might be a constructor with the syntax auto obj = MyObject(...);
				if (TypeInfo(cType).isReferenceOnly())
					location.throwError("Cannot construct a reference-only type");

				fc = cType->getFunctionClass();

				function.id = function.id.getChildId(function.id.getIdentifier());
				function.returnType = TypeInfo(cType, false, false);
				return true;
			}

			function = compiler->getInbuiltFunctionClass()->getNonOverloadedFunctionRaw(function.id);

			jassert(function.inliner != nullptr);
		}

		if (function.returnType.isDynamic() && function.inliner != nullptr)
		{
			jassert(function.inliner->returnTypeFunction);

			ReturnTypeInlineData rData(function);
			rData.object = this;
			rData.object->currentCompiler = compiler;
			rData.templateParameters = prevTemplateParameters;
			rData.f = function;

			auto r = function.inliner->process(&rData);

			if (!r.wasOk())
				location.throwError(r.getErrorMessage());
		}

		return function.returnType.isDynamic();
	}



	return ok;
}

Operations::FunctionCall::FunctionCall(Location l, Ptr f, const Symbol& id, const Array<TemplateParameter>& tp) :
	Expression(l)
{
#if JUCE_DEBUG
	for (auto& p : tp)
	{
		jassert(!p.isTemplateArgument());
	}
#endif

	function.id = id.id;
	function.returnType = id.typeInfo;
	function.templateParameters = tp;

	if (auto dp = dynamic_cast<DotOperator*>(f.get()))
	{
		setObjectExpression(dp->getDotParent());
	}
}

void Operations::FunctionCall::setObjectExpression(Ptr e)
{
	if (hasObjectExpression)
	{
		getObjectExpression()->replaceInParent(e);
	}
	else
	{
		hasObjectExpression = true;
		addStatement(e.get(), true);
	}
}

void Operations::FunctionCall::recordRealtimeDependency(const FunctionData& callee)
{
	if (callee.realtimeSafety == nullptr)
		return;

	if (auto scope = currentScope->getParentScopeOfType<FunctionScope>())
	{
		auto& caller = scope->data;

		if (caller.realtimeSafety != nullptr)
		{
			auto site = caller.id.toString() + ":" + String(location.getLine());
			callee.realtimeSafety->addCaller(*caller.realtimeSafety, site);
		}
	}
}

void Operations::FunctionCall::checkBorrowedArguments(const FunctionData& f)
{
	for (int i = 0; i < getNumArguments(); ++i)
	{
		const auto actual = getArgument(i)->getTypeInfo();
		const auto formal = i < f.args.size() ? f.args.getReference(i).typeInfo : TypeInfo();
		if (!actual.isReferenceOnly() && !formal.isReferenceOnly())
			continue;

		if (!formal.canBindReferenceOnly(actual))
			throwError("Reference-only arguments require a matching reference parameter");
	}
}

void Operations::FunctionCall::inlineAndSetType(BaseCompiler* compiler, const FunctionData& f)
{
	checkBorrowedArguments(f);
	if (f.runtimeSignature.isNotEmpty())
		compiler->usedRuntimeSignatures.addIfNotAlreadyThere(f.runtimeSignature);

	if (callType == RootFunction && !f.returnType.isStatic() && compiler->lacksRootReceiver(currentScope))
		throwError(BaseCompiler::cppError("Cannot call root function " + f.id.toString() + " without an instance"));

	int numArgs = f.args.size();

	for (int i = 0; i < numArgs; i++)
	{
		setTypeForChild(i + ((getObjectExpression() != nullptr) ? 1 : 0), f.args[i].typeInfo);

		if (f.args[i].isReference())
		{
			if (!canBeReferenced(getArgument(i)))
			{
				throwError("Can't use rvalues for reference parameters");
			}
		}
	}

	bool shouldInline = allowInlining;

	shouldInline &= f.canBeInlined();
	
	if (!compiler->getOptimizations().contains(OptimizationIds::Inlining))
	{
		if (f.function != nullptr)
			shouldInline = false;
	}

	if (shouldInline)
	{
		hise::UriErrorLogger::SimpleProfiler expand("expand inline call");
		auto path = findParentStatementOfType<ScopeStatementBase>(this)->getPath();

		SyntaxTreeInlineData d(this, path, f);
		d.object = getObjectExpression();

		// An expanded call no longer has a BaseMemberFunction node to adjust its receiver.
		// Inliners also need the base specialization's own template arguments and layout.
		if (callType == BaseMemberFunction && baseClass != nullptr)
			d.object = new MemoryReference(location, d.object, TypeInfo(baseClass, false, true), baseOffset);

		for (int i = 0; i < getNumArguments(); i++)
			d.args.add(getArgument(i));

		d.templateParameters = function.templateParameters;

		auto r = f.inlineFunction(&d);

		if (!r.wasOk())
			location.throwError(r.getErrorMessage());

		d.replaceIfSuccess();
		return;
	}

	if (function.templateParameters.size() != 0)
	{
		auto tempParameters = function.templateParameters;
		TypeInfo t;

		if (!function.returnType.isDynamic())
			t = function.returnType;

		function = f;
		function.templateParameters = tempParameters;
		function.returnType = t.getType() != Types::ID::Dynamic ? t : getTypeInfo();
	}
	else
		function = f;

	if (!allowInlining)
		function.inliner = nullptr;

	tryToResolveType(compiler);
}

void Operations::FunctionCall::addDefaultParameterExpressions(const FunctionData& f)
{
	int numDefinedArguments = getNumArguments();

	Statement::List args;

	for (int i = 0; i < getNumArguments(); i++)
		args.add(getArgument(i));

	for (int i = numDefinedArguments; i < f.args.size(); i++)
	{
		auto e = f.getDefaultExpression(f.args[i]);

		auto path = findParentStatementOfType<ScopeStatementBase>(this)->getPath();

		SyntaxTreeInlineData d(this, path, f);
		d.object = getObjectExpression();
		
		std::swap(d.args, args);
		
		d.templateParameters = function.templateParameters;
		auto ok = e(&d);

		location.test(ok);
		std::swap(d.args, args);
	}
	
	Array<TypeInfo> typesAfterDefault;

	for (auto a : args)
		typesAfterDefault.add(a->getTypeInfo());

	if (!f.matchesArgumentTypes(typesAfterDefault))
		location.throwError("Can't deduce proper default values");

	for (int i = numDefinedArguments; i < args.size(); i++)
	{
		addArgument(args[i]);
		SyntaxTreeInlineData::processUpToCurrentPass(this, args[i]);
	}
}

bool Operations::FunctionCall::resolveWithParameters(Array<TypeInfo> parameterTypes)
{
	// Rank each argument independently. Do not mutate the AST until a candidate wins.
	struct Candidate
	{
		FunctionData* function;
		Array<int> ranks;

		bool betterThan(const Candidate& other) const
		{
			bool better = false;
			for (int i = 0; i < ranks.size(); ++i)
			{
				if (ranks[i] > other.ranks[i])
					return false;
				better |= ranks[i] < other.ranks[i];
			}
			return better;
		}
	};

	Array<Candidate> candidates;
	for (auto& f : possibleMatches)
	{
		if (parameterTypes.size() > f.args.size())
			continue;

		Candidate candidate { &f, {} };
		auto converted = parameterTypes;
		for (int i = 0; i < parameterTypes.size(); ++i)
		{
			auto from = parameterTypes[i].getType();
			auto to = f.args.getReference(i).typeInfo;
			int rank = 0;
			if (from != to.getType() && !to.isRef() &&
				TypeInfo::commonNumericType(from, to.getType()) != Types::Dynamic)
			{
				rank = from == Types::Float && to.getType() == Types::Double ? 1 : 2;
				converted.set(i, to);
			}
			candidate.ranks.add(rank);
		}

		if (f.matchesArgumentTypesWithDefault(converted))
			candidates.add(candidate);
	}

	for (const auto& candidate : candidates)
	{
		bool best = true;
		for (const auto& other : candidates)
			if (&candidate != &other && !candidate.betterThan(other))
				best = false;
		if (!best)
			continue;

		auto& f = *candidate.function;
		recordRealtimeDependency(f);
		const int offset = getObjectExpression() != nullptr ? 1 : 0;
		for (int i = 0; i < candidate.ranks.size(); ++i)
			if (candidate.ranks[i] != 0)
				setTypeForChild(i + offset, f.args.getReference(i).typeInfo);
		addDefaultParameterExpressions(f);
		inlineAndSetType(currentCompiler, f);
		return true;
	}

	if (!candidates.isEmpty())
		throwError("Ambiguous call to " + function.id.toString());
	return false;
}

void FunctionData::setDefaultParameter(const Identifier& argId, const VariableStorage& immediateValue)
{
	auto newDefaultParameter = new DefaultParameter();
	newDefaultParameter->id = Symbol(id.getChildId(argId), TypeInfo(immediateValue.getType()));
	newDefaultParameter->expressionBuilder = [immediateValue](InlineData* b)
	{
		auto d = b->toSyntaxTreeData();
		d->args.add(new Operations::Immediate(d->location, immediateValue));
		return Result::ok();
	};

	defaultParameters.add(newDefaultParameter);
}

String FunctionData::toLabel() const
{
	auto l = id.toString().replace("::", "_");

	l = l.replace("~", "_dest");
	l << "_";
	l << Types::Helpers::getCppTypeName(returnType.getType())[0];

	for (const auto& a : args)
		l << Types::Helpers::getCppTypeName(a.typeInfo.getType())[0];

	return l;
}

String FunctionData::toMirIdentifier(const NamespacedIdentifier& id)
{
	return mir::MirDescriptorHelpers::getMangledMirIdentifier(id);
}

String FunctionData::toMirLabel(const NamespacedIdentifier& objectType) const
{
	// Use the same label formatter as descriptor-based lowering and native imports.
	mir::LoweringFunction descriptor;
	descriptor.id = id;
	descriptor.returnType = mir::LoweringType(returnType.getType());
	for (int i = 0; i < args.size(); ++i)
	{
		const auto& argument = args.getReference(i);
		descriptor.args.add({ argument.id, mir::LoweringType(argument.typeInfo.getType()) });
		String complexType;
		if (argument.typeInfo.isComplexType())
			complexType = argument.typeInfo.getComplexType()->getActualTypeString();
		else if (isPositiveAndBelow(i, mirComplexArgumentTypes.size()))
			complexType = mirComplexArgumentTypes[i];
		descriptor.complexArgumentTypes.add(complexType);
	}
	return descriptor.toMirLabel(objectType);
}

}
}
