namespace snex {
namespace interpreter {

struct FunctionCallBase : public Expression
{
	static Identifier getStatementType() { RETURN_STATIC_IDENTIFIER("FunctionCall"); }
	WantsNode shouldCreateNode() const override { return WantsNode::No; };

	FunctionCallBase(Factory& f, const ValueTree& v, const FunctionData& fd_) :
		Expression(f, v),
		fd(fd_),
		inliner(OpFunctions::Inliners::getInliner(f, v)),
		inlinerArgs(*this)
	{
		if (fd.returnType.isRef())
			referenceConverters = OpFunctions::Data::getFunctionPtr(fd.returnType);
		inlinerData.allocateReturnType(*this);

		int idx = 0;

		auto callType = v[AstIds::CallType].toString();
		baseOffset = callType == "BaseMemberFunction" ? (int)v[AstIds::BaseOffset] : 0;

		if (callType.contains("MemberFunction"))
		{
			auto ot = Helpers::getType(f, v,
				callType == "BaseMemberFunction" ? AstIds::BaseObjectType : AstIds::ObjectType);

			// Nested template AST names can contain an outer specialisation that the type library
			// does not register. The receiver expression carries the resolved object type.
			if (!ot.isComplexType())
			{
				if (auto receiver = Helpers::getChildExpression(this, 0))
					ot = receiver->getTypeInfo();
			}

			if (!ot.isComplexType())
				throwRuntimeError("unresolved member receiver type");

			argRef.setBit(idx++, ot.isRef());
			hasThisPointer = true;

			inlinerData.argTypes.push_back(ot.getComplexType().get());
			inlinerArgs.fillElementData(ot);
			if (inliner == OpFunctions::Inliners::dyn::referTo)
			{
				auto source = fd.args.getFirst().typeInfo;
				if (auto span = source.getTypedIfComplexType<SpanType>())
				{
					inlinerArgs.numElements = span->getNumElements();
					inliner = OpFunctions::Inliners::dyn::referToSpan;
				}
				else if (source.getTypedIfComplexType<DynType>() == nullptr)
					throwRuntimeError("unsupported dyn referTo source");
			}
			else if (v.hasProperty("NumElements"))
			{
				using Methods = OpFunctions::Inliners::HeapMethods;
				inlinerArgs.numElements = (int)v["NumElements"];
				if (inliner == Methods::copyDescriptor)
					inliner = Methods::copySpan;
				else if (inliner == Methods::transfer<false, false>)
					inliner = Methods::transfer<false, true>;
				else if (inliner == Methods::transfer<true, false>)
					inliner = Methods::transfer<true, true>;
			}
		}

		for (auto& a : fd.args)
		{
			argRef.setBit(idx++, a.isReference());
			inlinerData.argTypes.push_back(a.typeInfo.getTypedIfComplexType<ComplexType>());
		}

		inlinerData.fillArgs(inlinerArgs);
	};

	TypeInfo getTypeInfo() const override { return fd.returnType; }

	void resolveDataPointers(Scope* s) override
	{
		if (inliner != nullptr)
			return;

		if (fd.function == nullptr)
		{
			auto callType = Identifier(astNode[AstIds::CallType].toString());

			if (callType == Identifier("ApiFunction"))
			{
				jit::GlobalScope* gs = s->engine->getGlobalScope();
				auto thisLabel = fd.toLabel();

				for (const auto& p : gs->getMap())
				{
					if (p.label == thisLabel)
					{
						setResolvedFunction(p.function);
						resolvedFunction.object = p.object;
						resolvedFunction.isDebugCall = p.isDebugCall;
						return;
					}
				}
			}

			if (callType == Identifier("MemberFunction") || callType == Identifier("BaseMemberFunction"))
			{
				auto objectType = inlinerData.argTypes[0];
				jit::FunctionClass::Ptr fc = objectType->getFunctionClass();
				Array<FunctionData> matches;

				auto functionSymbol = fc->getClassName().getChildId(fd.id.id);
				fc->addMatchingFunctions(matches, functionSymbol);

				if (matches.size() == 1)
				{
					if (matches.getFirst().isResolved() && setResolvedFunction(matches.getFirst()))
						return;
				}
				else if (matches.size() > 1)
				{
					for (const auto& f : matches)
					{
						if (f.matchIdArgsAndTemplate(fd))
						{
							if (setResolvedFunction(f))
								return;
						}
					}
				}

				auto rf = s->engine->resolveInterpretedFunctionCall(fd, dynamic_cast<StructType*>(objectType));

				if (rf.isResolved() && setResolvedFunction(rf))
					return;
			}

			if (callType == Identifier("StaticFunction"))
			{
				auto sf = s->engine->resolveInterpretedFunctionCall(fd);

				if (sf.isResolved() && setResolvedFunction(sf))
					return;
			}

			if (callType == Identifier("RootFunction"))
			{
				auto rf = s->engine->resolveInterpretedFunctionCall(fd);

				if (rf.isResolved() && setResolvedFunction(rf))
					return;
			}

			if (fd.inliner != nullptr)
			{
				auto needsInlinerFor = fd.getSignature();
				throwRuntimeError("unimplemented inliner " + needsInlinerFor);
			}

			throwRuntimeError("Unresolved function: " + fd.getSignature());
		}
	}

