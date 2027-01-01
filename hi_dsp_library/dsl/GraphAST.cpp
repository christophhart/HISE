namespace scriptnode
{
namespace dsl
{

// Value-owned expressions: specializing a prototype must never modify another occurrence.
struct GraphAST
{
	using Trace = std::vector<std::pair<String, int>>;
	struct Definition
	{
		String name;
		int offset = 0, end = 0;
		std::map<String, int> formals;
	};
	std::vector<Definition> definitions;
	struct Comment
	{
		String raw;
		int offset = 0;
	};
	std::map<int, Comment> declarationComments;
	struct Name
	{
		String name, kind, factory;
		int offset;
		int placement = -1; // Bracketed @id property start, distinct from the name token.
		int end = -1; // Authored end for qualified names, including whitespace between tokens.
	};
	std::vector<Name> names;

	struct Row;
	struct Transform;
	struct Property
	{
		enum Kind { Literal, Symbol, Import, Positional, Collection };
		String key;
		var value;
		int offset = 0;
		Kind kind = Literal;
		bool inlineOverride = false;
		std::shared_ptr<std::vector<Row>> collection;
		std::vector<Property> fields;
		std::shared_ptr<Transform> rangeUse;
		Range<int> literalRange;
		bool formulaBody = false;
	};

	using Properties = std::vector<Property>;

	struct Constant
	{
		enum Kind { Value, Range, Operator, Formula, Convert, Anonymous };
		Kind kind = Anonymous;
		String content, scopePrefix;
		int offset = 0;
		StringArray formals;
		var literal;
		int declaredAt = 0;
		bool braced = false;
		metadata::Unit rangeUnit = metadata::Unit::None;
		Trace trace;
	};
	std::map<String, Constant> constants;

	struct Transform
	{
		Constant body;
		Array<var> arguments;
		std::map<int, String> formulas;
	};

	struct Invocation
	{
		Range<int> range;
		int insert = -1;
		bool bracket = false;
		bool dsp = false, presentation = false;
		StringArray directKeys;
	};
	struct Expression;
	struct Stage;
	using Outputs = std::vector<std::vector<Stage>>;

	struct Probe
	{
		std::vector<double> expected; // Empty for observations.
		double tolerance = 0.001;
		int offset = 0; // Question mark, distinct from Stage::offset for assertions.
		String label;
	};

	// The outer list preserves output slots, the inner list preserves ordered fan-out.
	struct Stage
	{
		String path, parameter, requiredNode;
		Invocation invocation;
		Trace trace;
		int arrow = -1, end = -1;
		int offset = 0;
		int scope = 0;
		bool reference = true;
		std::vector<metadata::Conversion> assertions;
		bool matchInput = false; // Incoming edge, preserved through placement and fan-out.
		int localIndex = -1;
		Properties properties;
		Outputs next;
		std::vector<Expression> arguments;
		std::shared_ptr<Transform> transform;
		std::shared_ptr<Probe> probe;
	};

	struct Row
	{
		enum Kind { Parameter, Connection, External };
		Kind kind = Parameter;
		String name;
		int offset = 0;
		int publicIndex = -1;
		int scope = 0;
		bool formalSource = false;
		Trace trace;
		bool matchRange = false;
		bool inheritDefault = false; // Snapshot emission: all matching targets supply this default.
		Properties properties;
		Outputs outputs;
		String unit;
		metadata::Unit nativeUnit = metadata::Unit::None;
		StringArray displayLabels;
		bool hasValue = false, unscaled = false;
		InvertableParameterRange range;
		double defaultValue = 0, value = 0;
	};

	struct Test
	{
		Row input;
		std::vector<double> values;
		double sampleRate = 48000.0;
		int offset = 0, end = 0;
		String description, suiteName;
	};
	std::vector<Test> tests;
	bool cableTestRoot = false;
	std::map<String, std::vector<double>> sweeps;

	struct Expression
	{
		// References are unresolved until validation. Concrete paths use catalogue spelling.
		String path;
		int offset = 0;
		Properties properties;
		std::vector<Expression> children, arguments;
		bool cableArgument = false;
		bool instanceReference = false;
		Trace trace;
		String id, logicalId, prototypeName, internalKey;
		bool explicitId = false;
		bool serialExpression = false;
		int scope = 0, innerScope = -1;
		Outputs outputs;
		StringArray automated;
		String xmlFactory;
		std::shared_ptr<Transform> transform;
		Invocation invocation;
		std::vector<Invocation> sites; // Definition first, outermost invocation last.
		String operatorTitle;
		bool inferScaling = false;
		bool typedFormula = false;
		metadata::Unit inputUnit = metadata::Unit::None, outputUnit = metadata::Unit::None;
		std::vector<Row> parameters, rows;

		Row* parameter(const String& name)
		{
			return const_cast<Row*>(static_cast<const Expression&>(*this).parameter(name));
		}

		const Row* parameter(const String& name) const
		{
			for (const auto& p : rows)
				if (p.kind == Row::Parameter && p.name == name) return &p;
			for (const auto& p : parameters)
				if (p.name == name) return &p;
			return nullptr;
		}

		String stem() const { return path.fromLastOccurrenceOf(".", false, false); }
		bool isContainer() const { return path.startsWith("container."); }
	};

	struct Scope
	{
		int parent = -1;
		String name, prototype;
		int caller = -1; // An argument occurrence owns its IDs but sees the caller's bindings.
	};

	struct Declaration
	{
		bool isInstance = false;
		int offset = 0;
		Expression expression;
		Properties properties;
		bool structured = false;
		StringArray formals;
		String originalName; // Imported declarations have an internal lookup key.
	};

	using PropertyBlocks = std::map<String, Properties>;
	PropertyBlocks classes, selectors;
	std::map<String, Declaration> declarations;
	String id;
	bool directExport = false;
	std::map<String, int> imports;
	int offset = 0;
	Properties properties;
	Expression graph;
	std::vector<Row> rows;

	static const Property* find(const Properties& list, const String& key)
	{
		for (const auto& p : list)
			if (p.key == key) return &p;
		return nullptr;
	}

	static void set(Properties& list, const Property& value)
	{
		for (auto& p : list)
		{
			if (p.key == value.key)
			{
				p = value;
				return;
			}
		}
		list.push_back(value);
	}
};

} // namespace dsl
} // namespace scriptnode
