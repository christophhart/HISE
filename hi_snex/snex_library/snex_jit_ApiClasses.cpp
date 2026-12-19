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

// Derive block mutability and reference returns from the native hmath signature.
template <typename T> static TypeInfo vectorMathType(ComplexType::Ptr blockType)
{
	if constexpr (std::is_same_v<T, block&> || std::is_same_v<T, const block&>)
		return TypeInfo(blockType, std::is_same_v<T, const block&>, true);
	else
		return TypeInfo::fromT<T>();
}

template <typename R, typename... Args>
static FunctionData* vectorMathFunction(ComplexType::Ptr blockType, const Identifier& name, R (*fn)(Args...))
{
	auto f = new FunctionData();
	f->id = NamespacedIdentifier("Math").getChildId(name);
	f->function = reinterpret_cast<void*>(fn);
	f->returnType = vectorMathType<R>(blockType);
	int i = 0;
	(f->addArgs(Identifier("arg" + String(i++)), vectorMathType<Args>(blockType)), ...);
	return f;
}


#define INT_TARGET INT_REG_W(d->target)
#define FP_TARGET FP_REG_W(d->target)
#define ARGS(i) d->args[i]

MathFunctions::MathFunctions(bool addInlinedFunctions, ComplexType::Ptr blockType) :
	FunctionClass(NamespacedIdentifier("Math"))
{
	jassert(blockType != nullptr);

	addFunctionConstant("PI", hmath::PI);
	addFunctionConstant("E", hmath::E);
	addFunctionConstant("SQRT2", hmath::SQRT2);
	addFunctionConstant("FORTYTWO", hmath::FORTYTWO);

#define SNEX_VECTOR_MATH(name) addFunction(vectorMathFunction(blockType, #name, hmath::name))
	SNEX_VECTOR_MATH(vcomplex2magphase);
	SNEX_VECTOR_MATH(vmagphase2complex);
	SNEX_VECTOR_MATH(vcmul);
	SNEX_VECTOR_MATH(vcmulconj);
	SNEX_VECTOR_MATH(vcnormalise);
	SNEX_VECTOR_MATH(vcmagsq);
	SNEX_VECTOR_MATH(vatan2);
	SNEX_VECTOR_MATH(vhypot);
	SNEX_VECTOR_MATH(vsincos);
	SNEX_VECTOR_MATH(vwrapphase);
	SNEX_VECTOR_MATH(vdiv);
	SNEX_VECTOR_MATH(vsqrt);
	SNEX_VECTOR_MATH(vaddmul);
	SNEX_VECTOR_MATH(vaddmuls);
	SNEX_VECTOR_MATH(vramp);
	SNEX_VECTOR_MATH(vthresh);
	SNEX_VECTOR_MATH(vmax);
	SNEX_VECTOR_MATH(venergy);
	SNEX_VECTOR_MATH(vdot);
#undef SNEX_VECTOR_MATH

	{
		auto p = new FunctionData();
		p->id = getClassName().getChildId("peak");
		p->returnType = Types::ID::Float;
		p->addArgs("b", TypeInfo(blockType, true, true));
		p->function = (void*)hmath::peakStatic;
		p->object = nullptr;
		addFunction(p);
	}
    
	auto addScalar = [&](auto sample)
	{
		using T = decltype(sample);
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::min, T, T, "min");
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::max, T, T, "max");
		HNODE_JIT_ADD_C_FUNCTION_1(T, hmath::abs, T, "abs");
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::range, T, T, T, "range");
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::fmod, T, T, "fmod");
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::wrap, T, T, "wrap");
	};
	addScalar(0);
	addScalar(0.0);
	addScalar(0.0f);

	auto addFloatingPoint = [&](auto sample)
	{
		using T = decltype(sample);
		auto unary = [&](const char* name, T(*fn)(T))
		{
			HNODE_JIT_ADD_C_FUNCTION_1(T, fn, T, name);
		};
		unary("sin", hmath::sin);
		unary("cos", hmath::cos);
		unary("tan", hmath::tan);
		unary("asin", hmath::asin);
		unary("acos", hmath::acos);
		unary("atan", hmath::atan);
		unary("sinh", hmath::sinh);
		unary("cosh", hmath::cosh);
		unary("tanh", hmath::tanh);
		unary("atanh", hmath::atanh);
		unary("log", hmath::log);
		unary("log10", hmath::log10);
		unary("exp", hmath::exp);
		unary("sqr", hmath::sqr);
		unary("sqrt", hmath::sqrt);
		unary("ceil", hmath::ceil);
		unary("floor", hmath::floor);
		unary("round", hmath::round);

		HNODE_JIT_ADD_C_FUNCTION_1(int, hmath::isinf, T, "isinf");
		HNODE_JIT_ADD_C_FUNCTION_1(int, hmath::isnan, T, "isnan");
		unary("sanitize", hmath::sanitize);
		unary("fastsin", hmath::fastsin);
		unary("fastcos", hmath::fastcos);
		unary("fasttan", hmath::fasttan);
		unary("fastsinh", hmath::fastsinh);
		unary("fastcosh", hmath::fastcosh);
		unary("fasttanh", hmath::fasttanh);
		unary("fastexp", hmath::fastexp);
		unary("sign", hmath::sign);
		unary("db2gain", hmath::db2gain);
		unary("gain2db", hmath::gain2db);
		unary("sig2mod", hmath::sig2mod);
		unary("mod2sig", hmath::mod2sig);

		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::pow, T, T, "pow");
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::map, T, T, T, "map");
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::norm, T, T, T, "norm");
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::smoothstep, T, T, T, "smoothstep");
	};
	addFloatingPoint(0.0);
	addFloatingPoint(0.0f);
	HNODE_JIT_ADD_C_FUNCTION_0(double, hmath::randomDouble, "randomDouble");

	HNODE_JIT_ADD_C_FUNCTION_0(float, hmath::random, "random");

	using ScalarFunc = void*(*)(void*, float);
	using VectorFunc = void*(*)(void*, void*);

	HNODE_JIT_ADD_C_FUNCTION_2(void*, (ScalarFunc)hmath::vmuls, void*, float, "vmuls");
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (ScalarFunc)hmath::vadds, void*, float, "vadds");
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (ScalarFunc)hmath::vmovs, void*, float, "vmovs");
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vmul, void*, void*, "vmul");
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vadd, void*, void*, "vadd");
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vsub, void*, void*, "vsub");
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vmov, void*, void*, "vmov");
	SET_SNEX_DOCS(this, Math);

	for (auto f : functions)
		f->setConst(true);

	if (!addInlinedFunctions)
		return;


	for (auto& f : functions)
	{
		const auto id = f->id.getIdentifier();
		if (id == Identifier("min") || id == Identifier("max"))
		{
			const bool minimum = id == Identifier("min");
			f->inliner = Inliner::createHighLevelInliner(f->id, [minimum](InlineData* b)
			{
				cppgen::Base c;
				// Match jmin/jmax exactly: unordered or equal comparisons select a.
				c << (minimum ? "return b < a ? b : a;" : "return a < b ? b : a;");
				return SyntaxTreeInlineParser(b, { "a", "b" }, c).flush();
			});
		}
		if (id == Identifier("range"))
		{
			f->inliner = Inliner::createHighLevelInliner(f->id, [](InlineData* b)
			{
				cppgen::Base c;
				// Match jlimit rather than composing min/max, which differs for NaN.
				c << "return value < lower ? lower : (upper < value ? upper : value);";
				return SyntaxTreeInlineParser(b, { "value", "lower", "upper" }, c).flush();
			});
		}
		if (f->id.getIdentifier() == Identifier("wrap"))
		{
			f->inliner = Inliner::createHighLevelInliner(f->id, [](InlineData* b)
			{
				cppgen::Base c;
#if SNEX_WRAP_ALL_NEGATIVE_INDEXES
				// Signed remainder lets the negative branch avoid an opaque Math.abs call.
				// Integer fmod expands to %, while floating fmod retains its native implementation.
				c << "auto w = Math.fmod(value, limit);";
				c << "return value >= 0 ? w : Math.fmod(limit + w, limit);";
#else
				c << "return Math.fmod(value + limit, limit);";
#endif
				return SyntaxTreeInlineParser(b, { "value", "limit" }, c).flush();
			});
		}
		if (f->id.getIdentifier() == Identifier("fmod") && f->returnType == Types::ID::Integer)
		{
			f->inliner = Inliner::createHighLevelInliner(f->id, [](InlineData* b)
			{
				cppgen::Base c;
				c << "return a % b;";
				return SyntaxTreeInlineParser(b, { "a", "b" }, c).flush();
			});
		}

	}
}


