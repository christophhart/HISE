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
USE_ASMJIT_NAMESPACE;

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
#define SETUP_MATH_INLINE(name) auto d = d_->toAsmInlineData(); \
								auto& cc = d->gen.cc; \
								auto type = d->target->getType(); \
								d->target->createRegister(cc); \
								cc.setInlineComment(name); \
								ignoreUnused(d, cc, type);


MathFunctions::MathFunctions(bool addInlinedFunctions, ComplexType::Ptr blockType) :
	FunctionClass(NamespacedIdentifier("Math"))
{
	jassert(blockType != nullptr);

	addFunctionConstant("PI", hmath::PI);
	addFunctionConstant("E", hmath::E);
	addFunctionConstant("SQRT2", hmath::SQRT2);
	addFunctionConstant("FORTYTWO", hmath::FORTYTWO);

	auto describe = [this](const String& summary, FunctionData::DocPairs fields)
	{
		functions.getLast()->document(summary, fields);
	};

#define SNEX_VECTOR_MATH(name) addFunction(vectorMathFunction(blockType, #name, hmath::name))
	SNEX_VECTOR_MATH(vcomplex2magphase);
	describe("Converts split complex bins to polar coordinates in place.",
		{ { "real", "Real parts, replaced by magnitudes" }, { "imag", "Imaginary parts, replaced by radians" } });
	SNEX_VECTOR_MATH(vmagphase2complex);
	describe("Converts polar coordinates to split complex bins in place.",
		{ { "magnitude", "Replaced by real parts" }, { "phase", "Radians, replaced by imaginary parts" } });
	FunctionData::DocPairs factors = { { "x", "Real input and output" }, { "y", "Imaginary input and output" },
		{ "a", "Real part of the multiplier" }, { "b", "Imaginary part of the multiplier" } };
	SNEX_VECTOR_MATH(vcmul);
	describe("Multiplies `x + iy` by `a + ib` in place.", factors);
	SNEX_VECTOR_MATH(vcmulconj);
	describe("Multiplies `x + iy` by the conjugate `a - ib` in place.", factors);
	SNEX_VECTOR_MATH(vcnormalise);
	describe("Scales nonzero complex bins to unit magnitude.",
		{ { "x", "Real parts, modified in place" }, { "y", "Imaginary parts, modified in place" } });
	const FunctionData::DocField output { "$returnType", "Reference to the modified destination" };
	const FunctionData::DocField dst { "dst", "Destination block" };
	SNEX_VECTOR_MATH(vcmagsq);
	describe("Writes `x*x + y*y` to the destination.",
		{ output, dst, { "x", "Real parts" }, { "y", "Imaginary parts" } });
	SNEX_VECTOR_MATH(vatan2);
	describe("Replaces y with the angle `atan2(y, x)` in radians.",
		{ output, { "y", "Vertical coordinates and destination" }, { "x", "Horizontal coordinates" } });
	SNEX_VECTOR_MATH(vhypot);
	describe("Replaces x with the magnitude of `x + iy`.",
		{ output, { "x", "Real parts and destination" }, { "y", "Imaginary parts" } });
	SNEX_VECTOR_MATH(vsincos);
	describe("Computes sine and cosine together.",
		{ { "sine", "Sine output" }, { "cosine", "Cosine output" }, { "angle", "Input angles in radians" } });
	SNEX_VECTOR_MATH(vwrapphase);
	describe("Wraps angles to `[-pi, pi)`.", { output, { "phase", "Destination containing angles in radians" } });
	SNEX_VECTOR_MATH(vdiv);
	describe("Divides each destination sample in place.", { output, dst, { "divisor", "Nonzero divisors" } });
	SNEX_VECTOR_MATH(vsqrt);
	describe("Takes the square root of each nonnegative sample in place.", { output, dst });
	SNEX_VECTOR_MATH(vaddmul);
	describe("Accumulates `a*b` into the destination.",
		{ output, dst, { "a", "First factor" }, { "b", "Second factor" } });
	SNEX_VECTOR_MATH(vaddmuls);
	describe("Adds a scaled block to the destination.", { output, dst, { "a", "Source block" }, { "scale", "Gain" } });
	SNEX_VECTOR_MATH(vramp);
	describe("Fills the destination with `start + i * step`.",
		{ output, dst, { "start", "First sample" }, { "step", "Increment per sample" } });
	SNEX_VECTOR_MATH(vthresh);
	describe("Raises low samples to a minimum.", { output, dst, { "threshold", "Lower bound" } });
	SNEX_VECTOR_MATH(vmax);
	describe("Keeps the larger value at each position.", { output, dst, { "other", "Block to compare" } });
	SNEX_VECTOR_MATH(venergy);
	describe("Measures block energy.", { { "$returnType", "Sum of squared samples" }, { "x", "Input block" } });
	SNEX_VECTOR_MATH(vdot);
	describe("Computes the dot product.", { { "$returnType", "Sum of pairwise products" },
		{ "x", "First input block" }, { "y", "Second input block" } });
#undef SNEX_VECTOR_MATH

	{
		auto p = new FunctionData();
		p->id = getClassName().getChildId("peak");
		p->returnType = Types::ID::Float;
		p->addArgs("b", TypeInfo(blockType, true, true));
		p->function = (void*)hmath::peakStatic;
		p->document("Measures the absolute peak of a block.",
			{ { "$returnType", "Largest absolute sample value" }, { "input", "Block to scan" } });
		p->object = nullptr;
		addFunction(p);
	}
    
	// Keep overloads together so one description covers all supported precisions.
	auto addScalar = [&](auto sample)
	{
		using T = decltype(sample);
		const FunctionData::DocField first { "firstValue", "First operand" };
		const FunctionData::DocField second { "secondValue", "Second operand" };
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::min, T, T, "min");
		describe("Compares two values.", { { "$returnType", "The smaller value" }, first, second });
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::max, T, T, "max");
		describe("Compares two values.", { { "$returnType", "The larger value" }, first, second });
		HNODE_JIT_ADD_C_FUNCTION_1(T, hmath::abs, T, "abs");
		describe("Removes the sign.", { { "$returnType", "Absolute value" }, { "input", "Signed value" } });
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::range, T, T, T, "range");
		describe("Clamps a value to an interval.", { { "$returnType", "Value limited to the inclusive bounds" },
			{ "input", "Value to clamp" }, { "lowerLimit", "Minimum" }, { "upperLimit", "Maximum" } });
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::fmod, T, T, "fmod");
		describe("Computes the remainder after division.", { { "$returnType", "Signed remainder" },
			{ "input", "Dividend" }, { "limit", "Nonzero divisor" } });
		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::wrap, T, T, "wrap");
		describe("Wraps positive and negative values into one cycle.", { { "$returnType", "Value in `[0, limit)`" },
			{ "input", "Position to wrap" }, { "limit", "Positive cycle length" } });
	};
	addScalar(0);
	addScalar(0.0);
	addScalar(0.0f);

	auto addFloatingPoint = [&](auto sample)
	{
		using T = decltype(sample);
		auto unary = [&](const char* name, T(*fn)(T), const char* summary, const char* input, const char* result)
		{
			HNODE_JIT_ADD_C_FUNCTION_1(T, fn, T, name);
			describe(summary, { { "$returnType", result }, { "input", input } });
		};
		unary("sin", hmath::sin, "Computes the sine.", "Angle in radians", "Sine in [-1, 1]");
		unary("cos", hmath::cos, "Computes the cosine.", "Angle in radians", "Cosine in [-1, 1]");
		unary("tan", hmath::tan, "Computes the tangent.", "Angle in radians", "Sine divided by cosine");
		unary("asin", hmath::asin, "Inverts sine.", "Value in [-1, 1]", "Angle in radians from -pi/2 to pi/2");
		unary("acos", hmath::acos, "Inverts cosine.", "Value in [-1, 1]", "Angle in radians from 0 to pi");
		unary("atan", hmath::atan, "Inverts tangent.", "Slope", "Angle in radians between -pi/2 and pi/2");
		unary("sinh", hmath::sinh, "Computes hyperbolic sine.", "Real argument", "Hyperbolic sine");
		unary("cosh", hmath::cosh, "Computes hyperbolic cosine.", "Real argument", "Hyperbolic cosine");
		unary("tanh", hmath::tanh, "Computes hyperbolic tangent.", "Real argument", "Saturated value in [-1, 1]");
		unary("atanh", hmath::atanh, "Inverts hyperbolic tangent.", "Value between -1 and 1", "Inverse tanh");
		unary("log", hmath::log, "Computes the natural logarithm.", "Positive value", "Logarithm to base e");
		unary("log10", hmath::log10, "Computes the common logarithm.", "Positive value", "Logarithm to base 10");
		unary("exp", hmath::exp, "Computes the exponential.", "Exponent", "Euler's number raised to the input");
		unary("sqr", hmath::sqr, "Squares a value.", "Value to square", "Input multiplied by itself");
		unary("sqrt", hmath::sqrt, "Computes a square root.", "Nonnegative value", "Nonnegative square root");
		unary("ceil", hmath::ceil, "Rounds up.", "Value to round", "Smallest integer not below the input");
		unary("floor", hmath::floor, "Rounds down.", "Value to round", "Largest integer not above the input");
		unary("round", hmath::round, "Rounds to an integer.", "Value to round", "Nearest integer");

		HNODE_JIT_ADD_C_FUNCTION_1(int, hmath::isinf, T, "isinf");
		describe("Tests for either infinity.", { { "$returnType", "1 if infinite, otherwise 0" }, { "value", "Input" } });
		HNODE_JIT_ADD_C_FUNCTION_1(int, hmath::isnan, T, "isnan");
		describe("Tests for a NaN.", { { "$returnType", "1 if not a number, otherwise 0" }, { "value", "Input" } });
		unary("sanitize", hmath::sanitize, "Removes invalid samples.", "Sample to check",
		      "Input with infinities, NaNs and denormals replaced by zero");

		unary("fastsin", hmath::fastsin, "Approximates sine.", "Radians in [-pi, pi]", "Approximate sine");
		unary("fastcos", hmath::fastcos, "Approximates cosine.", "Radians in [-pi, pi]", "Approximate cosine");
		unary("fasttan", hmath::fasttan, "Approximates tangent.", "Radians in (-pi/2, pi/2)", "Approximate tangent");
		unary("fastsinh", hmath::fastsinh, "Approximates hyperbolic sine.", "Value in [-5, 5]", "Approximate sinh");
		unary("fastcosh", hmath::fastcosh, "Approximates hyperbolic cosine.", "Value in [-5, 5]", "Approximate cosh");
		unary("fasttanh", hmath::fasttanh, "Approximates hyperbolic tangent.", "Value in [-5, 5]", "Approximate tanh");
		unary("fastexp", hmath::fastexp, "Approximates the exponential.", "Exponent in [-6, 4]", "Approximate exp");
	
		unary("sign", hmath::sign, "Checks the sign.", "Signed value", "-1, 0 or 1");
		unary("db2gain", hmath::db2gain, "Converts decibels to gain.", "Level in dB", "Linear amplitude ratio");
		unary("gain2db", hmath::gain2db, "Converts gain to decibels.", "Linear amplitude ratio", "Level in dB");
		unary("sig2mod", hmath::sig2mod, "Maps audio to modulation.", "Signal in [-1, 1]", "Value in [0, 1]");
		unary("mod2sig", hmath::mod2sig, "Maps modulation to audio.", "Value in [0, 1]", "Signal in [-1, 1]");

		HNODE_JIT_ADD_C_FUNCTION_2(T, hmath::pow, T, T, "pow");
		describe("Raises a number to a power.", { { "$returnType", "Base raised to the exponent" },
			{ "base", "Number to raise" }, { "exponent", "Power to apply" } });
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::map, T, T, T, "map");
		describe("Linearly maps a normalised value to an output range.", { { "$returnType", "Mapped value" },
			{ "input", "Normalised position" }, { "lowerLimit", "Value at 0" }, { "upperLimit", "Value at 1" } });
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::norm, T, T, T, "norm");
		describe("Normalises a value relative to an interval.", { { "$returnType", "Position in the interval" },
			{ "input", "Value to convert" }, { "lowerLimit", "Maps to 0" }, { "upperLimit", "Maps to 1" } });
		HNODE_JIT_ADD_C_FUNCTION_3(T, hmath::smoothstep, T, T, T, "smoothstep");
		describe("Interpolates smoothly between two thresholds.", { { "$returnType", "Transition from 0 to 1" },
			{ "input", "Position" }, { "lowerLimit", "Start of transition" }, { "upperLimit", "End of transition" } });
	};
	addFloatingPoint(0.0);
	addFloatingPoint(0.0f);
	HNODE_JIT_ADD_C_FUNCTION_0(double, hmath::randomDouble, "randomDouble");
	describe("Generates a random double.", { { "$returnType", "Random value in [0, 1)" } });

	HNODE_JIT_ADD_C_FUNCTION_0(float, hmath::random, "random");
	describe("Generates a random float.", { { "$returnType", "Random value in [0, 1)" } });

	using ScalarFunc = void*(*)(void*, float);
	using VectorFunc = void*(*)(void*, void*);

	HNODE_JIT_ADD_C_FUNCTION_2(void*, (ScalarFunc)hmath::vmuls, void*, float, "vmuls");
	describe("Scales each sample in place.", { output, dst, { "scale", "Linear gain" } });
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (ScalarFunc)hmath::vadds, void*, float, "vadds");
	describe("Adds a constant to each sample.", { output, dst, { "offset", "Amount to add" } });
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (ScalarFunc)hmath::vmovs, void*, float, "vmovs");
	describe("Fills the destination with a constant.", { output, dst, { "value", "New sample value" } });

	FunctionData::DocPairs blocks = { output, dst, { "source", "Source block of the same length" } };
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vmul, void*, void*, "vmul");
	describe("Multiplies the destination by the source sample by sample.", blocks);
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vadd, void*, void*, "vadd");
	describe("Adds the source to the destination.", blocks);
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vsub, void*, void*, "vsub");
	describe("Subtracts the source from the destination.", blocks);
	HNODE_JIT_ADD_C_FUNCTION_2(void*, (VectorFunc)hmath::vmov, void*, void*, "vmov");
	describe("Copies samples from the source to the destination.", blocks);

	for (auto f : functions)
		f->setConst(true);

	if (!addInlinedFunctions)
		return;

