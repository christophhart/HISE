
bool snex::mir::TypeConverters::forEachChild(const ValueTree& v, const std::function<bool(const ValueTree&)>& f)
{
	if (f(v))
		return true;

	for (auto c : v)
	{
		if (forEachChild(c, f))
			return true;
	}

	return false;
}

snex::NamespacedIdentifier snex::mir::TypeConverters::String2NamespacedIdentifier(const String& symbol)
{
	return NamespacedIdentifier::fromString(symbol.fromFirstOccurrenceOf(" ", false, false));
}

snex::Types::ID snex::mir::TypeConverters::MirType2TypeId(MIR_type_t t)
{
	if (t == MIR_T_I64)
		return Types::ID::Integer;
	if (t == MIR_T_F)
		return Types::ID::Float;
	if (t == MIR_T_D)
		return Types::ID::Double;
	if (t == MIR_T_P)
		return Types::ID::Pointer;

	return Types::ID::Void;
}

MIR_type_t snex::mir::TypeConverters::Type2MirType(const LoweringType& t)
{
	auto m = t.getType();

	if (m == Types::ID::Integer)
		return MIR_T_I64;
	if (m == Types::ID::Float)
		return MIR_T_F;
	if (m == Types::ID::Double)
		return MIR_T_D;
	if (m == Types::ID::Pointer)
		return MIR_T_P;

	jassertfalse;
	return MIR_T_I8;
}

String snex::mir::TypeConverters::NamespacedIdentifier2MangledMirVar(const NamespacedIdentifier& id)
{
	return MirDescriptorHelpers::getMangledMirIdentifier(id);
}

MIR_var snex::mir::TypeConverters::SymbolToMirVar(const LoweringSymbol& s)
{
	MIR_var t;
	t.name = s.id.getIdentifier().toString().getCharPointer().getAddress();
	t.size = 0;
	t.type = Type2MirType(s.typeInfo);
	return t;
}

String snex::mir::TypeConverters::Function2MirTextLabel(const NamespacedIdentifier& objectType, const LoweringFunction& f)
{
	return f.toMirLabel(objectType);
}



String snex::mir::TypeConverters::MirType2MirTextType(const MIR_type_t& t)
{
	if (t == MIR_T_I64)
		return "i64";
	if (t == MIR_T_P)
		return "i64";
	if (t == MIR_T_D)
		return "d";
	if (t == MIR_T_F)
		return "f";

	throw String("Unknown type");
}

String snex::mir::TypeConverters::Symbol2MirTextSymbol(const LoweringSymbol& s)
{
	String t;

	auto tn = Type2MirTextType(s.typeInfo);

	if (s.typeInfo.isRef() && tn != "p")
		tn = "i64";

	t << tn << ":" << NamespacedIdentifier2MangledMirVar(s.id);
	return t;
}

String snex::mir::TypeConverters::Type2MirTextType(const LoweringType& t, bool refToPtr)
{
	if (refToPtr && t.isRef())
		return "i64";

	if (t.getType() == Types::ID::Integer)
		return "i64";
	if (t.getType() == Types::ID::Double)
		return "d";
	if (t.getType() == Types::ID::Float)
		return "f";
	if (t.getType() == Types::ID::Pointer ||
		t.getType() == Types::ID::Block)
		return "p";

	throw String("Unknown type");
}

String snex::mir::TypeConverters::MirTypeAndToken2InstructionText(MIR_type_t type, const String& token)
{
	StringPairArray intOps, fltOps, dblOps;

	intOps.set("=", "MOV");
	intOps.set("+", "ADD");
	intOps.set("-", "SUB");
	intOps.set("*", "MUL");
	intOps.set("/", "DIV");
	intOps.set("%", "MOD");
	intOps.set(">", "GTS");
	intOps.set(">=", "GES");
	intOps.set("<", "LTS");
	intOps.set("<=", "LES");
	intOps.set("==", "EQ");
	intOps.set("!=", "NE");
    intOps.set("&&", "AND");
    intOps.set("||", "OR");

	fltOps.set("=", "FMOV");
	fltOps.set("+", "FADD");
	fltOps.set("-", "FSUB");
	fltOps.set("*", "FMUL");
	fltOps.set("/", "FDIV");
	fltOps.set(">", "FGT");
	fltOps.set(">=", "FGE");
	fltOps.set("<", "FLT");
	fltOps.set("<=", "FLE");
	fltOps.set("==", "FEQ");
	fltOps.set("!=", "FNE");

	dblOps.set("=", "DMOV");
	dblOps.set("+", "DADD");
	dblOps.set("-", "DSUB");
	dblOps.set("*", "DMUL");
	dblOps.set("/", "DDIV");
	dblOps.set(">", "DGT");
	dblOps.set(">=", "DGE");
	dblOps.set("<", "DLT");
	dblOps.set("<=", "DLE");
	dblOps.set("==", "DEQ");
	dblOps.set("!=", "DNE");

	if (type == MIR_T_I64 ||
        type == MIR_T_P)	return intOps.getValue(token, "").toLowerCase();
	if (type == MIR_T_F)	return fltOps.getValue(token, "").toLowerCase();
	if (type == MIR_T_D)	return dblOps.getValue(token, "").toLowerCase();

	jassertfalse;
	return "";
}

String snex::mir::TypeConverters::TemplateString2MangledLabel(const String& templateArgs)
{
	return templateArgs.removeCharacters(" <>,");
}

String snex::mir::TypeConverters::StringOperand2ReturnBlock(const String& op, int returnBlockSize)
{
	return "rblk:" + String(returnBlockSize) + "(" + op + ")";
}

String snex::mir::TypeConverters::TypeAndReturnBlockToReturnType(const LoweringType& rt, int returnBlockSize/*=-1*/)
{
	if (returnBlockSize != -1)
		return StringOperand2ReturnBlock("return_block", returnBlockSize);
	else if (rt.isValid())
		return Type2MirTextType(rt, true);
	else
		return {};
}

String snex::mir::TypeConverters::VectorOp2Signature(const ValueTree& v)
{
	const String vf = "pointer& Math::{FUNCTION}(pointer& Param0, pointer& Param1)";
	const String sf = "pointer& Math::{FUNCTION}(pointer& Param0, float Param1)";

	auto isScalar = (bool)v[InstructionPropertyIds::Scalar];

	auto prototypeToUse = isScalar ? sf : vf;

	auto opType = v[InstructionPropertyIds::OpType].toString()[0];

	String op = "v";

	switch (opType)
	{
	case '*': op << "mul"; break;
	case '+': op << "add"; break;
	case '-': op << "sub"; break;
	case '/': op << "div"; break;
	case '=': op << "mov"; break;
	}

	if (isScalar)
		op << "s";

	return prototypeToUse.replace("{FUNCTION}", op);
}