struct Funky
{
	Funky(InlineData* b) : b_(b), args({}) { resolveType(); };
	Funky(InlineData* b, const StringArray& arguments) : b_(b), args(arguments) { resolveType(); }
	Funky(InlineData* b, const String& a1) : b_(b), args(StringArray::fromTokens(a1, ",", "")) { args.trim(); resolveType(); };

	Funky& operator<<(double v)
	{
		currentLine << getLiteral(v);
		return *this;
	}

	Funky& operator<<(const String& s)
	{
		currentLine << s;

		if (s.contains(";"))
			flushLine(false);

		return *this;
	}

	void flushLine(bool addMissingSemicolon = true)
	{
		if (addMissingSemicolon && currentLine.isNotEmpty() && !currentLine.endsWith(";"))
			currentLine << ";";

		c << currentLine;
		currentLine = {};
	}

	Result flush()
	{
		if (currentLine.isNotEmpty())
			flushLine();

		return SyntaxTreeInlineParser(b_, args, c).flush();
	}

	operator Result()
	{
		return flush();
	}

private:

	void resolveType()
	{
		auto st = b_->toSyntaxTreeData();

		if (st->target != nullptr)
			type = st->target->getType();

		if (type == Types::ID::Dynamic || type == Types::ID::Void)
		{
			for (auto a : b_->toSyntaxTreeData()->args)
			{
				type = a->getType();

				if (type != Types::ID::Dynamic)
					break;
			}
		}
	}

	String getLiteral(double value)
	{
		VariableStorage v(type, var(value));
		return Types::Helpers::getCppValueString(value);
	}

	Types::ID type = Types::ID::Dynamic;
	String currentLine;
	InlineData* b_;
	cppgen::Base c;
	StringArray args;
};



}
}
