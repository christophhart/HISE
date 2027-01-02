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


snex::jit::BlockParser::StatementPtr CodeParser::parseStatementToBlock()
{
	if (matchesWithoutSkip(JitTokens::openBrace))
	{
		return parseStatementBlock();
	}
	else
	{
		auto scopeIdToUse = compiler->namespaceHandler.getCurrentNamespaceIdentifier();
		auto body = new Operations::StatementBlock(location, scopeIdToUse);
		body->addStatement(parseStatement());
		return body;
	}
}

snex::jit::BlockParser::StatementPtr CodeParser::parseStatementBlock()
{
	auto blockLocation = matchAndReturnLocation(JitTokens::openBrace);

	auto parentPath = getCurrentScopeStatement()->getPath();
	auto scopePath = compiler->namespaceHandler.getCurrentNamespaceIdentifier();

	if (parentPath == scopePath)
		scopePath = compiler->namespaceHandler.createNonExistentIdForLocation(parentPath, blockLocation.getLine());

	blockLocation.calculateLineIfEnabled(compiler->namespaceHandler.shouldCalculateNumbers());
	auto startPos = blockLocation.getXYPosition();

	NamespaceHandler::ScopedNamespaceSetter sns(compiler->namespaceHandler, scopePath);

	ScopedPointer<Operations::StatementBlock> b = new Operations::StatementBlock(blockLocation, scopePath);

	b->setParentScopeStatement(getCurrentScopeStatement());

	ScopedScopeStatementSetter svs(this, b.get());

	while (!isEOF() && currentType != JitTokens::closeBrace)
	{
		while (matchIf(JitTokens::using_))
			parseUsingAlias();

		b->addStatement(parseStatement().get());
	}

	CommentAttacher ca(*this);

	auto closeLocation = matchAndReturnLocation(JitTokens::closeBrace);

	closeLocation.calculateLineIfEnabled(compiler->namespaceHandler.shouldCalculateNumbers());
	b->setCloseLocation((int)(closeLocation.location - closeLocation.program));
	compiler->namespaceHandler.setNamespacePosition(scopePath, startPos, closeLocation.getXYPosition(), ca.getInfo());

	return b.release();
}

BlockParser::StatementPtr CodeParser::parseStatement(bool mustHaveSemicolon)
{
	while (currentType == JitTokens::semicolon)
		match(JitTokens::semicolon);

	if (currentType == JitTokens::constexpr_ || matchIf(JitTokens::static_))
	{
		if (!matchIf(JitTokens::const_))
			match(JitTokens::constexpr_);

		if (!matchIfType({}))
			location.throwError("Expected type");

		if (currentTypeInfo.isComplexType())
			location.throwError("Can't define static const complex types");

		auto s = parseNewSymbol(NamespaceHandler::Constant);

		match(JitTokens::assign_);

		auto value = parseConstExpression(false);

		compiler->namespaceHandler.addConstant(s.id, value);

		match(JitTokens::semicolon);
		return parseStatement();
	}

	if (matchesWithoutSkip(JitTokens::if_))
		return(parseIfStatement());
	else if (matchesWithoutSkip(JitTokens::openBrace))
		return matchIfSemicolonAndReturn(parseStatementBlock());
	else if (matchesWithoutSkip(JitTokens::return_))
		return matchSemicolonAndReturn(parseReturnStatement(), mustHaveSemicolon);
	else if (matchesWithoutSkip(JitTokens::break_))
		return matchSemicolonAndReturn(new Operations::ControlFlowStatement(matchAndReturnLocation(JitTokens::break_), true), mustHaveSemicolon);
	else if (matchesWithoutSkip(JitTokens::continue_))
		return matchSemicolonAndReturn(new Operations::ControlFlowStatement(matchAndReturnLocation(JitTokens::continue_), false), mustHaveSemicolon);
	else if (matchesWithoutSkip(JitTokens::while_))
		return parseWhileLoop();
	else if (matchesWithoutSkip(JitTokens::for_))
		return parseLoopStatement();

	if (matchIfType({}))
	{
		if (currentTypeInfo.isComplexType())
			return parseComplexTypeDefinition();
		else
			return matchSemicolonAndReturn(parseVariableDefinition(), mustHaveSemicolon);
	}
	else
		return matchSemicolonAndReturn(parseAssignment(), mustHaveSemicolon);
}