	Scope::LValue& getLValue(Scope* s) override
	{
		checkCallTarget(s);
		returnValue = callInternal(s);
		if (returnValue.getType() != Types::ID::Pointer || returnValue.getDataPointer() == nullptr)
			throwRuntimeError("null function reference result");

		returnRefValue = { returnValue.getDataPointer(), 0 };
		return returnRefValue;
	}

	void assign(Scope* s, const VariableStorage& value) override
	{
		if (referenceConverters.second == nullptr)
			throwRuntimeError("function result is not assignable");

		referenceConverters.second(getLValue(s), value);
	}

	virtual VariableStorage callInternal(Scope* s) = 0;

	VariableStorage getResult(Scope* s) final override
	{
		checkCallTarget(s);
		if (referenceConverters.first != nullptr)
		{
			auto lvalue = getLValue(s);
			return referenceConverters.first(lvalue);
		}
		else
		{
			return callInternal(s);
		}
	}

protected:

	void checkCallTarget(Scope* s)
	{
		if (inliner == nullptr && resolvedFunction.function == nullptr)
			throwRuntimeError("unresolved function call");

		if (resolvedFunction.isDebugCall)
		{
			auto location = Helpers::createUriLocation(locationBuilder, astNode);
			s->engine->setCurrentDebugLocation(location, this);
		}
	}

	int getNumArguments() const { return fd.args.size(); }

	bool isBlockArgument(int index) const
	{
		return Scope::ResolvedReference::isBlockType(fd.args.getReference(index).typeInfo);
	}

	VariableStorage getArgs(Scope* s, int argIndex, Expression* a)
	{
		auto value = argRef[argIndex] ? a->getLValue(s).readAsPointer() : a->getResult(s);

		if (argIndex == 0 && baseOffset != 0)
		{
			if (value.getDataPointer() == nullptr)
				throwRuntimeError("null base member receiver");

			return VariableStorage(static_cast<uint8*>(value.getDataPointer()) + baseOffset);
		}

		return value;
	}

	template <typename T> static juce_wchar getArgChar()
	{
		static constexpr Types::ID ty = Types::Helpers::getTypeFromTypeId<T>();
		return Types::Helpers::getTypeChar(ty);
	}

	
	hise::VoiceBitMap<32> argRef;
	FunctionData resolvedFunction;

	OpFunctions::Inliners::ArgContainer inlinerData;
	OpFunctions::Inliners::Args inlinerArgs;
	OpFunctions::Inliners::Prototype inliner;

	bool hasThisPointer = false;
	int baseOffset = 0;

private:

	Scope::LValue returnRefValue;
	VariableStorage returnValue;
	OpFunctions::Data::Functions referenceConverters;

	bool setResolvedFunction(void* functionPointer)
	{
		resolvedFunction = fd;
		resolvedFunction.function = functionPointer;

		if (resolvedFunction.returnType.isRef())
			resolvedFunction.returnType = TypeInfo(Types::ID::Pointer);

		return resolvedFunction.function != nullptr;
	}

	bool setResolvedFunction(const FunctionData& f)
	{
		resolvedFunction = f;

		if (resolvedFunction.returnType.isRef())
			resolvedFunction.returnType = TypeInfo(Types::ID::Pointer);

		return resolvedFunction.function != nullptr;
	}