#if SNEX_ASMJIT_BACKEND
	addInliner("abs", Inliners::abs);
	addInliner("max", Inliners::max);
	addInliner("min", Inliners::min);
	addInliner("range", Inliners::range);
	addInliner("sign", Inliners::sign);
	addInliner("map", Inliners::map, Inliner::InlineType::HighLevel);
	addInliner("fmod", Inliners::fmod);
	addInliner("sin", Inliners::sin);
	addInliner("wrap", Inliners::wrap, Inliner::InlineType::HighLevel);
	addInliner("norm", Inliners::norm, Inliner::InlineType::HighLevel);
	addInliner("sig2mod", Inliners::sig2mod, Inliner::InlineType::HighLevel);
	addInliner("mod2sig", Inliners::mod2sig, Inliner::InlineType::HighLevel);
#endif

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


#if SNEX_ASMJIT_BACKEND
juce::Result MathFunctions::Inliners::abs(InlineData* d_)
{
	SETUP_MATH_INLINE("inline abs");

	IF_(int)
	{
		cc.mov(INT_TARGET, INT_REG_R(ARGS(0)));
		cc.neg(INT_TARGET);
		cc.cmovl(INT_TARGET, INT_REG_R(ARGS(0)));
	}

	IF_(float)
	{
        auto cv = Data128::fromU32(0x7fffffff);
		auto c = cc.newConst(asmjit::ConstPoolScope::kGlobal, cv.getData(), cv.size());

		FP_OP(cc.movss, d->target, ARGS(0));

		
		cc.andps(FP_TARGET, c);
	}
	IF_(double)
	{
        auto cv = Data128::fromU64(0x7fffffffffffffff);
		auto c = cc.newConst(asmjit::ConstPoolScope::kGlobal, cv.getData(), cv.size());
		cc.movsd(FP_TARGET, FP_REG_R(ARGS(0)));
		cc.andps(FP_TARGET, c);
	}

	return Result::ok();
}