BlockParser::StatementPtr CodeParser::parseReturnStatement()
{
	auto l = matchAndReturnLocation(JitTokens::return_);

	if (currentType == JitTokens::semicolon)
		return new Operations::ReturnStatement(l, nullptr);
	else
		return new Operations::ReturnStatement(l, parseExpression());

}

snex::jit::BlockParser::StatementPtr CodeParser::parseVariableDefinition()
{
    using namespace Operations;
    
	SymbolParser sp(*this, compiler->namespaceHandler);

	ExprPtr target;
	Symbol s;

	CommentAttacher ca(*this);

	if (currentTypeInfo.isDynamic())
		s = sp.parseNewDynamicSymbolSymbol(NamespaceHandler::Unknown);
	else
		s = sp.parseNewSymbol(NamespaceHandler::Unknown);

	auto varLocation = location;

	

	

	

	match(JitTokens::assign_);
	ExprPtr expr = parseExpression();

    if(auto fc = as<FunctionCall>(expr))
    {
        if(auto e = fc->extractFirstArgumentFromConstructor(compiler->namespaceHandler))
        {
            s.typeInfo = fc->getTypeInfo();
            expr = e;
        }
    }
    
	if (s.typeInfo.isDynamic())
	{
		if (deducesBool(expr))
			varLocation.throwError("auto would deduce bool in C++; declare an explicit int instead");

		if (expr->tryToResolveType(compiler))
		{
			bool isConst = s.isConst();
			bool isRef = s.isReference();

			auto source = expr->getTypeInfo();
			if (isRef && source.isReferenceOnly() && source.isConst())
				isConst = true;

			s.typeInfo = source.withModifiers(isConst, isRef);
		}
	}

	if (s.typeInfo.isBorrowedOpaque())
		varLocation.throwError("Cannot store or alias a reference-only parameter");

	if (s.typeInfo.isReferenceOnly() && !s.typeInfo.isRef())
		varLocation.throwError("Cannot copy a reference-only type. Use auto& instead");

	if (compiler->namespaceHandler.getSymbolType(s.id) != NamespaceHandler::Unknown)
		location.throwError("Duplicate symbol " + s.toString());
	
	compiler->namespaceHandler.addSymbol(s.id, s.typeInfo, NamespaceHandler::Variable, ca.getInfo());

	if (s.typeInfo.isComplexType())
	{
        Array<NamespacedIdentifier> ids = { s.id };
		target = new Operations::ComplexTypeDefinition(location, ids, s.typeInfo);
		target->addStatement(expr);
        
        return addConstructorToComplexTypeDef(target, ids, false);
	}
	else
	{
		target = new Operations::VariableReference(varLocation, s);
		return new Operations::Assignment(location, target, JitTokens::assign_, expr, true);
	}
}

snex::jit::BlockParser::StatementPtr CodeParser::parseLoopStatement()
{
	auto forLocation = matchAndReturnLocation(JitTokens::for_);

	match(JitTokens::openParen);

	matchType({});

	auto iteratorType = currentTypeInfo;

	// has to be done manually because the normal symbol parser consumes the ':' token...
	auto iteratorId = parseIdentifier();

	if(matchIf(JitTokens::colon))
	{
		ExprPtr loopBlock = parseExpression();

		match(JitTokens::closeParen);

		location.calculatePosition(false, false);

		auto id = compiler->namespaceHandler.createNonExistentIdForLocation({}, location.getLine());

		Symbol iteratorSymbol(id.getChildId(iteratorId), iteratorType);

		NamespaceHandler::ScopedNamespaceSetter sns(compiler->namespaceHandler, id);

		lastComment = {};
		CommentAttacher ca(*this);

		compiler->namespaceHandler.addSymbol(id.getChildId(iteratorId), iteratorSymbol.typeInfo, NamespaceHandler::Variable, ca.getInfo());
		StatementPtr body = parseStatementToBlock();

		return new Operations::Loop(location, iteratorSymbol, loopBlock.get(), body);
	}

	match(JitTokens::assign_);
	auto initValue = parseExpression();
	match(JitTokens::semicolon);

	auto id = compiler->namespaceHandler.createNonExistentIdForLocation({}, location.getLine());
	Symbol iteratorSymbol(id.getChildId(iteratorId), iteratorType);
	NamespaceHandler::ScopedNamespaceSetter sns(compiler->namespaceHandler, id);
	lastComment = {};
	CommentAttacher ca(*this);
	compiler->namespaceHandler.addSymbol(id.getChildId(iteratorId), iteratorSymbol.typeInfo, NamespaceHandler::Variable, ca.getInfo());

	auto iv = new Operations::VariableReference(location, iteratorSymbol);
	StatementPtr initAssignment = new Operations::Assignment(location, iv, JitTokens::assign_, initValue, true);
	auto condition = contextualBool(parseExpression());
	match(JitTokens::semicolon);
	auto postOp = parseStatement(false);
	match(JitTokens::closeParen);
	auto body = parseStatementToBlock();

	return new Operations::WhileLoop(forLocation, initAssignment, condition, body, postOp);
}

