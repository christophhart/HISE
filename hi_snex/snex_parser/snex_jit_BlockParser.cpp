namespace snex {
namespace jit {
using namespace juce;

static Operations::Statement* getAvailableSyntaxRoot(BaseCompiler* compiler, Operations::Statement* fallback);

TypeInfo BlockParser::getDotParentType(ExprPtr e, bool allowFunctionCallObjectExpression)
{
	if (auto dp = dynamic_cast<Operations::DotOperator*>(e.get()))
		return dp->getDotParent()->getTypeInfo();
	if (auto fc = dynamic_cast<Operations::FunctionCall*>(e.get()))
	{
		if (!allowFunctionCallObjectExpression)
			return {};

		if (auto e = fc->getObjectExpression())
			return e->getTypeInfo();
	}

	return {};
}

BlockParser::ExprPtr BlockParser::createBinaryNode(ExprPtr l, ExprPtr r, std::pair<ParserHelpers::CodeLocation, TokenType> op)
{
	if (isVectorOp(op.second, l, r))
		return new Operations::VectorOp(op.first, l, op.second, r);
	else
		return new Operations::BinaryOp(op, l, r);
}

BlockParser::StatementPtr BlockParser::parseStatementList()
{
	matchIf(JitTokens::openBrace);

	auto list = new SyntaxTree(location, compiler->namespaceHandler.getCurrentNamespaceIdentifier());
	StatementPtr p = list;

	list->setParentScopeStatement(getCurrentScopeStatement());

	ScopedScopeStatementSetter svs(this, list);

	while (currentType != JitTokens::eof && currentType != JitTokens::closeBrace)
	{
		if(matchIf(JitTokens::using_))
		{
			parseUsingAlias();
			continue;
		}

		if (matchIf(JitTokens::enum_))
		{
			parseEnum();
			continue;
		}

		list->addStatement(parseStatement());
	}

	if (currentType == JitTokens::closeBrace)
		list->setCloseLocation((int)(location.location - location.program));

	matchIf(JitTokens::closeBrace);

	finaliseSyntaxTree(list);

	return p;
}



snex::jit::BlockParser::StatementPtr BlockParser::parseFunction(const Symbol& s)
{
	// The only function call that's allowed here is a Type definition
	auto typeDef = new Operations::ComplexTypeDefinition(location, { s.id }, s.typeInfo);

	InitialiserList::Ptr l = new InitialiserList();

	while (currentType != JitTokens::closeParen)
	{
		l->addChild(new InitialiserList::ExpressionChild(parseExpression()));

		if (!matchIf(JitTokens::comma))
		{
			match(JitTokens::closeParen);
			break;
		}
	}

	typeDef->addInitValues(l);

	return addConstructorToComplexTypeDef(typeDef, {s.id});
}

snex::VariableStorage BlockParser::parseConstExpression(bool isTemplateArgument)
{
	if (currentScope == nullptr)
	{
		if (currentType == JitTokens::identifier)
		{
			SymbolParser sp(*this, compiler->namespaceHandler);
			auto id = sp.parseExistingSymbol(true);
			return compiler->namespaceHandler.getConstantValue(id.id);
		}

		return parseVariableStorageLiteral();
	}
	else
	{
		ScopedTemplateArgParser s(*this, isTemplateArgument);
		ScopedValueSetter<bool> constant(parsingConstant, true);

		auto expr = parseExpression();

		expr->currentCompiler = compiler;
		expr->currentScope = currentScope;

		if (auto call = dynamic_cast<Operations::FunctionCall*>(expr.get()))
			expr = evaluateConstexprCall(call);

		if (!expr->isConstExpr())
			expr = Operations::evalConstExpr(expr);

		if (!expr->isConstExpr())
			location.throwError("Can't assign static constant to a dynamic expression");

		return expr->getConstExprValue();
	}
}


BlockParser::ExprPtr BlockParser::evaluateConstexprCall(Operations::FunctionCall* call, int depth,
	bool requiredConstant)
{
	using namespace Operations;

	if (depth >= 16)
		call->location.throwError("Recursive constexpr evaluation exceeds 16 calls");

	auto source = getCurrentScopeStatement();

	if (source == nullptr)
		return call;

	SyntaxTreeWalker functions(getAvailableSyntaxRoot(compiler, dynamic_cast<Operations::Statement*>(source)));

	while (auto function = functions.getNextStatementOfType<Function>())
	{
			if (!function->data.constexpr_ || function->data.id.getIdentifier() != call->function.id.getIdentifier() ||
			function->data.id.getParent() != call->function.id.getParent() ||
			function->data.args.size() != call->getNumArguments())
			continue;

		Array<VariableStorage> arguments;

		for (int i = 0; i < call->getNumArguments(); i++)
		{
			Statement::Ptr argumentCopy = call->getArgument(i)->clone(call->location);
			ExprPtr arg = dynamic_cast<Expression*>(argumentCopy.get());

			if (auto nested = dynamic_cast<FunctionCall*>(arg.get()))
				arg = evaluateConstexprCall(nested, depth + 1, requiredConstant);

			if (!arg->isConstExpr())
			{
				arg->currentCompiler = compiler;
				arg->currentScope = currentScope;
				arg = Operations::evalConstExpr(arg);
			}

			if (!arg->isConstExpr())
			{
				if (requiredConstant)
					call->location.throwError(function->data.id.getIdentifier().toString() +
						" cannot be evaluated at compile time: argument " + String(i + 1) + " is not constant");

				return call;
			}

			arguments.add(arg->getConstExprValue());
		}

		bool exactArguments = true;

		for (int i = 0; i < arguments.size(); i++)
			exactArguments &= function->data.args[i].typeInfo.getType() == arguments[i].getType();

		if (!exactArguments)
		{
			bool hasExactOverload = false;
			SyntaxTreeWalker overloads(getAvailableSyntaxRoot(compiler, dynamic_cast<Operations::Statement*>(source)));

			while (auto candidate = overloads.getNextStatementOfType<Function>())
			{
				if (!candidate->data.constexpr_ || candidate->data.id != function->data.id ||
					candidate->data.args.size() != arguments.size())
					continue;

				bool matches = true;

				for (int i = 0; i < arguments.size(); i++)
					matches &= candidate->data.args[i].typeInfo.getType() == arguments[i].getType();

				hasExactOverload |= matches;
			}

			if (hasExactOverload)
				continue;

			bool convertible = true;

			for (int i = 0; i < arguments.size(); i++)
			{
				auto target = function->data.args[i].typeInfo.getType();
				auto sourceType = arguments[i].getType();
				auto isScalar = [](Types::ID t)
				{
					return t == Types::ID::Integer || t == Types::ID::Float || t == Types::ID::Double;
				};

				if (!isScalar(target) || !isScalar(sourceType))
				{
					convertible = false;
					break;
				}

				arguments.set(i, VariableStorage(target, arguments[i].toDouble()));
			}

			if (!convertible)
				continue;
		}

		Statement::Ptr body = function->statements;
		ScopedPointer<FunctionScope> functionScope;

		if (body == nullptr)
		{
			// Global constants are parsed before the normal function-body pass. Parse just this
			// declaration on demand without replacing its source or compiling another program.
			functionScope = new FunctionScope(currentScope, function->data.id, false);
			functionScope->data = function->data;
			functionScope->parameters.addArray(function->parameters);

			FunctionParser parser(compiler, *function);
			parser.currentScope = functionScope;
			NamespaceHandler::ScopedNamespaceSetter sns(compiler->namespaceHandler, function->data.id);
			body = parser.parseStatementList();
		}

		if (body->getNumChildStatements() != 1)
		{
			if (requiredConstant)
				call->location.throwError(function->data.id.getIdentifier().toString() +
					" cannot be evaluated at compile time: body is not a single return expression");

			return call;
		}

		if (auto ret = dynamic_cast<ReturnStatement*>(body->getChildStatement(0).get()))
		{
			if (ret->getNumChildStatements() != 1)
				return call;

			Statement::Ptr expression = ret->getSubExpr(0)->clone(call->location);
			SyntaxTreeWalker variables(expression.get());

			while (auto variable = variables.getNextStatementOfType<VariableReference>())
			{
				for (int i = 0; i < arguments.size(); i++)
				{
					if (variable->getSymbol().id.getIdentifier() != function->data.args[i].id.getIdentifier())
						continue;

					Statement::Ptr value = new Immediate(variable->location, arguments[i]);

					if (variable == expression.get())
						expression = value;
					else
						variable->replaceInParent(value);

					break;
				}
			}

			if (auto cls = Operations::findParentStatementOfType<ClassStatement>(function))
			{
				SyntaxTreeWalker constants(expression.get());

				while (auto variable = constants.getNextStatementOfType<VariableReference>())
				{
					for (const auto& parameter : cls->getStructType()->getTemplateInstanceParameters())
					{
						if (!parameter.constantDefined ||
							variable->getSymbol().id.getIdentifier() != parameter.argumentId.getIdentifier())
							continue;

						Statement::Ptr constant = new Immediate(variable->location, parameter.constant);

						if (variable == expression.get())
							expression = constant;
						else
							variable->replaceInParent(constant);

						break;
					}
				}
			}

			auto value = dynamic_cast<Expression*>(expression.get());

			if (value == nullptr)
				return call;

			value->currentCompiler = compiler;
			value->currentScope = functionScope != nullptr ? functionScope.get() : currentScope;
			auto folded = Operations::evalConstExpr(value);

			if (auto math = dynamic_cast<FunctionCall*>(folded.get()))
			{
				if (auto constant = ConstExprEvaluator::evalConstMathFunction(math))
					folded = constant;
			}

			if (folded->isConstExpr())
				return new Immediate(call->location, folded->getConstExprValue());
		}

		if (requiredConstant)
			call->location.throwError(function->data.id.getIdentifier().toString() +
					" cannot be evaluated at compile time: return value is not constant");

		return call;
	}

	return call;
}

juce::Array<snex::jit::TemplateParameter> BlockParser::parseTemplateParameters(bool parseTemplateDefinition)
{
	Array<TemplateParameter> parameters;

	match(JitTokens::lessThan);

	while (currentType != JitTokens::greaterThan && !isEOF())
	{
		if (parseTemplateDefinition)
		{
			if (matchIf(JitTokens::int_))
			{
				auto vType = parseVariadicDots();

				auto templateId = NamespacedIdentifier(parseIdentifier());

				int defaultValue = 0;
				bool defined = false;

				if (matchIf(JitTokens::assign_))
				{
					defaultValue = parseConstExpression(true).toInt();
					defined = true;
				}

				parameters.add(TemplateParameter(templateId, defaultValue, defined, vType));
			}
			else
			{
				match(JitTokens::typename_);

				auto vType = parseVariadicDots();

				auto templateId = NamespacedIdentifier(parseIdentifier());

				TypeInfo defaultType;

				if (matchIf(JitTokens::assign_))
				{
					TypeParser tp(*this, compiler->namespaceHandler, {});
					tp.matchType();
					defaultType = tp.currentTypeInfo;
				}

				parameters.add(TemplateParameter(templateId, defaultType, vType));
			}
		}
		else
		{
			TypeParser tp(*this, compiler->namespaceHandler, {});

			if (tp.matchIfType())
			{
				auto vType = parseVariadicDots();
				TemplateParameter p(tp.currentTypeInfo, vType);

				parameters.add(p);
			}
			else
			{
				auto e = parseConstExpression(true);

				if (e.getType() != Types::ID::Integer)
					location.throwError("Can't use non-integers as template argument");

				TemplateParameter tp(e.toInt());

				parameters.add(tp);
			}
		}

		matchIf(JitTokens::comma);
	}

	match(JitTokens::greaterThan);

	return parameters;

#if 0
	Array<TemplateParameter> parameters;

	match(JitTokens::lessThan);

	while (currentType != JitTokens::greaterThan)
	{
		if (matchIfType())
		{
			TemplateParameter tp;
			tp.type = currentTypeInfo;
			parameters.add(tp);
		}

		if (currentType == JitTokens::literal)
		{
			auto v = parseVariableStorageLiteral();

			if (v.getType() == Types::ID::Integer)
			{
				TemplateParameter tp;
				tp.constant = v.toInt();
				parameters.add(tp);
			}
			else
				location.throwError("Can't use non-integers as template argument");
		}
		
		else
			location.throwError("Invalid template parameter: " + juce::String(currentType));

		matchIf(JitTokens::comma);
	}

	match(JitTokens::greaterThan);

	return parameters;
#endif
}

ComplexType::Ptr BlockParser::resolveDependentType(TemplatedComplexType& type)
{
	auto parameters = compiler->namespaceHandler.getCurrentTemplateParameters();
	if (currentScope != nullptr)
	{
		if (auto fs = currentScope->getParentScopeOfType<FunctionScope>())
		{
			if (auto owner = dynamic_cast<StructType*>(fs->getClassType().get()))
				for (const auto& parameter : owner->getTemplateInstanceParameters())
					parameters.addIfNotAlreadyThere(parameter);
			for (const auto& parameter : fs->data.templateParameters)
				parameters.addIfNotAlreadyThere(parameter);
		}
	}
	auto r = Result::ok();
	auto concrete = type.createTemplatedInstance(parameters, r);
	location.test(r);
	return concrete;
}

snex::jit::BlockParser::StatementPtr BlockParser::parseComplexTypeDefinition(bool mustBeDestructor)
{
    using namespace Operations;
    
	jassert(getCurrentComplexType() != nullptr);

	Array<NamespacedIdentifier> ids;

	

	auto typePtr = getCurrentComplexType();

	// A dependent placeholder has no constructor yet. Resolve locals before deciding
	// whether to emit the call, while leaving class template member declarations deferred.
	if (dynamic_cast<CodeParser*>(this) != nullptr)
	{
		if (auto dependent = dynamic_cast<TemplatedComplexType*>(typePtr.get()))
		{
			typePtr = resolveDependentType(*dependent);
			currentTypeInfo = TypeInfo(typePtr, currentTypeInfo.isConst(), currentTypeInfo.isRef());
		}
	}

	if (currentTypeInfo.isBorrowedOpaque())
		location.throwError("Reference-only types are only allowed as const reference parameters");

	if (currentTypeInfo.isReferenceOnly() && !currentTypeInfo.isRef())
		location.throwError("Cannot construct or copy a reference-only type");

	if (mustBeDestructor)
		currentTypeInfo = TypeInfo(Types::ID::Void);

	auto t = currentTypeInfo;

	auto rootId = compiler->namespaceHandler.getCurrentNamespaceIdentifier();

	bool isConstructor = rootId.toString() == typePtr->toString();



	if (isConstructor)
	{
		if (mustBeDestructor)
			ids.add(rootId.getChildId(FunctionClass::getSpecialSymbol(rootId, FunctionClass::Destructor)));
		else
			ids.add(rootId.getChildId(FunctionClass::getSpecialSymbol(rootId, FunctionClass::Constructor)));
	}
	else
	{
		if (mustBeDestructor)
			location.throwError("Expected destructor()");

		ids.add(rootId.getChildId(parseIdentifier()));
	}
		

	if (matchIf(JitTokens::openParen))
	{
		

 		Symbol s(ids.getFirst(), t);

		CommentAttacher ca(*this);
		compiler->namespaceHandler.addSymbol(s.id, s.typeInfo, NamespaceHandler::Function, ca.getInfo());

		auto st = parseFunction(s);

		return matchIfSemicolonAndReturn(st);
	}
	else
	{
		if (currentTypeInfo.isReferenceOnly() && (dynamic_cast<ClassParser*>(this) != nullptr
		    || currentType != JitTokens::assign_))
			location.throwError("Reference-only locals require a reference initialiser");

		while (matchIf(JitTokens::comma))
			ids.add(rootId.getChildId(parseIdentifier()));

		// Keep the declaration owned if parsing its initialiser throws before it enters the tree.
		ReferenceCountedObjectPtr<ComplexTypeDefinition> n = new ComplexTypeDefinition(location, ids, currentTypeInfo);

		CommentAttacher ca(*this);

		for (auto id : ids)
			compiler->namespaceHandler.addSymbol(id, currentTypeInfo, NamespaceHandler::Variable, ca.getInfo());

		if (matchIf(JitTokens::assign_))
		{
			if (currentType == JitTokens::openBrace)
			{
				if (t.isReferenceOnly())
					location.throwError("Cannot construct a reference-only type");
				n->addInitValues(parseInitialiserList());
			}
			else
            {
                auto expr = parseExpression();
                
                if(auto fc = as<FunctionCall>(expr))
                {
                    if(auto fa = fc->extractFirstArgumentFromConstructor(compiler->namespaceHandler))
                    {
                        expr = fa;
                    }
                }
                
				n->addStatement(expr);
            }
		}

		return addConstructorToComplexTypeDef(n.get(), ids);
	}
}

snex::jit::BlockParser::StatementPtr BlockParser::addConstructorToComplexTypeDef(StatementPtr def, const Array<NamespacedIdentifier>& ids, bool matchSemicolon)
{
	auto n = Operations::as<Operations::ComplexTypeDefinition>(def);

    currentTypeInfo = def->getTypeInfo();

	// ClassParser handles persistent members separately. Reject locals before inserting cleanup calls.
	if (!currentTypeInfo.isRef() && currentTypeInfo.requiresPersistentStorage())
	{
		location.throwError("Cannot declare local " + currentTypeInfo.toString() +
		                    ": owners must be persistent class members to avoid realtime deallocation "
		                    "at scope exit. Use a reference or a borrowed view instead");
	}

	if (!currentTypeInfo.isRef() && currentTypeInfo.isComplexType() && currentTypeInfo.getComplexType()->hasConstructor())
	{
		if (n->getSubExpr(0) != nullptr && currentTypeInfo.containsOpaqueStorage())
			location.throwError("Cannot copy-initialise " + currentTypeInfo.toString()
			                    + ": contains native storage. Use a reference instead");

		// If objects are created on the stack they might have not been finalised yet
		currentTypeInfo.getComplexType()->finaliseAlignment();

		StatementPtr cd = n;

		FunctionClass::Ptr fc = currentTypeInfo.getComplexType()->getFunctionClass();

		if (!fc->hasSpecialFunction(FunctionClass::Constructor))
		{
			location.throwError("Can't find constructor");
		}

		auto ab = new Operations::AnonymousBlock(location);
		ab->addStatement(n);

		for (auto id : ids)
		{
			FunctionClass::Ptr fc = currentTypeInfo.getComplexType()->getFunctionClass();

            FunctionData cf;
            
            if(auto singleArg = n->getSubExpr(0))
            {
                cf = fc->getConstructor({ singleArg->getTypeInfo() });
            }
            else
            {
                cf = fc->getConstructor(n->initValues);
            }
            

			if (!cf.id.isValid())
			{
				String error;
				error << "Can't find constructor that matches init values ";

				if (n->initValues != nullptr)
					error << n->initValues->toString();

				location.throwError(error);
			}
				
			
			// Use the global lifetime order for default SNEX constructors, but emit ordinary
			// calls for stack storage. Library-only types retain their custom inliners.
			if (cf.args.isEmpty() && n->getSubExpr(0) == nullptr && n->initValues == nullptr)
			{
				Operations::Statement::List steps;
				bool hasBody = false;
				auto append = [&](ComplexType& type, size_t offset)
				{
					FunctionClass::Ptr functions = type.getFunctionClass();
					auto ctor = functions->getSpecialFunction(FunctionClass::Constructor);
					auto step = new Operations::FunctionCall(location, nullptr, { ctor.id, ctor.returnType }, {});
					auto root = new Operations::VariableReference(location, Symbol(id, currentTypeInfo));
					step->setObjectExpression(new Operations::MemoryReference(location, root,
					                                                          TypeInfo(&type, false, true), (int)offset));
					steps.add(step);
					return false;
				};
				StructType::visitLifetime(currentTypeInfo, append, [&](StructType& type, size_t offset)
				{
					hasBody |= type.hasConstructorBody;
					return type.hasConstructorBody && append(type, offset);
				});
				if (hasBody)
				{
					for (auto step : steps) ab->addStatement(step);
					continue;
				}
			}

			auto call = new Operations::FunctionCall(location, nullptr, Symbol(cf.id, TypeInfo(Types::ID::Void)), {});
			auto obj = new Operations::VariableReference(location, Symbol(id, TypeInfo(currentTypeInfo)));

			call->setObjectExpression(obj);

			if (n->initValues != nullptr)
			{
				n->initValues->forEach([&](InitialiserList::ChildBase* cb)
                {
                    if (auto e = dynamic_cast<InitialiserList::ExpressionChild*>(cb))
                    {
                        call->addArgument(e->expression->clone(location));
                    }
                    else
                    {
                        VariableStorage immValue;

                        if (cb->getValue(immValue))
                            call->addArgument(new Operations::Immediate(location, immValue));
                    }

                    return false;
                });
			}
            else if(auto firstChild = n->getSubExpr(0))
            {
                // this will cover the
                // Type x = initValue;
                // syntax
                call->addArgument(firstChild->clone(location));
            }
            
			ab->addStatement(call);
		}

        if(matchSemicolon)
            match(JitTokens::semicolon);
        
		return ab;
	}

    if(matchSemicolon)
        match(JitTokens::semicolon);

	return n;
}

InitialiserList::Ptr BlockParser::parseInitialiserList()
{
	match(JitTokens::openBrace);

	InitialiserList::Ptr root = new InitialiserList();

	bool next = true;

	while (next)
	{
		if (currentType == JitTokens::openBrace)
			root->addChildList(parseInitialiserList());
		else
		{
			auto exp = parseExpression();

			if (exp->isConstExpr())
				root->addImmediateValue(exp->getConstExprValue());
			else
				root->addChild(new InitialiserList::ExpressionChild(exp));
		}
			

		next = matchIf(JitTokens::comma);
	}

	match(JitTokens::closeBrace);

	return root;
}




snex::NamespacedIdentifier BlockParser::getDotParentName(ExprPtr e)
{
	if (auto dp = dynamic_cast<Operations::DotOperator*>(e.get()))
	{
		if (auto ss = dynamic_cast<Operations::SymbolStatement*>(dp->getDotParent().get()))
		{
			return ss->getSymbol().id;
		}
	}

	return {};
}

TemplateInstance BlockParser::getTemplateInstanceFromParent(ExprPtr p, NamespacedIdentifier id)
{
	auto parentType = getDotParentType(p, true);

	TemplateParameter::List parentInstanceParameters;

	if (parentType.isTemplateType())
	{
		for (auto& tp : compiler->namespaceHandler.getCurrentTemplateParameters())
		{
			if (tp.argumentId == parentType.getTemplateId())
			{
				parentType = tp.type;
				break;
			}
		}
	}

	if (auto ct = parentType.getTypedIfComplexType<ComplexType>())
	{
		if (FunctionClass::Ptr vfc = ct->getFunctionClass())
		{
			id = vfc->getClassName().getChildId(id.getIdentifier());

			if (auto st = parentType.getTypedIfComplexType<StructType>())
			{
				const auto receiverId = id;
				parentInstanceParameters = st->getTemplateInstanceParametersForFunction(id);
				if (id != receiverId)
				{
					// An unspecialized local template is registered in the namespace before it
					// appears in the function class. It hides the same name on the base.
					TemplateInstance local(receiverId, st->getTemplateInstanceParameters());
					if (compiler->namespaceHandler.isTemplateFunction(local) && local.id == receiverId)
						return local;
				}
			}
		}
	}

	return TemplateInstance(id, parentInstanceParameters);
}

void BlockParser::parseUsingAlias()
{
	if (compiler->checkRawCpp && currentType == JitTokens::namespace_ && dynamic_cast<ClassParser*>(this))
		location.throwError(BaseCompiler::cppError("A class cannot contain a using namespace directive"));

	if (matchIf(JitTokens::namespace_))
	{
		auto id = compiler->namespaceHandler.getRootId();

		id = id.getChildId(parseIdentifier());

		while (matchIf(JitTokens::colon))
		{
			match(JitTokens::colon);
			id = id.getChildId(parseIdentifier());
		}


		auto r = compiler->namespaceHandler.addUsedNamespace(id);

		if (!r.wasOk())
			location.throwError(r.getErrorMessage());

		match(JitTokens::semicolon);
		return;
	}
	else
	{
		auto s = parseNewSymbol(NamespaceHandler::UsingAlias);

		match(JitTokens::assign_);

		if (!matchIfType({}))
			location.throwError("Expected type");

		if (currentTypeInfo.isComplexType())
			currentTypeInfo.getComplexType()->setAlias(s.id);

		s.typeInfo = currentTypeInfo;
		match(JitTokens::semicolon);
		compiler->namespaceHandler.setTypeInfo(s.id, NamespaceHandler::UsingAlias, s.typeInfo);
	}
}

void BlockParser::parseEnum()
{
	bool isClassEnum = matchIf(JitTokens::class_);

	currentTypeInfo = TypeInfo(Types::ID::Integer, true, false);

	auto enumId = parseNewSymbol(NamespaceHandler::SymbolType::Enum);

	int value = 0;

	Array<NamespaceHandler::EnumItem> items;

	match(JitTokens::openBrace);

	bool expectNext = true;

	while (!isEOF() && currentType != JitTokens::closeBrace)
	{
		if (!expectNext)
			location.throwError("expected }");

		auto enumId = parseIdentifier();

		if (matchIf(JitTokens::assign_))
		{
			value = parseConstExpression(false).toInt();
		}

		items.add({ enumId, value });
		value++;
		expectNext = matchIf(JitTokens::comma);
	}

	CommentAttacher comment(*this);
	compiler->namespaceHandler.addEnumValues(enumId.getId(), items, isClassEnum, comment.getInfo());

	match(JitTokens::closeBrace);
	match(JitTokens::semicolon);
}

bool BlockParser::isVectorOp(TokenType t, BlockParser::ExprPtr l, BlockParser::ExprPtr r /*= nullptr*/)
{
	ignoreUnused(t);

	if (auto atb = l->getTypeInfo().getTypedIfComplexType<ArrayTypeBase>())
	{
		return true;
	}

	if (r == nullptr)
		return false;

	if (auto atb = r->getTypeInfo().getTypedIfComplexType<ArrayTypeBase>())
	{
		return true;
	}

	return false;
}

Operations::Expression::Ptr BlockParser::parseExpression()
{
	return parseTernaryOperator();
}

// Retain the source distinction only until auto deduction. Both literals lower to integer storage.
struct BooleanLiteral : Operations::Immediate
{
	using Immediate::Immediate;
};

bool BlockParser::deducesBool(ExprPtr expr)
{
	using namespace Operations;
	if (as<Compare>(expr) || as<LogicalNot>(expr) || as<BooleanLiteral>(expr))
		return true;
	if (auto binary = as<BinaryOp>(expr))
		return binary->isLogicOp();
	if (auto ternary = as<TernaryOp>(expr))
		return deducesBool(ternary->getSubExpr(1)) && deducesBool(ternary->getSubExpr(2));
	return false;
}

BlockParser::ExprPtr BlockParser::contextualBool(ExprPtr expr)
{
	if (auto literal = Operations::as<Operations::Immediate>(expr))
		return new BooleanLiteral(expr->location, int(literal->v.toDouble() != 0.0));
	if (deducesBool(expr))
		return expr;

	auto loc = expr->location;
	return new Operations::Compare(loc, expr, new Operations::Immediate(loc, 0), JitTokens::notEquals);
}

BlockParser::ExprPtr BlockParser::parseTernaryOperator()
{
	ExprPtr condition = parseLogicalOr();

	if (matchIf(JitTokens::question))
	{
		ExprPtr trueBranch = parseExpression();
		match(JitTokens::colon);
		ExprPtr falseBranch = parseExpression();
		return new Operations::TernaryOp(location, contextualBool(condition), trueBranch, falseBranch);
	}

	return condition;
}


BlockParser::ExprPtr BlockParser::parseLogicalOr()
{
	ExprPtr left = parseLogicalAnd();

	while (currentType == JitTokens::logicalOr)
	{
		auto op = matchAndReturnLocationAndToken(currentType);
		// Parse both operands, but keep unreachable calls out of the realtime dependency graph at O0.
		left = contextualBool(left);
		auto right = contextualBool(parseLogicalAnd());
		if (!left->isConstExpr() || left->getConstExprValue().toInt() == 0)
			left = new Operations::TernaryOp(op.first, left, new BooleanLiteral(op.first, 1), right);
	}

	return left;
}

BlockParser::ExprPtr BlockParser::parseLogicalAnd()
{
	ExprPtr left = parseEquality();

	while (currentType == JitTokens::logicalAnd)
	{
		auto op = matchAndReturnLocationAndToken(currentType);
		left = contextualBool(left);
		auto right = contextualBool(parseEquality());
		if (!left->isConstExpr() || left->getConstExprValue().toInt() != 0)
			left = new Operations::TernaryOp(op.first, left, right, new BooleanLiteral(op.first, 0));
	}

	return left;
}

BlockParser::ExprPtr BlockParser::parseEquality()
{
	ExprPtr left = parseRelational();

	while (currentType == JitTokens::equals || currentType == JitTokens::notEquals)
	{
		auto op = matchAndReturnLocationAndToken(currentType);
		left = new Operations::Compare(op.first, left, parseRelational(), op.second);
	}

	return left;
}

BlockParser::ExprPtr BlockParser::parseRelational()
{
	ExprPtr left = parseSum();

	while (currentType == JitTokens::greaterThan || currentType == JitTokens::greaterThanOrEqual ||
	       currentType == JitTokens::lessThan || currentType == JitTokens::lessThanOrEqual)
	{
		// A closing angle bracket belongs to the enclosing template argument list.
		if (isParsingTemplateArgument && currentType == JitTokens::greaterThan)
			break;

		auto op = matchAndReturnLocationAndToken(currentType);
		left = new Operations::Compare(op.first, left, parseSum(), op.second);
	}

	return left;
}

BlockParser::ExprPtr BlockParser::parseSum()
{
	ExprPtr left = parseProduct();

	while (currentType == JitTokens::plus || currentType == JitTokens::minus)
	{
		auto op = matchAndReturnLocationAndToken(currentType);
		left = createBinaryNode(left, parseProduct(), op);
	}

	return left;
}


BlockParser::ExprPtr BlockParser::parseProduct()
{
	ExprPtr left(parseTerm());

	while (currentType == JitTokens::times ||
		   currentType == JitTokens::divide ||
		   currentType == JitTokens::modulo)
	{
		auto op = matchAndReturnLocationAndToken(currentType);
		ExprPtr right(parseTerm());
		left = createBinaryNode(left, right, op);
	}

	return left;
}



BlockParser::ExprPtr BlockParser::parseTerm()
{
	if (matchIf(JitTokens::openParen))
	{
		if (matchIfType({}))
		{
			if (currentTypeInfo.isTemplateType())
			{
				match(JitTokens::closeParen);
				return parseExpression();
			}

			if (currentTypeInfo.isComplexType())
				location.throwError("Can't cast to " + currentTypeInfo.toString());

			return parseCast(currentTypeInfo.getType());
		}
		else
		{
			auto result = parseExpression();
			match(JitTokens::closeParen);
			return result;
		}
	}
	else
		return parseUnary();
}


BlockParser::ExprPtr BlockParser::parseCast(Types::ID type)
{
	match(JitTokens::closeParen);
	ExprPtr source(parseTerm());
	return new Operations::Cast(location, source, type);
}


BlockParser::ExprPtr BlockParser::parseUnary()
{
	if (matchIf(JitTokens::times))
	{
		match(JitTokens::this_);

		auto p = parseThis();

		return new Operations::PointerAccess(location, p);
	}

	if (matchIf(JitTokens::this_))
	{
		auto p = parseThis();

		if (matchIf(JitTokens::pointer_))
		{
			auto c = parseReference(false);
			auto d = new Operations::DotOperator(location, p, c);

			return parseDotOperator(d);
		}
	}

	if (currentType == JitTokens::identifier ||
		currentType == JitTokens::literal ||
		currentType == JitTokens::minus ||
		currentType == JitTokens::plusplus ||
		currentType == JitTokens::minusminus)
	{
		return parseFactor();
	}
	else if (matchIf(JitTokens::true_))
	{
		return new BooleanLiteral(location, 1);
	}
	else if (matchIf(JitTokens::false_))
	{
		return new BooleanLiteral(location, 0);
	}
	else if (matchIf(JitTokens::plus))
	{
		auto term = parseTerm();
		if (deducesBool(term))
			return new Operations::Cast(location, term, Types::Integer);
		return term;
	}
	else if (currentType == JitTokens::logicalNot)
	{
		auto op = matchAndReturnLocation(JitTokens::logicalNot);
		return new Operations::LogicalNot(op, contextualBool(parseTerm()));
	}
	else
	{
		location.throwError("Parsing error");
	}

	return nullptr;
}


snex::jit::BlockParser::ExprPtr BlockParser::parseThis()
{
	if (auto fs = currentScope->getParentScopeOfType<FunctionScope>())
	{
		if (auto typePtr = fs->getClassType())
			return new Operations::ThisPointer(location, TypeInfo(typePtr, false, true));
        else
        {
            jassertfalse;
        }
	}

	location.throwError("Can't use this pointer outside of class method");
	return nullptr;
}

BlockParser::ExprPtr BlockParser::parseFactor()
{
	if (matchIf(JitTokens::plusplus))
	{
		ExprPtr expr = parseReference();
		return new Operations::Increment(location, expr, true, false);
	}
	if (matchIf(JitTokens::minusminus))
	{
		ExprPtr expr = parseReference();
		return new Operations::Increment(location, expr, true, true);
	}
	if (currentType == JitTokens::minus)
	{
		auto op = matchAndReturnLocation(JitTokens::minus);

		if (currentType == JitTokens::literal)
			return parseLiteral(true);

		return new Operations::Negation(op, parseTerm());
	}
	//	else return parseSymbolOrLiteral();
	else if (currentType == JitTokens::identifier)
	{
		return parsePostSymbol();
	}
	else
		return parseLiteral();
}


BlockParser::ExprPtr BlockParser::parseDotOperator(ExprPtr p)
{
	while (matchIf(JitTokens::dot))
	{
		const bool explicitTemplate = matchIf(JitTokens::template_);
		if (auto symbol = dynamic_cast<Operations::VariableReference*>(p.get()))
		{
			symbol->tryToResolveType(compiler);

			if (auto st = symbol->getTypeInfo().getTypedIfComplexType<StructType>())
			{
				auto constantId = st->id.getChildId(Identifier(currentValue.toString()));
				auto value = compiler->namespaceHandler.getConstantValue(constantId);

				if (!explicitTemplate && !value.isVoid())
				{
					match(JitTokens::identifier);
					p = new Operations::Immediate(location, value);
					continue;
				}
			}
		}

		auto e = parseReference(false);
		if (explicitTemplate && currentType != JitTokens::lessThan)
			location.throwError("Expected template arguments after member name");
		auto dp = new Operations::DotOperator(location, p, e);
		p = dp;
		dp->tryToResolveType(compiler);
	}

	return parseSubscript(p);
}


BlockParser::ExprPtr BlockParser::parseSubscript(ExprPtr p)
{
	bool found = false;

	while (matchIf(JitTokens::openBracket))
	{
		ExprPtr idx = parseExpression();

		match(JitTokens::closeBracket);
		p = new Operations::Subscript(location, p, idx);
		found = true;
	}

	return found ? parseDotOperator(p) : parseCall(p);
}



BlockParser::ExprPtr BlockParser::parseCall(ExprPtr p)
{
	hise::UriErrorLogger::SimpleProfiler parseCallTimer("parse call");
	using namespace Operations;

	bool found = false;
	auto r = Result::ok();

	auto functionLocation = location;

	Array<TemplateParameter> templateParameters;

	auto fSymbol = getCurrentSymbol();


	if (currentType == JitTokens::lessThan)
	{
		auto tId = getTemplateInstanceFromParent(p, fSymbol.id);

		NamespaceHandler::ScopedTemplateParameterSetter psp(compiler->namespaceHandler, tId.tp);

		if (compiler->namespaceHandler.isTemplateFunction(tId))
		{
			templateParameters = parseTemplateParameters(false);

			auto numProvided = templateParameters.size();

			if (TemplateParameter::ListOps::isVariadicList(templateParameters))
			{
				auto currentParameters = compiler->namespaceHandler.getCurrentTemplateParameters();
				TemplateParameter::ListOps::expandIfVariadicParameters(templateParameters, currentParameters);
				numProvided = templateParameters.size();
			}

			auto to = compiler->namespaceHandler.getTemplateObject(tId, numProvided);

			if (TemplateParameter::ListOps::isValidTemplateAmount(to.argList, numProvided))
			{
				compiler->namespaceHandler.createTemplateFunction(tId, templateParameters, r);
				location.test(r);
			}
		}
	}

	// Template type deduction...
	bool resolveAfterArgumentParsing = false;

	if (auto ct = getDotParentType(p, false).getTypedIfComplexType<ComplexType>())
	{
		if (auto tc = dynamic_cast<TemplatedComplexType*>(ct))
			ct = resolveDependentType(*tc).get();

		FunctionClass::Ptr vfc = ct->getFunctionClass();

		auto mId = vfc->getClassName().getChildId(fSymbol.getName());

		Array<FunctionData> matches;
		vfc->addMatchingFunctions(matches, mId);

		// Inherited native templates need their return-type inliner before parsing chained calls.
		if (matches.isEmpty())
		{
			if (auto st = dynamic_cast<StructType*>(ct))
			{
				int offset = 0;
				ComplexType::Ptr base;
				st->findMatchesFromBaseClasses(matches, mId, offset, base);
			}
		}

		auto f = matches.getFirst();

		if (parsingConstant && matches.size() == 1 && f.inliner != nullptr &&
			!f.inliner->constantResult.isVoid() && as<VariableReference>(p->getSubExpr(0)) != nullptr)
		{
			match(JitTokens::openParen);
			match(JitTokens::closeParen);
			return new Immediate(functionLocation, f.inliner->constantResult);
		}

		if (!f.templateParameters.isEmpty() && templateParameters.isEmpty())
		{
			if (currentType == JitTokens::lessThan)
			{
				templateParameters = parseTemplateParameters(false);
			}
			else
			{
				resolveAfterArgumentParsing = true;
			}
		}

		if (matches.size() > 1 && !templateParameters.isEmpty())
		{
			for (const auto& m : matches)
			{
				if (m.matchesTemplateArguments(templateParameters))
				{
					f = m;
					break;
				}
			}
		}
		else
		{
			if (!resolveAfterArgumentParsing &&
				TemplateParameter::ListOps::isArgument(f.templateParameters))
			{
				// externally defined functions might not have template arguments, but are already in parameter
				// format

				templateParameters = TemplateParameter::ListOps::merge(f.templateParameters, templateParameters, r);
				location.test(r);
			}
		}

		if (auto il = f.inliner)
		{
			if (il->returnTypeFunction)
			{
				ReturnTypeInlineData rt(f);

				rt.object = p->getSubExpr(0); // can be either dot parent or object expression of function call
				rt.object->currentCompiler = compiler;
				rt.templateParameters = templateParameters;

				r = il->process(&rt);
				location.test(r);

				f.templateParameters = TemplateParameter::ListOps::merge(f.templateParameters, templateParameters, r);
				location.test(r);

				fSymbol = Symbol(f.id, f.returnType);
				resolveAfterArgumentParsing = f.returnType.isDynamic();
			}
		}

		

		if (!f.returnType.isDynamic())
		{
			fSymbol = Symbol(f.id, f.returnType);
			jassert(fSymbol.resolved);
		}

	}



	FunctionData nf;

	if (auto nfc = compiler->getInbuiltFunctionClass())
	{
		nf = compiler->getInbuiltFunctionClass()->getNonOverloadedFunction(fSymbol.id);
	}



	if (nf.isResolved())
	{
		if (nf.returnType.isDynamic())
		{
			if (nf.inliner == nullptr || !nf.inliner->returnTypeFunction)
				location.throwError("Can't deduce return type");

			if (templateParameters.isEmpty())
				resolveAfterArgumentParsing = true;
			else
				jassertfalse;
		}
	}



	while (matchIf(JitTokens::openParen))
	{
		if (auto dot = as<DotOperator>(p))
		{
			if (auto s = as<SymbolStatement>(dot->getDotParent()))
			{
				auto symbol = s->getSymbol();
				auto parentSymbol = symbol.id;

				if (compiler->namespaceHandler.isStaticFunctionClass(parentSymbol))
				{
					fSymbol.id = parentSymbol.getChildId(fSymbol.id.getIdentifier());
					fSymbol.resolved = false;
					p = nullptr;
				}
			}
		}

		

		auto f = new FunctionCall(functionLocation, p, fSymbol, templateParameters);

		while (!isEOF() && currentType != JitTokens::closeParen)
		{
			f->addArgument(parseExpression());
			matchIf(JitTokens::comma);
		};

		p = f;
		found = true;

		if (resolveAfterArgumentParsing)
		{
			f->tryToResolveType(compiler);
		}

		match(JitTokens::closeParen);
	}

	if (auto f = as<FunctionCall>(p))
	{
		auto fId = getTemplateInstanceFromParent(f, f->function.id);

		if (compiler->namespaceHandler.isTemplateFunction(fId))
		{
			auto numProvided = f->function.templateParameters.size();

			auto to = compiler->namespaceHandler.getTemplateObject(fId, numProvided);

			if (!to.id.isValid())
			{
				auto matches = compiler->namespaceHandler.getAllTemplateObjectsWith(fId);

				if (matches.size() == 1)
					to = matches.getFirst();
				else
				{
					for (auto& m : matches)
					{
						if (TemplateParameter::ListOps::isValidTemplateAmount(m.argList, numProvided))
						{
							to = m;
							break;
						}
					}
				}
			}

			if (!to.id.isValid())
			{
				String s;
				s << "Can't deduce template function" << f->function.getSignature({});
				location.throwError(s);
			}

			if (numProvided != to.argList.size())
			{
				TypeInfo::List callParameters;

				for (int i = 0; i < f->getNumArguments(); i++)
					callParameters.add(f->getArgument(i)->getTypeInfo());

				auto originalList = to.functionArgs();

				if (callParameters.size() < originalList.size())
				{
					// We need to add default values...
					int numDefinedArgs = callParameters.size();

					for (int i = numDefinedArgs; i < originalList.size(); i++)
					{
						callParameters.add(f->function.args[i].typeInfo);
					}
				}

				// A non-template overload can share this name and take more arguments.
				// Leave it for overload resolution rather than deducing an incompatible template.
				if (callParameters.size() == originalList.size())
				{
					auto deduced = TemplateParameter::ListOps::mergeWithCallParameters(
						to.argList, templateParameters, originalList, callParameters, r);

					if (!deduced.isEmpty())
					{
						f->function.templateParameters = TemplateParameter::ListOps::merge(to.argList, deduced, r);
						location.test(r);
						compiler->namespaceHandler.createTemplateFunction(fId, f->function.templateParameters, r);
						location.test(r);
					}
				}
			}
		}


	}



	return found ? parseDotOperator(p) : p;
}



BlockParser::ExprPtr BlockParser::parsePostSymbol()
{
	auto expr = parseReference();

	expr = parseDotOperator(expr);

	if (matchIf(JitTokens::plusplus))
		expr = new Operations::Increment(location, expr, false, false);
	else if (matchIf(JitTokens::minusminus))
		expr = new Operations::Increment(location, expr, false, true);

	return expr;
}




bool BlockParser::isInheritedTemplateMethod(StructType& st, NamespacedIdentifier name) const
{
	const auto method = st.id.getChildId(name.getIdentifier());
	if (compiler->namespaceHandler.resolve(name).wasOk() && name != method) return false;

	FunctionClass::Ptr fc = st.getFunctionClass();
	if (fc->hasFunction(method)) return false;

	Array<FunctionData> matches;
	int offset = 0;
	ComplexType::Ptr base;
	st.findMatchesFromBaseClasses(matches, method, offset, base);
	for (const auto& f : matches)
		if (!f.templateParameters.isEmpty()) return true;
	return false;
}

BlockParser::ExprPtr BlockParser::parseReference(bool mustBeResolvedAtCompileTime)
{
	hise::UriErrorLogger::SimpleProfiler parseReferenceTimer("parse reference");
	if (matchIf(JitTokens::this_))
	{
		match(JitTokens::pointer_);

		if (auto fs = currentScope->getParentScopeOfType<FunctionScope>())
		{
			if (auto typePtr = fs->getClassType())
			{
				auto p = new Operations::ThisPointer(location, TypeInfo(typePtr, false, true));
				auto c = parseReference(false);
				auto d = new Operations::DotOperator(location, p, c);

				return parseDotOperator(d);
			}
		}

		location.throwError("Can't use this pointer outside of class method");
	}

	auto varLocation = location;

	if (currentType == JitTokens::identifier)
	{
		auto classId = NamespacedIdentifier(Identifier(currentValue.toString()));
		auto next = ParserHelpers::TokenIterator(*this);
		next.skip();

		// Native base methods need not have a namespace symbol. Resolve an inherited template
		// against the concrete receiver before treating '<' as a comparison.
		if (mustBeResolvedAtCompileTime && next.currentType == JitTokens::lessThan && currentScope != nullptr)
		{
			auto fs = currentScope->getParentScopeOfType<FunctionScope>();
			auto st = fs != nullptr ? dynamic_cast<StructType*>(fs->getClassType().get()) : nullptr;
			if (st != nullptr && isInheritedTemplateMethod(*st, classId))
			{
				auto member = parseReference(false);
				return new Operations::DotOperator(varLocation, parseThis(), member);
			}
		}

		StructType* staticType = nullptr;

		if (next.currentType == JitTokens::lessThan && compiler->namespaceHandler.isTemplateClassId(classId))
		{
			match(JitTokens::identifier);
			auto arguments = parseTemplateParameters(false);
			Result r = Result::ok();
			auto type = compiler->namespaceHandler.createTemplateInstantiation({ classId, {} }, arguments, r);
			location.test(r);
			staticType = dynamic_cast<StructType*>(type.get());

			if (staticType == nullptr)
				location.throwError("Expected a class template before ::");
		}
		else if (next.currentType == JitTokens::double_colon &&
			compiler->namespaceHandler.getSymbolType(classId) == NamespaceHandler::UsingAlias)
		{
			staticType = compiler->namespaceHandler.getAliasType(classId).getTypedIfComplexType<StructType>();

			if (staticType != nullptr)
				match(JitTokens::identifier);
		}

		if (staticType != nullptr)
		{
			match(JitTokens::double_colon);
			auto memberId = staticType->id.getChildId(parseIdentifier());
			// A type alias can qualify a nested enum, e.g. Node::Parameters::Gain.
			if (compiler->namespaceHandler.getSymbolType(memberId) == NamespaceHandler::Enum
			    && matchIf(JitTokens::double_colon))
				memberId = memberId.getChildId(parseIdentifier());

			auto value = compiler->namespaceHandler.getConstantValue(memberId);

			if (!value.isVoid())
				return new Operations::Immediate(varLocation, value);

			currentSymbol = Symbol(memberId, compiler->namespaceHandler.getVariableType(memberId));
			return new Operations::VariableReference(varLocation, getCurrentSymbol());
		}
	}

	if (mustBeResolvedAtCompileTime)
		parseExistingSymbol();
	else
	{
		currentTypeInfo = {};
		currentSymbol = Symbol(parseIdentifier());
	}

	if (mustBeResolvedAtCompileTime && currentScope != nullptr && (parsingConstant || currentType == JitTokens::dot))
	{
		if (auto fs = currentScope->getParentScopeOfType<FunctionScope>())
		{
			if (auto st = dynamic_cast<StructType*>(fs->getClassType().get()))
			{
				for (const auto& tp : st->getTemplateInstanceParameters())
					if (tp.constantDefined && tp.argumentId == currentSymbol.id)
						return new Operations::Immediate(varLocation, VariableStorage(tp.constant));

				auto name = currentSymbol.id.getIdentifier();
				if (currentSymbol.id.getParent() == st->id && st->hasMember(name))
					currentSymbol = Symbol(currentSymbol.id, st->getMemberTypeInfo(name));
			}
		}
	}

	for (const auto& tp : compiler->namespaceHandler.getCurrentTemplateParameters())
	{
		if (tp.argumentId == currentSymbol.id)
		{
			jassert(tp.constantDefined);
			return new Operations::Immediate(varLocation, VariableStorage(tp.constant));
		}
	}

	return new Operations::VariableReference(varLocation, getCurrentSymbol());
}

BlockParser::ExprPtr BlockParser::parseLiteral(bool isNegative)
{
	auto literalLocation = location;
	auto v = parseVariableStorageLiteral();

	if (isNegative)
	{
		if (v.getType() == Types::ID::Integer) v = VariableStorage(v.toInt() * -1);
		else if (v.getType() == Types::ID::Float)   v = VariableStorage(v.toFloat() * -1.0f);
		else if (v.getType() == Types::ID::Double)  v = VariableStorage(v.toDouble() * -1.0);
	}

	return new Operations::Immediate(literalLocation, v);
}



}
}