	FunctionData fd;
};

template <typename RT> struct FunctionCallT0 : public FunctionCallBase
{
	FunctionCallT0(Factory& f, const ValueTree& v, const FunctionData& fd) :
		FunctionCallBase(f, v, fd)
	{
		
	}

	static Statement::Ptr create(Factory& f, const ValueTree& v, const FunctionData& fd)
	{
		return new FunctionCallT0(f, v, fd);
	}

	static String getSigString()
	{
		String s;
		s << getArgChar<RT>();
		return s;
	}

	VariableStorage callInternal(Scope* s) final override
	{
		if (inliner != nullptr)
			return inliner(inlinerArgs);

		if constexpr (std::is_same<void, RT>())
		{
			resolvedFunction.callVoidUnchecked<>();
			return VariableStorage();
		}
		else
		{
			return VariableStorage(resolvedFunction.callUnchecked<RT>());
		}
	}
};

template <typename RT, typename A1> struct FunctionCallT1 : public FunctionCallBase
{
	FunctionCallT1(Factory& f, const ValueTree& v, const FunctionData& fd):
	  FunctionCallBase(f, v, fd),
	  arg1(Helpers::getChildExpression(this, 0))
	{}

	static Statement::Ptr create(Factory& f, const ValueTree& v, const FunctionData& fd)
	{
		return new FunctionCallT1(f, v, fd);
	}

	static String getSigString()
	{
		String s;
		s << getArgChar<RT>();
		s << getArgChar<A1>();
		return s;
	}

	VariableStorage callInternal(Scope* s) final override
	{
		static constexpr Types::ID T1 = Types::Helpers::getTypeFromTypeId<A1>();

		auto v1 = getArgs(s, 0, arg1.get());

		if (inliner != nullptr)
		{
			inlinerArgs.args = { &v1, 1 };
			return inliner(inlinerArgs);
		}

		if constexpr (std::is_same<void, RT>())
		{
			resolvedFunction.callVoid<A1>(v1.template toType<T1>());
			return VariableStorage();
		}
		else
		{
			return VariableStorage(resolvedFunction.call<RT, A1>(v1.template toType<T1>()));
		}
	}

	ExprPtr arg1;
};

struct Statement::Factory::TypedFunctionFactory
{
	using CreateFunction = std::function<Statement::Ptr(Factory&, const ValueTree&, const FunctionData&)>;

	static Identifier getFunctionCallId() { RETURN_STATIC_IDENTIFIER("FunctionCall"); }

	std::map<String, CreateFunction> map;

	TypedFunctionFactory()
	{
		registerT0();
		registerT1<int>();
		registerT1<double>();
		registerT1<float>();
		registerT1<void*>();
	}

	template <typename F> void registerFunctionSignature()
	{
		map[F::getSigString()] = F::create;
	}

	void registerT0()
	{
		registerFunctionSignature<FunctionCallT0<void>>();
		registerFunctionSignature<FunctionCallT0<int>>();
		registerFunctionSignature<FunctionCallT0<double>>();
		registerFunctionSignature<FunctionCallT0<float>>();
		registerFunctionSignature<FunctionCallT0<void*>>();
	}

	template <typename A1> void registerT1()
	{
		registerFunctionSignature<FunctionCallT1<void, A1>>();
		registerFunctionSignature<FunctionCallT1<int, A1>>();
		registerFunctionSignature<FunctionCallT1<double, A1>>();
		registerFunctionSignature<FunctionCallT1<float, A1>>();
		registerFunctionSignature<FunctionCallT1<void*, A1>>();
	}

	Statement::Ptr createIfMapped(Statement::Factory& f, const ValueTree& v) const
	{
		if (v.getType() == getFunctionCallId())
		{
			auto fd = Helpers::getFunctionData(f, v);

			auto ti = Helpers::getType(f, v, AstIds::ObjectType);

			if (ti.isComplexType() && v[AstIds::CallType].toString() != "StaticFunction")
			{
				auto objectType = ti.getComplexType();
				auto addThisPointer = objectType != nullptr;
				auto sigString = OpFunctions::getSigString(fd, addThisPointer);

				if (map.find(sigString) != map.end())
					return map.at(sigString)(f, v, fd);
			}
		}

		return nullptr;
	}
};

Statement::Ptr Statement::Factory::create(const ValueTree& v)
{
	if (auto e = functionFactory->createIfMapped(*this, v))
		return e;

	if (createFunctions.find(v.getType()) != createFunctions.end())
	{
		if (auto t = createFunctions.at(v.getType())(*this, v))
			return t;
	}

	DBG("No node for " + v.getType().toString());

	DBG(v.createXml()->createDocument(""));
	jassertfalse;
	return nullptr;
}

namespace nodes {

struct FunctionCall : public FunctionCallBase
{
	SNEX_INTERPRETER_NODE(FunctionCall, WantsNode::No);