snex::jit::BlockParser::StatementPtr CodeParser::parseWhileLoop()
{
	auto whileLocation = matchAndReturnLocation(JitTokens::while_);

	match(JitTokens::openParen);

	ExprPtr cond = contextualBool(parseExpression());

	match(JitTokens::closeParen);

	auto body = parseStatement();

	return new Operations::WhileLoop(whileLocation, cond, body);
}

// Consume one statement without resolving names or instantiating dependent template calls.
void CodeParser::skipDiscardedStatement()
{
	if (matchIf(JitTokens::openBrace))
	{
		skipToBoundary({ JitTokens::closeBrace });
		match(JitTokens::closeBrace);
	}
	else if (matchesAny(JitTokens::if_, JitTokens::while_, JitTokens::for_))
	{
		const bool isIf = currentType == JitTokens::if_;
		skip();
		if (isIf)
			matchIf(JitTokens::constexpr_);
		match(JitTokens::openParen);
		skipToBoundary({ JitTokens::closeParen, JitTokens::closeBrace });
		match(JitTokens::closeParen);
		skipDiscardedStatement();
		if (isIf && matchIf(JitTokens::else_))
			skipDiscardedStatement();
	}
	else
	{
		skipToBoundary({ JitTokens::semicolon, JitTokens::closeBrace });
		match(JitTokens::semicolon);
	}
}

snex::jit::BlockParser::StatementPtr CodeParser::parseIfStatement()
{
	auto loc = matchAndReturnLocation(JitTokens::if_);
	if (matchIf(JitTokens::constexpr_))
	{
		match(JitTokens::openParen);
		const bool takeTrue = parseConstExpression(false).toDouble() != 0.0;
		match(JitTokens::closeParen);

		if (takeTrue)
		{
			auto selected = parseStatement();
			if (matchIf(JitTokens::else_))
				skipDiscardedStatement();
			return selected;
		}

		skipDiscardedStatement();
		if (matchIf(JitTokens::else_))
			return parseStatement();
		return new Operations::Noop(loc);
	}

	match(JitTokens::openParen);

	ExprPtr cond = contextualBool(parseExpression());

	match(JitTokens::closeParen);

	StatementPtr trueBranch = parseStatement();
	StatementPtr falseBranch;

	if (matchIf(JitTokens::else_))
	{
		falseBranch = parseStatement();
	}

	return new Operations::IfStatement(loc, cond, trueBranch, falseBranch);
}

void CodeParser::finaliseSyntaxTree(SyntaxTree* tree)
{
	// Return statements only cover the paths that actually execute them.
	auto canFallThrough = [](auto&& visit, Operations::Statement* statement) -> bool
	{
		if (dynamic_cast<Operations::ReturnStatement*>(statement) != nullptr)
			return false;

		if (auto* block = dynamic_cast<Operations::StatementBlock*>(statement))
		{
			for (auto* child : *block)
				if (!visit(visit, child))
					return false;

			return true;
		}

		if (auto* branch = dynamic_cast<Operations::IfStatement*>(statement))
		{
			if (!branch->hasFalseBranch())
				return true;

			return visit(visit, branch->getTrueBranch().get()) ||
				visit(visit, branch->getFalseBranch().get());
		}

		// A loop or another statement may finish without returning.
		return true;
	};

	for (auto* statement : *tree)
		if (!canFallThrough(canFallThrough, statement))
			return;

	// The resolved return type is set later. A non-void fallthrough is rejected during type checking.
	tree->addStatement(new Operations::ReturnStatement(location, nullptr));
}


