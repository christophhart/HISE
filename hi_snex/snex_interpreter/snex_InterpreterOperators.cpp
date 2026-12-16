namespace snex {
namespace interpreter {
namespace nodes {

struct BinaryOp : public Expression
{
	SNEX_INTERPRETER_NODE(BinaryOp, WantsNode::No);

	BinaryOp(Factory& f, const ValueTree& v, bool initOp=true) :
		Expression(f, v),
		l(Helpers::getChildExpression(this, 0)),
		r(Helpers::getChildExpression(this, 1)),
		opMode(OpFunctions::BinaryOp::getOpType(v)),
		op(initOp ? OpFunctions::BinaryOp::getFunctionPtr(getTypeInfo(), opMode) : nullptr)
	{
		jassert(!initOp || op != nullptr);
	};

	VariableStorage getResult(Scope* s) override
	{
		if (op != nullptr)
		{
			auto lv = l->getResult(s);
			auto rv = r->getResult(s);
			return op(lv, rv);
		}

		String msg;
		msg << "Can't resolve binary op '";
		msg << astNode[AstIds::OpType].toString();
		msg << "' for type " + getTypeInfo().toString();

		throwRuntimeError(msg);
	}

	TypeInfo getTypeInfo() const override
	{
		return l->getTypeInfo();
	}

	Expression::ExprPtr l, r;
	const OpFunctions::BinaryOp::Ops opMode;
	OpFunctions::BinaryOp::Function op = nullptr;
};



struct Comparison : public BinaryOp
{
	SNEX_INTERPRETER_NODE(Comparison, WantsNode::No);

	Comparison(Factory& f, const ValueTree& v) :
		BinaryOp(f, v)
	{};
};

struct VectorOp : public BinaryOp
{
	SNEX_INTERPRETER_NODE(VectorOp, WantsNode::No);

	VectorOp(Factory& f, const ValueTree& v) :
		BinaryOp(f, v, false),
		scalar(v[AstIds::Scalar]),
		targetType(Helpers::getType(f, v, AstIds::TargetType)),
		targetNumElements(getStaticNumElements(targetType)),
		valueNumElements(getStaticNumElements(l->getTypeInfo()))
	{
		op = OpFunctions::BinaryOp::getVectorFunctionPtr(opMode, Types::ID::Float, scalar);
	};

	static int getStaticNumElements(const TypeInfo& type)
	{
		if (auto spanType = type.getTypedIfComplexType<SpanType>())
			return spanType->getNumElements();

		return -1;
	}

	VariableStorage convertToBlock(const VariableStorage& value, int staticNumElements)
	{
		if (value.getType() == Types::ID::Block)
			return value;

		if (value.getType() == Types::ID::Pointer)
		{
			if (staticNumElements >= 0)
			{
				if (staticNumElements > 0 && value.getDataPointer() == nullptr)
					throwRuntimeError("null vector data");

				return block(static_cast<float*>(value.getDataPointer()), staticNumElements);
			}

			auto view = OpFunctions::Data::readDynView(value);
			return block(static_cast<float*>(view.data), view.size);
		}

		throwRuntimeError("vector operand is not a block");
		return {};
	}

	VariableStorage getResult(Scope* s) override
	{
		if (op != nullptr)
		{
			auto value = l->getResult(s);

			if (!scalar)
				value = convertToBlock(value, valueNumElements);

			auto src = convertToBlock(r->getResult(s), targetNumElements);

			return op(src, value);
		}

		String msg;
		msg << "Can't resolve binary op '";
		msg << astNode[AstIds::OpType].toString();
		msg << "' for type " + getTypeInfo().toString();

		return throwRuntimeError(msg);
	}

	TypeInfo getTypeInfo() const override
	{
		return targetType;
	}

	const bool scalar;
	TypeInfo targetType;
	const int targetNumElements;
	const int valueNumElements;
};

struct Increment : public Expression
{
	SNEX_INTERPRETER_NODE(Increment, WantsNode::No);

	Increment(Factory& f, const ValueTree& v) :
	  Expression(f, v),
	  isPre((bool)v[AstIds::IsPre]),
	  target(Helpers::getChildExpression(this, 0)),
	  updateFunctions(OpFunctions::Data::getFunctionPtr(target->getTypeInfo()))
	{
		auto isDec = (bool)v[AstIds::IsDec];
		auto opMode = isDec ? OpFunctions::BinaryOp::Ops::SUB : OpFunctions::BinaryOp::Ops::ADD;
		op = OpFunctions::BinaryOp::getFunctionPtr(target->getTypeInfo(), opMode);
	};

	void assign(Scope* s, const VariableStorage& v) override
	{
		throwRuntimeError("Can't assign to increment operator");
	}

	VariableStorage getResult(Scope* s) override
	{
		auto address = target->getLValue(s);
		auto prevValue = updateFunctions.first(address);
		auto postValue = op(prevValue, 1);
		updateFunctions.second(address, postValue);
		return isPre ? postValue : prevValue;
	}

	TypeInfo getTypeInfo() const override
	{
		return target->getTypeInfo();
	}

	const bool isPre;
	ExprPtr target;
	const OpFunctions::Data::Functions updateFunctions;
	OpFunctions::BinaryOp::Function op;
};

struct Cast : public Expression
{
	SNEX_INTERPRETER_NODE(Cast, WantsNode::No);

	Cast(Factory& f, const ValueTree& v) :
		Expression(f, v),
		targetType(Helpers::getType(f, v, AstIds::Target)),
		sourceValue(Helpers::getChildExpression(this, 0)),
		castFunction(OpFunctions::Cast::getFunctionPtr(targetType))
	{
		jassert(castFunction != nullptr);
	};

	VariableStorage getResult(Scope* s) override
	{
		auto v = sourceValue->getResult(s);
		return castFunction(v);
	}

	TypeInfo getTypeInfo() const override
	{
		return targetType;
	}

	TypeInfo targetType;
	ExprPtr sourceValue;
	OpFunctions::Cast::Function castFunction = nullptr;
};

struct LogicalNot : public Expression
{
	SNEX_INTERPRETER_NODE(LogicalNot, WantsNode::No);

	LogicalNot(Factory& f, const ValueTree& v) :
		Expression(f, v),
		value(Helpers::getChildExpression(this, 0))
	{};

	VariableStorage getResult(Scope* s) override
	{
		auto v = value->getResult(s).toInt();
		return VariableStorage(v == 0);
	}

	TypeInfo getTypeInfo() const override
	{
		return TypeInfo(Types::ID::Integer);
	}

	ExprPtr value;
};

struct Negation : public Expression
{
	SNEX_INTERPRETER_NODE(Negation, WantsNode::No);

	Negation(Factory& f, const ValueTree& v) :
		Expression(f, v),
		value(Helpers::getChildExpression(this, 0)),
		t(value->getTypeInfo().getType())
	{};

	VariableStorage getResult(Scope* s) override
	{
		auto v = value->getResult(s);

		switch (t)
		{
		case Types::ID::Integer: return (int)v * -1;
		case Types::ID::Float:   return (float)v * -1.0f;
		case Types::ID::Double:  return (double)v * -1.0;
		default:				 return throwRuntimeError("Can't negate non-numeric types");
		}
	}

	TypeInfo getTypeInfo() const override
	{
		return value->getTypeInfo();
	}

	ExprPtr value;
	const Types::ID t;
};

struct Subscript : public Expression
{
	SNEX_INTERPRETER_NODE(Subscript, WantsNode::No);

	Subscript(Factory& f, const ValueTree& v) :
	  Expression(f, v),
	  parentType (Helpers::getType(f, v, AstIds::ParentType)),
	  elementType(Helpers::getType(f, v, AstIds::ElementType)),
	  elementSize(elementType.getRequiredByteSize()),
	  isReference(elementType.isRef()),
	  isDyn      (parentType.getTypedComplexType<DynType>() != nullptr),
	  parent     (Helpers::getChildExpression(this, 0)),
	  index      (Helpers::getChildExpression(this, 1)),
	  f          (OpFunctions::Data::getFunctionPtr(elementType)),
	  customArgs(*this)
	{
		if (auto st = parentType.getTypedComplexType<StructType>())
		{
			customData.argTypes.push_back(st);
			customData.argTypes.push_back(nullptr);
			customFunction = OpFunctions::Inliners::getInliner(st, FunctionClass::SpecialSymbols::Subscript);

			customData.fillArgs(customArgs);

			if (customFunction == nullptr)
			{
				throwRuntimeError("unimplemented subscript inliner for " + parentType.toString());
			}
		}
		else if (auto sp = parentType.getTypedIfComplexType<SpanType>())
		{
			numElementsFromSpan = sp->getNumElements();
		}
	};

	VariableStorage getResult(Scope* s) override
	{
		if (customFunction != nullptr && !isReference)
			return callCustomSubscript(s);

		return f.first(getLValue(s));
	}

	void assign(Scope* s, const VariableStorage& v) override
	{
		f.second(getLValue(s), v);
	}

	Scope::LValue& getLValue(Scope* s) override
	{
		try
		{
			if (customFunction != nullptr)
			{
				if (!isReference)
					return Expression::getLValue(s);

				auto result = callCustomSubscript(s);
				if (result.getType() != Types::ID::Pointer)
					throwRuntimeError("subscript inliner did not return a reference");

				if (result.getDataPointer() == nullptr)
					throwRuntimeError("null subscript result");

				address = { result.getDataPointer(), 0 };
				return address;
			}

			auto parentValue = parent->getResult(s);
			void* dataPtr = nullptr;

			auto idx = index->getResult(s).toInt();

			int thisBounds = numElementsFromSpan;

			if (isDyn)
			{
				auto view = OpFunctions::Data::readDynView(parentValue);

				dataPtr = view.data;
				thisBounds = view.size;
			}
			else
			{
				dataPtr = parentValue.toPtr();
			}

			if (!isPositiveAndBelow(idx, thisBounds))
			{
				String msg;
				msg << "[]-operator out of bounds: [";
				msg << String(idx);
				msg << "]. max size: " << String(thisBounds);
				throwRuntimeError(msg);
			}
			
			if (dataPtr == nullptr)
				throwRuntimeError("null subscript data");

			address = { dataPtr, elementSize * idx };
			return address;
		}
		catch (Scope::ScopeError& e)
		{
			String msg;
			msg << "[]-operator: " << e.toString();
			throwRuntimeError(msg);
		}
		
	}

	VariableStorage callCustomSubscript(Scope* s)
	{
		VariableStorage args[2];
		args[0] = parent->getResult(s);
		args[1] = index->getResult(s);

		customArgs.args = { args, 2 };
		return customFunction(customArgs);
	}

	TypeInfo getTypeInfo() const override
	{
		return elementType;
	}

	Scope::LValue address;
	TypeInfo parentType;
	TypeInfo elementType;
	const size_t elementSize;
	const bool isReference;
	const bool isDyn;
	int numElementsFromSpan = -1;
	ExprPtr parent;
	ExprPtr index;
	OpFunctions::Data::Functions f;

	OpFunctions::Inliners::ArgContainer customData;
	OpFunctions::Inliners::Args customArgs;
	OpFunctions::Inliners::Prototype customFunction = nullptr;
	
};

} // namespace nodes
} // namespace interpreter
} // namespace snex