juce::Result MathFunctions::Inliners::max(InlineData* d_)
{
	SETUP_MATH_INLINE("inline max");

	IF_(float)
	{
		FP_OP(cc.movss, d->target, ARGS(0));
		FP_OP(cc.maxss, d->target, ARGS(1));
	}
	IF_(double)
	{
		FP_OP(cc.movsd, d->target, ARGS(0));
		FP_OP(cc.maxsd, d->target, ARGS(1));
	}
	IF_(int)
	{
		ARGS(0)->loadMemoryIntoRegister(cc);

		INT_OP(cc.mov, d->target, ARGS(0));
		INT_OP(cc.cmp, ARGS(0),		ARGS(1));

		if (ARGS(1)->isImmediate())
			ARGS(1)->loadMemoryIntoRegister(cc);

		INT_OP_WITH_MEM(cc.cmovl, d->target, ARGS(1));
	}

	return Result::ok();
}

juce::Result MathFunctions::Inliners::min(InlineData* d_)
{
	SETUP_MATH_INLINE("inline min");

	IF_(float)
	{
		FP_OP(cc.movss, d->target, ARGS(0));
		FP_OP(cc.minss, d->target, ARGS(1));
	}
	IF_(double)
	{
		FP_OP(cc.movsd, d->target, ARGS(0));
		FP_OP(cc.minsd, d->target, ARGS(1));
	}
	IF_(int)
	{
		ARGS(0)->loadMemoryIntoRegister(cc);

		INT_OP(cc.mov, d->target, ARGS(0));
		INT_OP(cc.cmp, ARGS(0), ARGS(1));
		INT_OP_WITH_MEM(cc.cmovg, d->target, ARGS(1));
	}

	return Result::ok();
}

