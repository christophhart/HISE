namespace compositions
{
namespace wrap = scriptnode::wrap;
namespace math = scriptnode::math;
using Types::PrepareSpecs;
using Types::ProcessData;

// Each descriptor binds one native type, its spelling in SNEX and a stable replay token.
struct Add
{
	using Node = math::add<1>;
	static constexpr auto id = "add";
	static float apply(float x, float parameter) { return x + parameter; }
};

struct Multiply
{
	using Node = math::mul<1>;
	static constexpr auto id = "mul";
	static float apply(float x, float parameter) { return x * parameter; }
};

struct Tanh
{
	using Node = math::tanh<1>;
	static constexpr auto id = "tanh";
	static float apply(float x, float parameter) { return std::tanh(x * parameter); }
};

struct Fix
{
	template <int C, class T> using Node = wrap::fix<C, T>;
	static constexpr auto id = "fix";
	static String type(int c, const String& child) { return "wrap::fix<" + String(c) + ", " + child + ">"; }
};

struct Frame
{
	template <int C, class T> using Node = wrap::frame<C, T>;
	static constexpr auto id = "frame";
	static String type(int c, const String& child) { return "wrap::frame<" + String(c) + ", " + child + ">"; }
};

struct Event
{
	template <int C, class T> using Node = wrap::event<T>;
	static constexpr auto id = "event";
	static String type(int, const String& child) { return "wrap::event<" + child + ">"; }
};

struct Fixed
{
	template <int C, class T> using Node = wrap::fix_block<8, T>;
	static constexpr auto id = "block8";
	static String type(int, const String& child) { return "wrap::fix_block<8, " + child + ">"; }
};

// Keep compilation and backend execution outside the template product. Only the native
// callback and the type spelling depend on the complete composition.
template <int C, class Node> static int process(ProcessData<C>& data, PrepareSpecs& ps, float value)
{
	Node node;
	node.prepare(ps);
	node.getObject().template get<0>().template setParameter<0>(0.25);
	node.getObject().template get<1>().template setParameter<0>((double)value);
	node.process(data);
	return ps.blockSize;
}

/** Setup: A biased signal followed by a wrapped math operation in a wrapped chain.
 *  Scenario: Change the operation parameter across short, exact and partial blocks.
 *  Expected: Both native and generated DSP match the independent pointwise expression.
 */
template <int C> static void check(SystemTests& suite, const String& id, const String& type,
                                  SystemTests::SourceTier tier, int (*native)(ProcessData<C>&, PrepareSpecs&, float),
                                  float (*apply)(float, float))
{
	String source;
	source << "#include <math>\n#include <wrap>\n#include <container>\n#include <parameter>\n\n"
	       << type.replace(">", "> ").trimEnd() << " node;\n\n"
	       << "int test(ProcessData<" << C << ">& data, PrepareSpecs& ps, float value)\n{\n"
	       << "\tnode.prepare(ps);\n"
	       << "\tnode.getObject().get<0>().setParameter<0>(0.25);\n"
	       << "\tnode.getObject().get<1>().setParameter<0>((double)value);\n"
	       << "\tnode.process(data);\n\treturn ps.blockSize;\n}\n";
	SystemTests::Coverage coverage;
	coverage.tier = tier;
	suite.runCases("compositions/" + id, coverage, C, {}, [&](const String& diagnostic, auto first, auto second, int n)
	{
		for (int length : { 5, 16, 19 })
		{
			float value = length == 5 ? 0.5f : (length == 16 ? 1.0f : -0.75f);
			float reference[C][19] = {};
			for (int instance = 0; instance <= n; ++instance)
			{
				float samples[C][19] = {};
				float* channels[C];
				auto input = [](int channel, int i) { return (channel == 0 ? 0.125f : -0.25f) * (i - 7); };
				for (int c = 0; c < C; ++c)
				{
					channels[c] = samples[c];
					for (int i = 0; i < length; ++i)
						samples[c][i] = input(c, i);
				}
				ProcessData<C> data(channels, length);
				HiseEvent note(HiseEvent::Type::NoteOn, 60, 100, 1);
				note.setTimeStamp(7);
				Types::dyn<HiseEvent> events(&note, 1);
				if (length > 7)
					data.setEventBuffer(events);
				PrepareSpecs ps { 48000.0, 19, C };
				auto result = instance == 0 ? native(data, ps, value)
				                            : (instance == 1 ? first : second).template call<int>(&data, &ps, value);
				suite.expect(result == 19 && ps.blockSize == 19 && note.getTimeStamp() == 7, diagnostic);
				for (int c = 0; c < C; ++c)
				{
					for (int i = 0; i < length; ++i)
					{
						const float expected = apply(input(c, i) + 0.25f, value);
						const float actual = samples[c][i];
						if (instance == 0)
							reference[c][i] = actual;
						if (std::abs(actual - expected) <= 1.0e-6f && std::abs(actual - reference[c][i]) <= 1.0e-6f)
							continue;
						String error;
						error << "<<< length=" << length << " channel=" << c << " sample=" << i << " value=" << value
						      << " input=" << input(c, i) << " expected=" << expected << " native=" << reference[c][i]
						      << " actual=" << actual << " instance=" << instance << "\n"
						      << diagnostic.fromFirstOccurrenceOf("<<< ", false, false);
						suite.expect(false, error);
						return;
					}
				}
			}
		}
	}, source);
}

using Leaves = std::tuple<Add, Multiply, Tanh>;
using Wrappers = std::tuple<Fix, Frame, Event, Fixed>;

template <size_t Index> static void compose(SystemTests& suite)
{
	constexpr auto numLeaves = std::tuple_size_v<Leaves>;
	constexpr auto numWrappers = std::tuple_size_v<Wrappers>;
	static_assert(numLeaves == 3 && numWrappers == 4, "Recheck pairwise coverage when extending the vocabulary");
	constexpr int C = 1 + Index % 2;
	constexpr auto leaf = Index / 2 % numLeaves;
	constexpr auto inner = Index / (2 * numLeaves) % numWrappers;
	constexpr auto outer = Index / (2 * numLeaves * numWrappers);
	using Leaf = std::tuple_element_t<leaf, Leaves>;
	using Inner = std::tuple_element_t<inner, Wrappers>;
	using Outer = std::tuple_element_t<outer, Wrappers>;
	// The 4x4 grid has consecutive sums in every row and column. Modulo three
	// and two yields all leaf/width pairs over the grid, one case per wrapper pair.
	constexpr auto sum = inner + outer;
	constexpr bool pairwise = leaf == sum % numLeaves && C == 1 + sum % 2;
	using Stage = typename Inner::template Node<C, typename Leaf::Node>;
	using Chain = scriptnode::container::chain<scriptnode::parameter::empty, wrap::fix<C, math::add<1>>, Stage>;
	using Root = typename Outer::template Node<C, Chain>;
	using Tier = SystemTests::SourceTier;
	String id = String(Outer::id) + "-" + Inner::id + "-" + Leaf::id + "-c" + String(C);
	const String stage = Inner::type(C, String("math::") + Leaf::id + "<1>");
	String chain;
	chain << "container::chain<parameter::empty, " << Fix::type(C, "math::add<1>") << ", " << stage << ">";
	const String root = Outer::type(C, chain);
	check<C>(suite, id, root, pairwise ? Tier::Standard : Tier::Exhaustive, process<C, Root>, Leaf::apply);

	// Opt-in deeper cases: an additional split around a stereo graph with an event-wrapped leaf.
	if constexpr (C == 2 && std::is_same_v<Inner, Event>)
		check<C>(suite, "deep-" + id, "wrap::fix_block<16, " + root + ">", Tier::Stress,
		         process<C, wrap::fix_block<16, Root>>, Leaf::apply);
}

template <size_t... I> static void enumerate(SystemTests& suite, std::index_sequence<I...>)
{
	(compose<I>(suite), ...);
}

void run(SystemTests& suite)
{
	constexpr auto count = std::tuple_size_v<Wrappers>;
	enumerate(suite, std::make_index_sequence<2 * std::tuple_size_v<Leaves> * count * count>{});
}
}
