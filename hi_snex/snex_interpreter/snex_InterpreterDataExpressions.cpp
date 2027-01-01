namespace snex {
namespace interpreter {
namespace nodes {

struct InternalProperty : public Statement
{
	SNEX_INTERPRETER_NODE(InternalProperty, WantsNode::Yes);

	InternalProperty(Factory& f, const ValueTree& v):
	  Statement(f, v),
	  id(v["ID"].toString()),
	  value(v[AstIds::Value])
	{}

	void annotateUriLocationTree(UriLocationTree& t)
	{
		t.id = id;
		t.data->setProperty(AstIds::Value, value);
	}

	ResultCode perform(Scope*, VariableStorage*) override
	{
		return ResultCode::ok;
	}

	Identifier id;
	var value;
};

struct Immediate : public Expression
{
	SNEX_INTERPRETER_NODE(Immediate, WantsNode::No);

	Immediate(Factory& f, const ValueTree& v) :
		Expression(f, v),
		type(Helpers::getType(f, v)),
		value(type.getType(), v[AstIds::Value])
	{};

	VariableStorage getResult(Scope* s) override
	{
		return value;
	}

	TypeInfo getTypeInfo() const override
	{
		return type;
	}

	TypeInfo type;
	VariableStorage value;

};

struct VariableReference : public Expression
{
	SNEX_INTERPRETER_NODE(VariableReference, WantsNode::No);

	VariableReference(Factory& f, const ValueTree& v) :
		Expression(f, v),
		symbol(Helpers::getSymbol(f, v)),
		f(OpFunctions::Data::getFunctionPtr(symbol.typeInfo))
	{
		auto isMember = (v.getParent().isValid() &&
					     v.getParent().getType() == Identifier("Dot") &&
					     v.getParent().indexOf(v) == 1);

		if (isMember)
		{
			auto parentType = Helpers::getType(f, v.getParent(), AstIds::ObjectType);

			if(auto st = parentType.getTypedComplexType<StructType>())
			{
				memberOffset = { true, st->getMemberOffset(symbol.id.id) };
			}
		}
	};

	Scope::LValue& getLValue(Scope* s) override
	{
		return ref.getLValue();
	}

	void assign(Scope* s, const VariableStorage& value) override
	{
		jassert(!memberOffset.first);
		ref.write(value);
	}

	VariableStorage getResult(Scope* s) override
	{
		jassert(!memberOffset.first);
		return ref.read();
	}

	void resolveDataPointers(Scope* s) override
	{
		if (memberOffset.first)
		{
			ref.immediateLocation = { nullptr, memberOffset.second };
			symbol.resolved = true;
			return;
		}


		ref = s->resolveDataPointer(symbol.id);
		symbol.resolved = (bool)ref;

		if (!symbol.resolved)
		{
			String msg;
			msg << "error at resolving symbol: " + symbol.toString();
			DBG(msg);
			throwRuntimeError(msg);
		}
	}

	TypeInfo getTypeInfo() const override
	{
		return symbol.typeInfo;
	}

	Scope::ResolvedReference ref;
	jit::Symbol symbol;
	OpFunctions::Data::Functions f;

	std::pair<bool, size_t> memberOffset;
};

struct Assignment : public Statement,
					public DefinitionBase
{
	SNEX_INTERPRETER_NODE(Assignment, isDefinition ? WantsNode::Yes : WantsNode::No);

	Assignment(Factory& f, const ValueTree& v) :
		Statement(f, v),
		value(Helpers::getChildExpression(this, 0)),
		target(Helpers::getChildExpression(this, 1)),
		assignmentType(OpFunctions::BinaryOp::getOpType(v, AstIds::AssignmentType)),
		isDefinition((bool)v[AstIds::First] && target->getTyped<VariableReference>()),
		f(OpFunctions::BinaryOp::getFunctionPtr(value->getTypeInfo(), assignmentType)),
		updateFunctions(this->f != nullptr ? OpFunctions::Data::getFunctionPtr(target->getTypeInfo()) :
			OpFunctions::Data::Functions{})
	{
		// Struct and span expressions carry an address. Plain same-type assignment copies
		// the object, not the address; reference initialisation still binds below.
		if (assignmentType == OpFunctions::BinaryOp::Ops::SET)
		{
			auto* st = target->getTypeInfo().getTypedIfComplexType<StructType>();
			if (st != nullptr && st == value->getTypeInfo().getTypedIfComplexType<StructType>())
				copyBytes = st->getRequiredByteSize();
			else if (target->getTypeInfo().getTypedIfComplexType<SpanType>() &&
			         target->getTypeInfo() == value->getTypeInfo())
				copyBytes = (size_t)(int)v.getProperty("NumBytesToCopy", 0);
		}
	}

	ResultCode perform(Scope* s, VariableStorage* returnValue) override
	{
		if (isRef && isDefinition)
		{
			auto& targetAddress = value->getLValue(s);
			target->getLValue(s) = targetAddress;
			return ResultCode::ok;
		}

		if (f == nullptr)
		{
			auto v = value->getResult(s);
			if (copyBytes != 0)
				target->getLValue(s).copyComplexValue(v, copyBytes);
			else
				target->assign(s, v);
		}
		else
		{
			// C++17 sequences the RHS before evaluating the compound assignment target.
			auto right = value->getResult(s);
			auto address = target->getLValue(s);
			auto left = updateFunctions.first(address);
			updateFunctions.second(address, f(left, right));
		}

		return ResultCode::ok;
	}

	void annotateUriLocationTree(UriLocationTree& t)
	{
		jassert(isDefinition);

		Helpers::annotateType(t, value->getTypeInfo());

		if (auto v = target->getTyped<VariableReference>())
			t.id = v->symbol.id.toString();
	}

	Result allocateInScope(Scope* s) override
	{
		setAllocated();

		if (!isDefinition)
			return Result::ok();

		if (auto v = target->getTyped<VariableReference>())
		{
			if (v->getTypeInfo().isRef())
			{
				isRef = true;
				return s->addSymbol(v->symbol);
			}
			else
			{
				if (v->symbol.id.getParent() == s->id)
					return s->addSymbol(v->symbol);

				if (auto otherScope = s->getRootScope()->getChildScope(v->symbol.id.getParent()))
				{
					auto ref = otherScope->resolveDataPointer(v->symbol.id);
					
					if (!(bool)ref)
					{
						// An inlined initializer may be nested below its declared function scope.
						if (s->getParentScopeWithId(otherScope->id) == otherScope)
							return otherScope->addSymbol(v->symbol);

						return Result::fail("must be allocated already: " + v->symbol.id.toString()
							+ " in " + s->id.toString());
					}

					return Result::ok();
				}
			}
		}

		return Result::fail("not a definition");
	}

	OpFunctions::BinaryOp::Ops assignmentType;

	Expression::ExprPtr value;
	Expression::ExprPtr target;
	const bool isDefinition;
	bool isRef = false;
	size_t copyBytes = 0;

	OpFunctions::BinaryOp::Function f;
	const OpFunctions::Data::Functions updateFunctions;
};

struct ComplexTypeDefinition : public Statement,
							   public DefinitionBase
{
	SNEX_INTERPRETER_NODE(ComplexTypeDefinition, WantsNode::Yes);

	ComplexTypeDefinition(Factory& f, const ValueTree& v) :
		Statement(f, v),
		type(Helpers::getType(f, v)),
		numBytesRequired(type.getRequiredByteSize()),
		initData(Helpers::getInitData(v)),
		initExpression(Helpers::getChildExpression(this, 0)),
		isReference(type.isRef()),
		copyFromExpression(!isReference && initExpression != nullptr &&
			initExpression->getTypeInfo().isComplexType() &&
			initExpression->getTypeInfo().getComplexType() == type.getComplexType())
	{ 
		if (childStatements.size() > 1)
		{
			auto x = v[AstIds::InitValues].toString();

			InitValueParser ip(x);

			initData.setSize(numBytesRequired);
			auto dst = initData.getData();
			memset(dst, 0, numBytesRequired);

			ip.forEach([&](size_t offset, Types::ID type, const VariableStorage& v)
			{
				Scope::LValue address;
				address.first = dst;
				address.second = offset;
				auto write = OpFunctions::Data::getFunctionPtr(TypeInfo(type)).second;

				if (v.getType() == Types::ID::Pointer)
				{
					DynamicInitialiser di;
					di.address = address;
					di.writeFunction = write;
					auto exprIndex = static_cast<int>(reinterpret_cast<intptr_t>(v.getDataPointer()));
					di.value = Helpers::getChildExpression(this, exprIndex);
					dynamicInitialisers.push_back(di);
				}
				else
				{
					write(address, v);
				}
			});

			initExpression = nullptr;
		}

		auto list = StringArray::fromTokens(v[AstIds::Ids].toString(), ",", "");
		list.removeEmptyStrings();

		for (auto l : list)
			symbols.add(NamespacedIdentifier::fromString(l));
	};

	ResultCode perform(Scope* s, VariableStorage* returnValue) override
	{
		if (!dynamicInitialisers.empty())
		{
			jassert(initExpression == nullptr);

			for (const auto& di : dynamicInitialisers)
			{
				auto v = di.value->getResult(s);
				di.writeFunction(di.address, v);
			}
		}

		if (isReference)
		{
			if (initExpression == nullptr)
				throwRuntimeError("reference requires an initializer");

			auto address = initExpression->getLValue(s);

			for (auto& rr : refs)
				rr.assign(address);

			return ResultCode::ok;
		}

		const void* src = nullptr;

		if (copyFromExpression)
		{
			auto data = initExpression->getResult(s);
			src = data.getDataPointer();
		}
		else
		{
			jassert(initData.getSize() >= numBytesRequired);
			src = initData.getData();
		}

		if (numBytesRequired > 0 && src == nullptr)
			throwRuntimeError("null complex value source");

		for (const auto& rr : refs)
		{
			memcpy(rr.getDataPointer(), src, numBytesRequired);
		}

		return ResultCode::ok;
	}

	Result allocateInScope(Scope* s) override
	{
		setAllocated();

		auto parentId = symbols.getFirst().getParent();
		auto resolvedScope = s->getParentScopeWithId(parentId);

		for (const auto& id : symbols)
		{
			jit::Symbol s;
			s.id = id;
			s.typeInfo = type;
			auto ok = resolvedScope->addSymbol(s);

			if (!ok)
				return ok;
		}

		return Result::ok();
	}

	void resolveDataPointers(Scope* scopeToUse) override
	{
		for (auto id : symbols)
			refs.push_back(scopeToUse->resolveDataPointer(id));
	}
	std::vector<Scope::ResolvedReference> refs;

	TypeInfo type;
	const size_t numBytesRequired;
	Array<NamespacedIdentifier> symbols;
	
	MemoryBlock initData;
	Expression::ExprPtr initExpression;
	
	struct DynamicInitialiser
	{
		Scope::LValue address;
		Expression::ExprPtr value;
		Scope::WriteFunction writeFunction;
	};

	std::vector<DynamicInitialiser> dynamicInitialisers;

	const bool isReference;
	const bool copyFromExpression;
};

struct TemplatedFunction : public Statement
{
	SNEX_INTERPRETER_NODE(TemplatedFunction, WantsNode::No);

	TemplatedFunction(Factory& f, const ValueTree& v) :
		Statement(f, v)
	{}
};

struct TemplateDefinition : public Statement
{
	SNEX_INTERPRETER_NODE(TemplateDefinition, WantsNode::No);

	TemplateDefinition(Factory& f, const ValueTree& v) :
		Statement(f, v)
	{}
};

struct ClassStatement : public Statement,
						public DefinitionBase
{
	SNEX_INTERPRETER_NODE(ClassStatement, WantsNode::Yes);

	ClassStatement(Factory& f, const ValueTree& v) :
		Statement(f, v),
		classType(dynamic_cast<StructType*>(Helpers::getType(f, v).getComplexType().get()))
	{}

	Scope::Ptr createScope(Scope* parentScope)
	{
		return new Scope(Scope::ScopeType::Class, parentScope, parentScope->engine, classType->id);
	}

	Result allocateInScope(Scope* scopeToUse) override
	{
		setAllocated();
		return Result::ok();
	}

	FunctionData* resolveFunctionCall(const FunctionData& fd, const StructType* receiverType,
	                                  const String* receiverName = nullptr)
	{
		if (!classType->id.isParentOf(fd.id))
			return nullptr;

		// Template instances share a lexical function ID but own different compiled bodies.
		if (receiverType != nullptr && classType->id == receiverType->id && classType != receiverType)
			return nullptr;
		if (receiverName != nullptr && classType->id == fd.id.getParent() && classType->toString() != *receiverName)
			return nullptr;

		for (auto cs : childStatements[0]->childStatements)
		{
			if (auto f = cs->getTyped<Function>())
			{
				if (f->fData.matchIdArgsAndTemplate(fd))
					return &f->fData;
			}
			else if (auto tf = cs->getTyped<TemplatedFunction>())
			{
				for (auto instance : tf->childStatements)
				{
					if (auto f = instance->getTyped<Function>())
					{
						if (f->fData.matchIdArgsAndTemplate(fd))
							return &f->fData;
					}
				}
			}
			else if (auto subClass = cs->getTyped<ClassStatement>())
			{
				if (auto f = subClass->resolveFunctionCall(fd, receiverType, receiverName))
					return f;
			}
			else if (auto td = cs->getTyped<TemplateDefinition>())
			{
				for (auto instance : td->childStatements)
				{
					if (auto subClass = instance->getTyped<ClassStatement>())
					{
						if (auto f = subClass->resolveFunctionCall(fd, receiverType, receiverName))
							return f;
					}
				}
			}
		}

		return nullptr;
	}

	StructType* classType;
};

struct Dot : public Expression
{
	SNEX_INTERPRETER_NODE(Dot, WantsNode::No);

	Dot(Factory& f, const ValueTree& v) :
	  Expression(f, v),
	  dotParent(Helpers::getChildExpression(this, 0)),
	  dotChild(Helpers::getChildExpression(this, 1)),
	  type(Helpers::getType(f, v, AstIds::MemberType)),
	  df(OpFunctions::Data::getFunctionPtr(type))
	{
		jassert(dotChild != nullptr);
	}

	TypeInfo getTypeInfo() const override { return type; }

	VariableStorage getResult(Scope* s)
	{
		return df.first(getLValue(s));
	}

	Scope::LValue& getLValue(Scope* s) override
	{
		auto base = (void*)dotParent->getResult(s);
		if (base == nullptr)
			throwRuntimeError("null member receiver");

		auto offset = dotChild->getLValue(s).second;
		address = { base, offset };
		return address;
	}

	void assign(Scope* s, const VariableStorage& v) override
	{
		df.second(getLValue(s), v);
	}

	Scope::LValue address;
	ExprPtr dotParent;
	ExprPtr dotChild;
	TypeInfo type;
	OpFunctions::Data::Functions df;
};


struct MemoryReference : public Expression
{
	SNEX_INTERPRETER_NODE(MemoryReference, WantsNode::No);

	MemoryReference(Factory& f, const ValueTree& v) :
		Expression(f, v),
		dotParent(Helpers::getChildExpression(this, 0)),
		offset((size_t)(int)v[AstIds::Offset]),
		type(Helpers::getType(f, v, AstIds::MemberType)),
		df(OpFunctions::Data::getFunctionPtr(type))
	{
		if (type.isNativePointer())
			df.first = OpFunctions::Data::readPointerValue;

		if (offset == 0)
		{
			auto source = dotParent->getTypeInfo().getTypedIfComplexType<StructType>();
			auto target = type.getTypedIfComplexType<StructType>();

			if (source != nullptr && target != nullptr &&
				(source->id == NamespacedIdentifier("ProcessDataDyn") ||
				 source->id == NamespacedIdentifier("ProcessData")) &&
				target->id == NamespacedIdentifier("ProcessData"))
				requiredChannels = target->getTemplateInstanceParameters()[0].constant;
		}
	}

	TypeInfo getTypeInfo() const override { return type; }

	VariableStorage getResult(Scope* s)
	{
		return df.first(getLValue(s));
	}

	Scope::LValue& getLValue(Scope* s) override
	{
		auto base = (void*)dotParent->getResult(s);
		if (base == nullptr)
			throwRuntimeError("null member receiver");

		if (requiredChannels > 0 && static_cast<Types::ProcessDataDyn*>(base)->getNumChannels() < requiredChannels)
			throwRuntimeError("ProcessData has fewer than " + String(requiredChannels) + " channels");

		address = { base, offset };
		return address;
	}

	void assign(Scope* s, const VariableStorage& v) override
	{
		df.second(getLValue(s), v);
	}

	Scope::LValue address;
	ExprPtr dotParent;
	const size_t offset;
	TypeInfo type;
	OpFunctions::Data::Functions df;
	int requiredChannels = 0;
};

struct ThisPointer : public Expression
{
	SNEX_INTERPRETER_NODE(ThisPointer, WantsNode::No);

	ThisPointer(Factory& f, const ValueTree& v) :
	  Expression(f, v),
	  type(Helpers::getType(f, v))
	{}

	jit::TypeInfo getTypeInfo() const override { return type; }

	void resolveDataPointers(Scope* s) override
	{
		// An inline argument is evaluated in the caller's scope, before the callee's arguments are assigned.
		auto callerArgument = valuetree::Helpers::findParentWithType(astNode, Identifier("InlinedArgument"));
		auto inlineFunction = valuetree::Helpers::findParentWithType(astNode, Identifier("InlinedFunction"));

		if (callerArgument.isValid() && callerArgument.getParent() == inlineFunction)
		{
			if (auto inlineScope = s->getParentScopeWithType(Scope::ScopeType::InlinedFunction))
				s = inlineScope->parent;
		}

		if (auto inlineScope = s->getParentScopeWithType(Scope::ScopeType::InlinedFunction))
		{
			auto thisId = inlineScope->id.getChildId("this");
			address = inlineScope->resolveDataPointer(thisId);
			if (address)
			{
				isInlineThisPointer = true;
				return;
			}
		}

		auto functionScope = s->getParentScopeWithType(Scope::ScopeType::Function);
		auto thisId = functionScope->id.getChildId("this");
		address = functionScope->resolveDataPointer(thisId);
	}

	VariableStorage getResult(Scope*)
	{
		if (isInlineThisPointer)
			return address.read();

		return VariableStorage(*static_cast<void**>(address.getDataPointer()));
	}

	Scope::LValue& getLValue(Scope*) override
	{
		if (isInlineThisPointer)
			return address.getLValue();

		objectAddress = { *static_cast<void**>(address.getDataPointer()), 0 };
		return objectAddress;
	}

	Scope::ResolvedReference address;
	Scope::LValue objectAddress;
	TypeInfo type;
	bool isInlineThisPointer = false;
};

struct PointerAccess : public Expression
{
	SNEX_INTERPRETER_NODE(PointerAccess, WantsNode::No);

	PointerAccess(Factory& f, const ValueTree& v) :
		Expression(f, v),
		target(Helpers::getChildExpression(this, 0)),
		type(target->getTypeInfo().withModifiers(false, true, false))
	{}

	jit::TypeInfo getTypeInfo() const override
	{
		return type;
	}

	VariableStorage getResult(Scope* s) override
	{
		return target->getResult(s);
	}

	Scope::LValue& getLValue(Scope* s) override
	{
		address = { (void*)target->getResult(s), 0 };
		return address;
	}

	Expression::ExprPtr target;
	TypeInfo type;
	Scope::LValue address;
};

} // namespace nodes
} // namespace interpreter
} // namespace snex