juce::Result MathFunctions::Inliners::range(InlineData* d_)
{
	SETUP_MATH_INLINE("inline range");

	IF_(float)
	{
		FP_OP(cc.movss, d->target, ARGS(0));
		FP_OP(cc.maxss, d->target, ARGS(1));
		FP_OP(cc.minss, d->target, ARGS(2));

	}
	IF_(double)
	{
		FP_OP(cc.movsd, d->target, ARGS(0));
		FP_OP(cc.maxsd, d->target, ARGS(1));
		FP_OP(cc.minsd, d->target, ARGS(2));
	}
	IF_(int)
	{
		auto v = ARGS(0);
		auto l = ARGS(1);
		auto u = ARGS(2);
		auto rv = d->target;
		rv->createRegister(cc);

		v->loadMemoryIntoRegister(cc);
		l->loadMemoryIntoRegister(cc);
		u->loadMemoryIntoRegister(cc);

		Intrinsics::range(cc, INT_REG_W(rv), INT_REG_R(v), INT_REG_R(l), INT_REG_R(u));
	}

	return Result::ok();
}

juce::Result MathFunctions::Inliners::sign(InlineData* d_)
{
	SETUP_MATH_INLINE("inline sign");

	ARGS(0)->loadMemoryIntoRegister(cc);

	IF_(float)
	{
		auto input = FP_REG_R(ARGS(0));
		auto target = FP_REG_W(d->target);
		auto zero = cc.newXmmSs();
		auto negative = cc.newLabel();
		auto finished = cc.newLabel();
		const float one = 1.0f, minusOne = -1.0f;
		auto positiveValue = cc.newConst(ConstPoolScope::kGlobal, &one, sizeof(one));
		auto negativeValue = cc.newConst(ConstPoolScope::kGlobal, &minusOne, sizeof(minusOne));

		cc.movss(target, input);
		cc.xorps(zero, zero);
		cc.ucomiss(input, zero);
		// Preserve the original value for unordered comparisons and either signed zero.
		cc.jp(finished);
		cc.je(finished);
		cc.jb(negative);
		cc.movss(target, positiveValue);
		cc.jmp(finished);
		cc.bind(negative);
		cc.movss(target, negativeValue);
		cc.bind(finished);
	}
	IF_(double)
	{
		auto input = FP_REG_R(ARGS(0));
		auto target = FP_REG_W(d->target);
		auto zero = cc.newXmmSd();
		auto negative = cc.newLabel();
		auto finished = cc.newLabel();
		const double one = 1.0, minusOne = -1.0;
		auto positiveValue = cc.newConst(ConstPoolScope::kGlobal, &one, sizeof(one));
		auto negativeValue = cc.newConst(ConstPoolScope::kGlobal, &minusOne, sizeof(minusOne));

		cc.movsd(target, input);
		cc.xorps(zero, zero);
		cc.ucomisd(input, zero);
		cc.jp(finished);
		cc.je(finished);
		cc.jb(negative);
		cc.movsd(target, positiveValue);
		cc.jmp(finished);
		cc.bind(negative);
		cc.movsd(target, negativeValue);
		cc.bind(finished);
	}

	return Result::ok();
}