snex::jit::BlockParser::StatementPtr CodeParser::parseAssignment()
{
	ExprPtr left = parseExpression();

	auto loc = location;

	if (matchIfAssignmentType())
	{
		auto t = currentAssignmentType;
		ExprPtr right = parseExpression();

		if(isVectorOp(t, left))
			return new Operations::VectorOp(loc, left, t, right);
		else
			return new Operations::Assignment(loc, left, t, right, false);
	}

	return left;
}





SyntaxTreeInlineParser::SyntaxTreeInlineParser(InlineData* b_, const StringArray& originalParameters, const cppgen::Base& builder):
	CodeParser(b_->toSyntaxTreeData()->expression->currentCompiler, ""),
	b(b_),
	code(builder.toString()),
	originalArgs(originalParameters),
	originalLocation(b_->toSyntaxTreeData()->location)
{
	location.location = code.getCharPointer();
	location.program = code.getCharPointer();
	p = code.getCharPointer();
	program = code;
	length = code.length();
	endPointer = p + length;
}

juce::Result SyntaxTreeInlineParser::flush()
{
	hise::UriErrorLogger::SimpleProfiler generate("generated inliner");
	using namespace Operations;

	auto d = b->toSyntaxTreeData();

	auto f = new Function(location, { d->getFunctionId(), d->expression->getTypeInfo() });

	StatementPtr asF = f;

	auto fc = dynamic_cast<FunctionCall*>(d->expression.get());

	int index = 0;

	for (auto& a : d->originalFunction.args)
	{
		if (a.typeInfo.isDynamic())
		{
			auto ti = d->args[index]->getTypeInfo();

			if (!ti.isDynamic())
				a.typeInfo = ti.withModifiers(a.isConst(), a.isReference());
		}

		index++;
	}

	

	f->data = d->originalFunction;
	// Nested expansions may have the same method ID, even on different specializations.
	// The inner body needs its own locals and must not remove the outer namespace on exit.
	auto& namespaces = compiler->namespaceHandler;
	if (namespaces.isNamespace(f->data.id))
		f->data.id = namespaces.createNonExistentIdForLocation(f->data.id, 0);

	// Generated bodies are temporary. Charge their nested calls directly to the enclosing function.
	if (auto caller = d->expression->currentScope->getParentScopeOfType<FunctionScope>())
		f->data.realtimeSafety = caller->data.realtimeSafety;

	if (f->data.returnType.isDynamic())
	{
		ReturnTypeInlineData rData(f->data);
		rData.object = fc;
		rData.object->currentCompiler = compiler;

		auto r = f->data.inliner->process(&rData);

		if (r.wasOk())
			f->data.returnType = rData.f.returnType;

		if (!r.wasOk())
			location.throwError(r.getErrorMessage());
	}

	f->data.inliner = nullptr;
	f->code = p;
	f->codeLength = length;
	f->isHardcodedFunction = true;
	
	if (d->object != nullptr)
		f->hardcodedObjectType = d->object->getTypeInfo().getComplexType();
	
	for (auto& a : originalArgs)
		f->parameters.add(a);

	try
	{
		ScopedValueSetter<bool> svs(d->expression->currentCompiler->isProcessingInlineFunction(), true);

		if (d->expression->currentCompiler == nullptr)
			d->location.throwError("Internal compiler error");

		BaseCompiler::ScopedPassSwitcher sps1(d->expression->currentCompiler, BaseCompiler::FunctionTemplateParsing);
		f->process(d->expression->currentCompiler, d->expression->currentScope);

		BaseCompiler::ScopedPassSwitcher sps2(d->expression->currentCompiler, BaseCompiler::FunctionParsing);

		f->process(d->expression->currentCompiler, d->expression->currentScope);
	}
	catch (ParserHelpers::Error& e)
	{
		return Result::fail(e.toString());
		jassertfalse;
	}



	if (f->classData != nullptr)
	{
		auto r = f->classData->inliner->process(b);

		d->expression->currentCompiler->namespaceHandler.removeNamespace(f->classData->id);

 		return r;
	}

	

	return Result::fail("Can't find inliner");

#if 0
	auto d = b->toSyntaxTreeData();
	
	if (originalArgs.size() != d->args.size())
	{
		return Result::fail("arg amount mismatch");
	}

	auto& nh = compiler->namespaceHandler;
	Array<Symbol> args;

	auto thisId = d->path.getChildId("custom_syntax_inliner");
	//auto thisId = d->getFunctionId();

	NamespaceHandler::ScopedNamespaceSetter sns(nh, thisId);

	for (int i = 0; i < d->args.size(); i++)
	{
		args.add({ thisId.getChildId(originalArgs[i]), d->args[0]->getTypeInfo() });
		nh.addSymbol(args[i].id, args[i].typeInfo, NamespaceHandler::SymbolType::Variable);
	}

	// We don't use a ThisPointer statement because it can't be properly resolved
	// due to the missing function scope...
	if(d->object != nullptr)
		externalExpressions.set("this", new Operations::MemoryReference(d->location, d->object->clone(d->location), d->object->getTypeInfo().withModifiers(false, true), 0));

	using namespace Operations;

	currentScopeStatement = findParentStatementOfType<ScopeStatementBase>(d->expression);

	try
	{
		hise::UriErrorLogger::SimpleProfiler parseBody("parse generated body");
		if (auto bl = parseStatementList())
		{
			parseBody.flush();
			auto sTree = as<SyntaxTree>(bl);
			sTree->setReturnType(d->expression->getTypeInfo());

			auto prevPass = d->expression->currentPass;

			ScopedPointer<FunctionScope> functionScope = new FunctionScope(d->expression->currentScope, NamespacedIdentifier("funkyBullshit"));

			for (auto& s : args)
				functionScope->parameters.add(s.id.getIdentifier());

			functionScope->parentFunction = nullptr;

			compiler->executePass(BaseCompiler::PreSymbolOptimization, functionScope, sTree);
			// add this when using stack...
			//compiler->executePass(BaseCompiler::DataSizeCalculation, functionScope, statements);
			compiler->executePass(BaseCompiler::DataAllocation, functionScope, sTree);
			compiler->executePass(BaseCompiler::DataInitialisation, functionScope, sTree);
			compiler->executePass(BaseCompiler::ResolvingSymbols, functionScope, sTree);
			compiler->executePass(BaseCompiler::TypeCheck, functionScope, sTree);
			compiler->executePass(BaseCompiler::PostSymbolOptimization, functionScope, sTree);

			compiler->setCurrentPass(prevPass);

			return d->makeInlinedStatementBlock(sTree, args);
		}
		else
		{
			return Result::fail("Can't parse inliner expression");
		}
	}
	catch (ParserHelpers::CodeLocation::Error& e)
	{
		return Result::fail(e.toString());
	}
#endif
}

void SyntaxTreeInlineParser::addExternalExpression(const String& id, ExprPtr e)
{
	externalExpressions.set(id, e->clone(b->toSyntaxTreeData()->location));
}

snex::jit::BlockParser::ExprPtr SyntaxTreeInlineParser::parseUnary()
{
	if (matchIf(JitTokens::syntax_tree_variable))
	{
		auto id = parseIdentifier();
		auto l = b->toSyntaxTreeData()->location;

		if (auto e = externalExpressions[id.toString()])
		{
			auto expr = parseDotOperator(e);

			if (matchIf(JitTokens::plusplus))
				expr = new Operations::Increment(location, expr, false, false);
			else if (matchIf(JitTokens::minusminus))
				expr = new Operations::Increment(location, expr, false, true);

			return expr;
		}
		
		l.throwError("Can't find external expression " + id.toString());
	}
	return BlockParser::parseUnary();
}


}
}