	enum class ExecutionType
	{
		CallApiWithBlocks,
		CallVariadic, // <= 4 args
		CallDynamic,  // >  4 args,
		Inliner		  // forward raw args array
	};

	typedef VariableStorage(*CallDynamicSignature)(void* obj, VariableStorage*, int);

	FunctionCall(Factory& f, const ValueTree& v) :
		FunctionCallBase(f, v, Helpers::getFunctionData(f, v))
	{
		if (hasThisPointer)
		{
			inlinerData.args.push_back(VariableStorage());
			argExpressions.push_back(Helpers::getChildExpression(this, 0));

			// Member inliners need the receiver's storage, not a by-value dyn view.
			if (inliner != nullptr)
				argRef.setBit(0, true);
		}

		for (int i = 0; i < getNumArguments(); i++)
		{
			inlinerData.args.push_back(VariableStorage());
			argExpressions.push_back(Helpers::getChildExpression(this, i + (int)hasThisPointer));
		}

		// FunctionData supports up to four native arguments. Interpreted functions
		// using callDynamicStatic are identified separately in resolveDataPointers().
		executionType = inliner != nullptr ? ExecutionType::Inliner :
			inlinerData.args.size() <= 4 ? ExecutionType::CallVariadic : ExecutionType::CallDynamic;

		jassert(inlinerData.args.size() == childStatements.size());

		// Native APIs borrow descriptor pointers. Cache the slots after the argument vector is final.
		if (executionType == ExecutionType::CallVariadic && v[AstIds::CallType].toString() == "ApiFunction")
		{
			for (int i = 0; i < getNumArguments(); ++i)
			{
				if (isBlockArgument(i))
				{
					apiBlocks.push_back({ &inlinerData.args[i], {} });
					executionType = ExecutionType::CallApiWithBlocks;
				}
			}
		}

		inlinerData.fillArgs(inlinerArgs);
	};

	void resolveDataPointers(Scope* s) override
	{
		FunctionCallBase::resolveDataPointers(s);

		if (inliner == nullptr && resolvedFunction.function == (void*)Function::callDynamicStatic)
			executionType = ExecutionType::CallDynamic;
	}

	VariableStorage callInternal(Scope* s) final override
	{	
		for (int i = 0; i < inlinerData.args.size(); i++)
			inlinerData.args[i] = getArgs(s, i, argExpressions[i].get());

		switch (executionType)
		{
		case ExecutionType::Inliner:
		{
			return inliner(inlinerArgs);
		}
		case ExecutionType::CallApiWithBlocks:
			for (auto& b : apiBlocks)
			{
				b.descriptor = *b.slot;
				*b.slot = VariableStorage(b.descriptor.getDataPointer(), 0);
			}
			[[fallthrough]];
		case ExecutionType::CallVariadic:
		{
			if (resolvedFunction.returnType.getType() == Types::ID::Void)
			{
				resolvedFunction.callVoidDynamic(inlinerData.args.data(), inlinerData.args.size());
				return VariableStorage();
			}
			else
			{
				return resolvedFunction.callDynamic(inlinerData.args.data(), inlinerData.args.size());
			}
		}
		case ExecutionType::CallDynamic:
		{
			auto f = (CallDynamicSignature)resolvedFunction.function;
			return f(resolvedFunction.object, inlinerData.args.data(), inlinerData.args.size());
		}
		}
	}

	struct ApiBlock
	{
		VariableStorage* slot;
		VariableStorage descriptor;
	};

	std::vector<ApiBlock> apiBlocks;
	ExecutionType executionType;
	std::vector<ExprPtr> argExpressions;
};

} // namespace nodes
} // namespace interpreter
} // namespace snex