juce::Result MathFunctions::Inliners::map(InlineData* b)
{
	Funky c(b, "v, minValue, maxValue");
	c << "return v * (maxValue - minValue) + minValue";
	return c;
}

juce::Result MathFunctions::Inliners::norm(InlineData* b)
{
	Funky c(b, "v, minValue, maxValue");
	{
		c << "return (v - minValue) / (maxValue - minValue)";
	}
	
	return c;
}

juce::Result MathFunctions::Inliners::sig2mod(InlineData* b)
{
	Funky c(b, "v");
	{
		c << "return v * " << 0.5 << " + " << 0.5;
	}

	return c;
}

juce::Result MathFunctions::Inliners::mod2sig(InlineData* b)
{
	Funky c(b, "v");
	{
		c << "return v * " << 2.0 << "-" << 1.0;
	}
	
	return c;
}

juce::Result MathFunctions::Inliners::wrap(InlineData* b)
{
	Funky c(b, "value, limit");
	{
		c << "auto w = Math.fmod(value, limit);";
		c << "return value >= " << 0.0 << " ? w : Math.fmod(limit + w, limit)";
	}
	
	return c;
}

juce::Result MathFunctions::Inliners::fmod(InlineData* d_)
{
	SETUP_MATH_INLINE("inline fmod");

	X86Mem x = d->gen.createFpuMem(ARGS(0));
	X86Mem y = d->gen.createFpuMem(ARGS(1));
	auto u = d->gen.createStack(d->target->getType());

	cc.fld(y);
	cc.fld(x);
	cc.fprem();
	cc.fstp(x);
	cc.fstp(u);

	d->gen.writeMemToReg(d->target, x);

	return Result::ok();
}

