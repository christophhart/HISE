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


namespace snex 
{

using namespace juce;

namespace jit
{

ParameterBuilder::ParameterBuilder(Compiler& c, const Identifier& id) :
	TemplateClassBuilder(c, NamespacedIdentifier("parameter").getChildId(id))
{
	initFunction = Helpers::initSingleParameterStruct;
}

snex::jit::ParameterBuilder ParameterBuilder::Helpers::createWithTP(Compiler& c, const Identifier& n)
{
	ParameterBuilder b(c, n);

	b.setConnectFunction();
	b.addTypeTemplateParameter("NodeType");
	b.addIntTemplateParameter("ParameterIndex");

	return b;
}

snex::jit::FunctionData ParameterBuilder::Helpers::createCallPrototype(StructType* st, const Inliner::Func& highlevelFunc)
{
	FunctionData pFunc;

	pFunc.id = st->id.getChildId("call");
	pFunc.addArgs("value", TypeInfo(Types::ID::Double, false, false));
	pFunc.returnType = TypeInfo(Types::ID::Void, false, false);
	pFunc.document("Sends a parameter update to the connected target.", { { "value", "New input value" } });
	pFunc.inliner = Inliner::createHighLevelInliner(pFunc.id, highlevelFunc);

	return pFunc;
}

void ParameterBuilder::Helpers::initSingleParameterStruct(const TemplateObject::ConstructData& cd, StructType* st)
{
	auto ip = st->getTemplateInstanceParameters();

	WrapBuilder::InnerData resolver(ip[0].type.getTypedComplexType<StructType>(), WrapBuilder::GetSelfAsObject);

	if (resolver.resolve())
	{
		auto id = resolver.st->getTemplateInstanceId();
		id.id = id.id.getChildId("setParameter");

		// User templates need instantiation; native nodes already expose a typed setter inliner.
		if (cd.handler->isTemplateFunction(id))
			cd.handler->createTemplateFunction(id, { ip[1] }, *cd.r);
		else
		{
			FunctionClass::Ptr fc = resolver.st->getFunctionClass();
			if (!fc->hasFunction(id.id))
				*cd.r = Result::fail("Missing setParameter on " + resolver.st->toString());
		}
		if (cd.r->failed()) return;

		// The parameter borrows the node rather than constructing a second instance.
		st->addMember("target", TypeInfo(Types::ID::Pointer, true), "Target node bound by `connect()`.");
		st->setDefaultValue("target", InitialiserList::makeSingleList(VariableStorage(nullptr, sizeof(void*))));
	}
	else
		*cd.r = resolver.getResult();
}

static Operations::MemoryReference* parameterTarget(SyntaxTreeInlineData* d)
{
	auto st = d->object->getTypeInfo().getTypedComplexType<StructType>();
	return new Operations::MemoryReference(d->location, d->object, st->getMemberTypeInfo("target"),
	                                       (int)st->getMemberOffset("target"));
}

snex::jit::Operations::Statement::Ptr ParameterBuilder::Helpers::createSetParameterCall(ComplexType::Ptr targetType, int parameterIndex, SyntaxTreeInlineData* d, Operations::Statement::Ptr input)
{
	using namespace Operations;
	FunctionClass::Ptr fc = targetType->getFunctionClass();
	auto id = fc->getClassName().getChildId("setParameter");
	auto call = new FunctionCall(d->location, nullptr, { id, TypeInfo(Types::ID::Void) },
	                             { TemplateParameter(parameterIndex) });
	auto target = parameterTarget(d);
	call->setObjectExpression(new MemoryReference(d->location, target, TypeInfo(targetType, false, true), 0));
	call->addArgument(input);
	auto nullPointer = new Immediate(d->location, VariableStorage(nullptr, sizeof(void*)));
	auto connected = new Compare(d->location, target->clone(d->location), nullPointer, JitTokens::notEquals);
	return new IfStatement(d->location, connected, call, nullptr);
}

snex::jit::FunctionData ParameterBuilder::Helpers::connectFunction(StructType* st)
{
	FunctionData cFunc;

	auto targetType = TemplateClassBuilder::Helpers::getSubTypeFromTemplate(st, 0);

	WrapBuilder::InnerData id(dynamic_cast<StructType*>(targetType.get()), WrapBuilder::OpaqueType::GetSelfAsObject);

	if (id.resolve())
	{
		cFunc.id = st->id.getChildId("connect");
		cFunc.returnType = TypeInfo(Types::ID::Void, false, false);
		cFunc.templateParameters.add(TemplateParameter(cFunc.id.getChildId("Index"), 0, false));
		cFunc.addArgs("target", id.getRefType());
		cFunc.document("Binds the parameter to a node.", { { "target", "Node to receive updates" } });
		cFunc.inliner = Inliner::createHighLevelInliner(cFunc.id, [](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();
			if (d->templateParameters.size() != 1 || !d->templateParameters[0].constantDefined ||
			    d->templateParameters[0].constant != 0)
				return Result::fail("Single parameter connections require connect<0>");
			d->target = new Operations::Assignment(d->location, parameterTarget(d), JitTokens::assign_,
			                                       d->args[0], false);
			return Result::ok();
		});

	}

	return cFunc;
}

bool ParameterBuilder::Helpers::isParameterClass(const TypeInfo& type)
{
	auto st = type.getTypedIfComplexType<StructType>();
	return st != nullptr && st->id.getParent() == NamespacedIdentifier("parameter");
}

static bool isParameterList(StructType* st)
{
	return st->id == NamespacedIdentifier::fromString("parameter::list");
}

static Result resolveParameter(StructType* owner, const TemplateParameter::List& args,
                               StructType*& parameter, int& offset)
{
	if (args.size() != 1 || !args[0].constantDefined)
		return Result::fail("Expected a constant parameter index");

	const int index = args[0].constant;
	const bool directList = isParameterList(owner);
	auto group = directList ? owner : owner->getMemberTypeInfo("parameters").getTypedIfComplexType<StructType>();
	if (group == nullptr) return Result::fail("Expected a parameter class");

	const bool list = isParameterList(group);
	const int count = list ? group->getNumMembers() : (group->id.getIdentifier() == Identifier("empty") ? 0 : 1);
	if (!isPositiveAndBelow(index, count))
		return Result::fail("Invalid container parameter index " + String(index));

	offset = directList ? 0 : (int)owner->getMemberOffset("parameters");
	parameter = group;
	if (list)
	{
		auto member = group->getMemberTypeInfo(group->getMemberName(index));
		if (!ParameterBuilder::Helpers::isParameterClass(member))
			return Result::fail("Expected a parameter class at index " + String(index));
		parameter = member.getTypedComplexType<StructType>();
		offset += (int)group->getMemberOffset(index);
	}
	return Result::ok();
}

FunctionData ParameterBuilder::Helpers::getParameterFunction(StructType* st)
{
	FunctionData f;
	f.id = st->id.getChildId(isParameterList(st) ? "get" : "getParameter");
	f.returnType = TypeInfo(Types::ID::Dynamic);
	f.document("Accesses a parameter by template index.", { { "$returnType", "Reference to the parameter" } });
	f.templateParameters.add(TemplateParameter(f.id.getChildId("Index"), 0, false));
	f.inliner = Inliner::createHighLevelInliner(f.id, [st](InlineData* b)
	{
		auto d = b->toSyntaxTreeData();
		int offset;
		StructType* parameter;
		auto r = resolveParameter(st, d->templateParameters, parameter, offset);
		if (r.wasOk())
			d->target = new Operations::MemoryReference(d->location, d->object, TypeInfo(parameter, false, true), offset);
		return r;
	});
	f.inliner->returnTypeFunction = [st](InlineData* b)
	{
		auto rt = dynamic_cast<ReturnTypeInlineData*>(b);
		int offset;
		StructType* parameter;
		auto r = resolveParameter(st, rt->templateParameters, parameter, offset);
		if (r.wasOk()) rt->f.returnType = TypeInfo(parameter, false, true);
		return r;
	};
	return f;
}

FunctionData ParameterBuilder::Helpers::setParameterFunction(StructType* st)
{
	FunctionData f;
	f.id = st->id.getChildId(isParameterList(st) ? "call" : "setParameter");
	f.returnType = TypeInfo(Types::ID::Void);
	f.addArgs("value", TypeInfo(Types::ID::Double));
	f.document("Updates the selected parameter.", { { "value", "New parameter value" } });
	f.templateParameters.add(TemplateParameter(f.id.getChildId("P"), 0, false));
	f.inliner = Inliner::createHighLevelInliner(f.id, [st](InlineData* b)
	{
		auto d = b->toSyntaxTreeData();
		StructType* parameter;
		int offset;
		auto r = resolveParameter(st, d->templateParameters, parameter, offset);
		if (r.failed()) return r;

		auto call = TemplateClassBuilder::Helpers::createFunctionCall(parameter, d, "call", d->args);
		auto target = Operations::as<Operations::FunctionCall>(call);
		if (target == nullptr) return Result::fail("Missing parameter call");
		target->setObjectExpression(new Operations::MemoryReference(d->location, d->object,
		                                                            TypeInfo(parameter, false, true), offset));
		d->target = call;
		return Result::ok();
	});
	return f;
}

}

namespace Types {

Result ParameterLibraryBuilder::registerTypes()
{
	using PH = ParameterBuilder::Helpers;
	using TCH = TemplateClassBuilder::Helpers;

	auto empty = new StructType(NamespacedIdentifier("parameter").getChildId("empty"));

	auto emptyCallFunction = PH::createCallPrototype(empty, [](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();

			d->target = new Operations::Noop(d->location);

			return Result::ok();
		});

	empty->addJitCompiledMemberFunction(emptyCallFunction);
	SET_SNEX_DOCS(empty, parameter::empty);
	empty->finaliseAlignment();

	c.getNamespaceHandler().registerComplexTypeOrReturnExisting(empty);

	auto plain = PH::createWithTP(c, "plain");
	plain.setDescription("A plain parameter connection to a certain parameter index of a given node type. The value will be passed to the target without any conversion.");
	plain.addFunction([](StructType* st)
		{
			return PH::createCallPrototype(st, [st](InlineData* b)
				{
					auto d = b->toSyntaxTreeData();
					auto input = d->args[0]->clone(d->location);

					

					auto targetType = TCH::getSubTypeFromTemplate(st, 0);

					auto r = Result::ok();
					auto parameterType = TCH::getTemplateConstant(st, 1, r);
					d->location.test(r);

					WrapBuilder::InnerData id(targetType.get(), WrapBuilder::OpaqueType::GetSelfAsObject);

					if (id.resolve())
					{
						d->target = PH::createSetParameterCall(id.st, parameterType, d, input);
					}

					return id.getResult();
				});
		});

	SET_SNEX_DOCS(&plain, parameter::plain);
	plain.flush();

	auto expr = PH::createWithTP(c, "expression");
	expr.setDescription("A parameter with an expression that is evaluated before sending the value to the destination.  \nThe expression class must have a function `static double ExpressionClass::op(double input);`");
	expr.addTypeTemplateParameter("ExpressionClass");
	expr.addFunction([](StructType* st)
		{
			return PH::createCallPrototype(st, [st](InlineData* b)
				{
					auto d = b->toSyntaxTreeData();
					auto exprType = TCH::getSubTypeFromTemplate(st, 2);
					auto exprCall = TCH::createFunctionCall(exprType, d, "op", d->args);
					auto targetType = TCH::getSubTypeFromTemplate(st, 0);

					auto r = Result::ok();
					auto parameterIndex = TCH::getTemplateConstant(st, 1, r);

					d->target = PH::createSetParameterCall(targetType, parameterIndex, d, exprCall);

					return r;
				});
		});
	SET_SNEX_DOCS(&expr, parameter::expression);
	expr.flush();

	auto from0To1 = PH::createWithTP(c, "from0To1");
	from0To1.addTypeTemplateParameter("RangeClass");
	from0To1.setDescription("A parameter that converts a normalised value to a given range before sending it to the destination. The RangeClass must have a `static double from0To1(double input);` method.");

	from0To1.addFunction([](StructType* st)
		{
			return PH::createCallPrototype(st, [st](InlineData* b)
				{
					auto d = b->toSyntaxTreeData();
					auto rangeType = TCH::getSubTypeFromTemplate(st, 2);
					auto rangeCall = TCH::createFunctionCall(rangeType, d, "from0To1", d->args);

					if (rangeCall == nullptr)
						return Result::fail("from0To1 not found");

					auto targetType = TCH::getSubTypeFromTemplate(st, 0);

					auto r = Result::ok();

					auto parameterIndex = TCH::getTemplateConstant(st, 1, r);
					d->target = PH::createSetParameterCall(targetType, parameterIndex, d, rangeCall);

					return r;
				});
		});
	SET_SNEX_DOCS(&from0To1, parameter::from0To1);
	from0To1.flush();

	auto to0To1 = PH::createWithTP(c, "to0To1");
	to0To1.addTypeTemplateParameter("RangeClass");
	to0To1.setDescription("A parameter connection that sends a normalised value to the target. The input value will be scaled based on the Range class which needs a `static double to0To1(double input);` method.");
	to0To1.addFunction([](StructType* st)
		{
			return PH::createCallPrototype(st, [st](InlineData* b)
				{
					auto d = b->toSyntaxTreeData();
					auto input = d->args[0]->clone(d->location);

					auto rangeType = TCH::getSubTypeFromTemplate(st, 2);
					auto rangeCall = TCH::createFunctionCall(rangeType, d, "to0To1", d->args);
					auto targetType = TCH::getSubTypeFromTemplate(st, 0);

					auto r = Result::ok();
					auto parameterIndex = TCH::getTemplateConstant(st, 1, r);
					d->location.test(r);
					d->target = PH::createSetParameterCall(targetType, parameterIndex, d, rangeCall);

					return Result::ok();
				});
		});
	SET_SNEX_DOCS(&to0To1, parameter::to0To1);
	to0To1.flush();

	ParameterBuilder chainP(c, "chain");

	chainP.addTypeTemplateParameter("InputRange");
	chainP.setDescription("A parameter connection to multiple targets. The `Parameters` argument can be a list of other parameter classes.  \nThe input value will be normalised using the `InputRange` class, so you most probably want to scale the values back using `parameter::from0To1` (or a custom scaling using `parameter::expression`).");
	chainP.addVariadicTypeTemplateParameter("Parameters");
	chainP.addFunction(TemplateClassBuilder::VariadicHelpers::getFunction);
	chainP.setInitialiseStructFunction(TemplateClassBuilder::VariadicHelpers::initVariadicMembers<1>);

	chainP.setConnectFunction([](StructType* st)
		{
			FunctionData cFunc;

			cFunc.id = st->id.getChildId("connect");
			cFunc.returnType = TypeInfo(Types::ID::Void, false, false);
			cFunc.templateParameters.add(TemplateParameter(cFunc.id.getChildId("Index"), 0, false));
			cFunc.addArgs("target", TypeInfo(Types::ID::Dynamic, false, true));
			cFunc.document("Connects the indexed parameter.", { { "target", "Node to receive updates" } });

			cFunc.inliner = Inliner::createHighLevelInliner(cFunc.id, [st](InlineData* b)
				{
					auto d = b->toSyntaxTreeData();
					if (d->templateParameters.size() != 1 || !d->templateParameters[0].constantDefined)
						return Result::fail("Expected a constant chain connection index");

					const int parameterIndex = d->templateParameters[0].constant;
					if (!isPositiveAndBelow(parameterIndex, st->getNumMembers()))
						return Result::fail("Invalid chain connection index " + String(parameterIndex));

					// As in parameter::chain, Index selects the child, then its local connect<0> binds the target.
					auto targetType = TCH::getSubTypeFromTemplate(st, parameterIndex + 1);
					ScopedValueSetter<int> localIndex(d->templateParameters.getReference(0).constant, 0);
					auto newCall = TCH::createFunctionCall(targetType, d, "connect", d->args);
					TCH::addChildObjectPtr(newCall, d, st, parameterIndex);

					d->target = newCall;
					return Result::ok();
				});

			return cFunc;
		});


	chainP.addFunction([](StructType* st)
	{
		return PH::createCallPrototype(st, [st](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();

			auto rangeType = TCH::getSubTypeFromTemplate(st, 0);
			auto rangeCall = TCH::createFunctionCall(rangeType, d, "to0To1", d->args);

			if (rangeCall == nullptr)
				d->location.throwError("Can't find function " + rangeType->toString() + "::to0To1(double)");

			d->args.set(0, rangeCall);
			d->target = TemplateClassBuilder::VariadicHelpers::callEachMember(d, st, "call", 1);

			return Result::ok();
		});
	});
	SET_SNEX_DOCS(&chainP, parameter::chain);
	chainP.flush();

	ParameterBuilder listP(c, "list");

	listP.addVariadicTypeTemplateParameter("Parameters");
	listP.setInitialiseStructFunction(TemplateClassBuilder::VariadicHelpers::initVariadicMembers<0>);
	listP.addFunction([](StructType* st)
	{
		FunctionData f;
		f.id = st->id.getChildId("getNumParameters");
		f.returnType = TypeInfo(Types::ID::Integer);
		f.inliner = Inliner::createConstantInt(st->getNumMembers());
		return f;
	});
	listP.addFunction(PH::getParameterFunction);
	listP.addFunction(PH::setParameterFunction);
	SET_SNEX_DOCS(&listP, parameter::list);
	listP.flush();

	return Result::ok();
}

}



}