static constexpr int TableSize = 1024;
static float sinTable[TableSize];
static double sinTableDouble[TableSize];

juce::Result MathFunctions::Inliners::sin(InlineData* d_)
{
	SETUP_MATH_INLINE("inline sin");

	for (int i = 0; i < TableSize; i++)
	{
		double v = ((double)i / (double)TableSize) * double_Pi * 2.0;

		v = std::sin(v);

		sinTableDouble[i] = v;
		sinTable[i] = (float)v;
	}

	auto i1 = cc.newGpq();
	auto i2 = cc.newGpq();
	

	d->target->loadMemoryIntoRegister(cc);
	
	x86::Xmm tmpFloat;
	x86::Xmm idx;
	x86::Mem tableSize;

	bool isDouble = d->args[0]->getType() == Types::ID::Double;

	if (isDouble)
	{
		idx = cc.newXmmSd();
		tmpFloat = cc.newXmmSd();
		tableSize = cc.newDoubleConst(ConstPoolScope::kGlobal, (double)TableSize / (2.0 * double_Pi));

		if (d->args[0]->isMemoryLocation())
			cc.movsd(idx, d->args[0]->getAsMemoryLocation());
		else
			cc.movsd(idx, FP_REG_R(d->args[0]));

		cc.mulsd(idx, tableSize);
		cc.cvttsd2si(i1, idx);
		cc.cvtsi2sd(tmpFloat, i1);
		cc.subsd(idx, tmpFloat);
	}
	else
	{
		idx = cc.newXmmSs();
		tmpFloat = cc.newXmmSs();
		tableSize = cc.newFloatConst(ConstPoolScope::kGlobal, (float)TableSize / (2.0f * float_Pi));

		if (d->args[0]->isMemoryLocation())
			cc.movss(idx, d->args[0]->getAsMemoryLocation());
		else
			cc.movss(idx, FP_REG_R(d->args[0]));

		cc.mulss(idx, tableSize);
		cc.cvttss2si(i1, idx);
		cc.cvtsi2ss(tmpFloat, i1);
		cc.subss(idx, tmpFloat);
	}

	cc.lea(i2, x86::ptr(i1).cloneAdjusted(1));
	cc.and_(i1, TableSize - 1);
	cc.and_(i2, TableSize - 1);

	auto adr = isDouble ? (uint64_t)sinTableDouble : (uint64_t)sinTable;

	auto dataReg = cc.newGpq();
	cc.mov(dataReg, adr);
	auto p1 = x86::ptr(dataReg, i1, isDouble ? 3 : 2).cloneResized(isDouble ? 8 : 4);
	auto p2 = x86::ptr(dataReg, i2, isDouble ? 3 : 2).cloneResized(isDouble ? 8 : 4);

	auto v1 = FP_REG_W(d->target);

	X86Xmm d1;

	if (isDouble)
	{
		d1 = cc.newXmmSd(); cc.movsd(d1, p1);
		cc.movsd(v1, p2);
		cc.subsd(v1, d1);
		cc.mulsd(v1, idx);
		cc.addsd(v1, d1);
	}
	else
	{
		d1 = cc.newXmmSs(); cc.movss(d1, p1);
		cc.movss(v1, p2);
		cc.subss(v1, d1);
		cc.mulss(v1, idx);
		cc.addss(v1, d1);
	}

	return Result::ok();
}

#endif

}
}
