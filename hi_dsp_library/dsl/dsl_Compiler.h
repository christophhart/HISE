#pragma once

#include "dsl_Pass.h"

namespace scriptnode
{
namespace dsl
{
struct GraphAST;

/** One invocation per active graph block. The caller owns the per-translation-unit catalogue. */
struct Compiler
{
	using Definitions = std::map<String, metadata::Node>;
	struct Input
	{
		String source;
		String graphId;
		const Definitions* available = nullptr; // Borrowed for this call only.
		hise::UriLocation origin;
		Array<int> originalIndices;
		Range<int> blockDeclaration; // Original ID token, or the #lib marker for an implicit entry.
		String version;
		std::map<int, const Input*> origins; // Borrowed library offset segments during expansion only.

		bool enableCableProbes = false;
		bool compileCableTests = false; // Explicit authoring request, never inherited by imports.
		bool completion = false; // Recover lexical bindings even if a statement is unfinished.
		hise::UriLocation locationAt(int offset) const;
	};

	/** A library interface contains references to original symbols, never copies renamed by importers.
	    Keep one index per project snapshot. A release's document URI includes its version. */
	struct LibrarySymbol : public ReferenceCountedObject
	{
		using Ptr = ReferenceCountedObjectPtr<LibrarySymbol>;
		using Scope = std::map<String, Ptr>;

		String name, block, version, wrappedId, implementationOwner;
		hise::UriLocation location;
		Range<int> declaration;
		bool isNamespace = false;
		Scope members;

		// Documentation belongs to the public spelling, not the shared declaration identity.
		struct Route
		{
			String path, comment;
		};
		std::map<String, Route> routes;
		String comment;
	};

	struct LibraryScope
	{
		LibrarySymbol::Scope visible;
		std::map<String, hise::UriLocation> wrappedImports; // Available to the author, not automatically in scope.
		std::map<String, LibrarySymbol::Route> routes;
		std::map<String, LibrarySymbol::Scope> privateMembers; // Only on a direct same-family pin.
	};

	struct Bindings
	{
		Bindings();
		~Bindings();
		Bindings(Bindings&&) noexcept;
		Bindings& operator=(Bindings&&) noexcept;

		struct Use
		{
			String spelling;
			Range<int> range;
			LibrarySymbol::Ptr target;
		};

		// References are indexed by parser offset, before mapping macros to original ranges.
		Input definition;
		std::unique_ptr<GraphAST> syntax;
		std::map<int, LibrarySymbol::Ptr> references;
		// Local SNEX namespace declarations are not forwardable graph symbols.
		std::map<String, int> nativeExports;
		LibrarySymbol::Ptr publicInterface;
		LibrarySymbol::Scope locals;
		LibraryScope scope;
		std::vector<Use> uses;
		Array<hise::UriError> errors;
	};

	/** Bind an active library or consumer block against already indexed interfaces keyed by import
	    spelling (including an optional exact pin). Use ranges belong to input's original document.
	    Resolve factories against the caller's catalogue without specialization or network generation. */
	static Bindings bind(const Input& input, const LibrarySymbol::Scope& available,
	                     const metadata::Catalogue& catalogue, bool library);

	/** Resolve one direct import. Borrowed private locals are visible only on this edge. */
	struct Import
	{
		String name, pin;
		bool relative;
		hise::UriLocation location;
		Range<int> range;
	};

	struct Interface
	{
		LibrarySymbol::Ptr target;
		const LibrarySymbol::Scope* privateLocals = nullptr;
	};

	using Resolver = std::function<Interface(const Import&, Array<hise::UriError>&)>;

	/** Bind against dynamically resolved import edges, stopping before expansion. */
	static Bindings bindImports(const Input& input, const Resolver& resolve,
	                            const metadata::Catalogue& catalogue, bool library);

	/** A proposal describes the operation, never an edit to a possibly shared declaration. */
	struct Finding
	{
		enum Code { UnitMismatch, ConflictingUnits, RedundantNormalisation, MissingMidiParent,
		            CompilationRequired, CompilationForbidden } code;
		enum Action { NoAction, InsertConverter, WrapMidiChain, SetCompilation } action = NoAction;
		int offset = 0;
		String source, target, parameter, argument, message, suggestion;
		std::vector<std::pair<String, int>> trace;
		metadata::Unit expected = metadata::Unit::None, actual = metadata::Unit::None;
	};

	/** Immutable after analysis. All ranges refer to the original mixed-language document. */
	struct Model
	{
		String graphId;
		Definitions imports;
		std::map<String, String> wrappedSources; // Only project-local library implementations.
		std::map<String, std::vector<hise::UriLocation>> wrappedSourceLines;
		StringArray availableImports, instantiated;
		struct PublicParameter
		{
			String spelling, description;
		};
		struct Symbol
		{
			String name, kind, factory, description;
			Range<int> declaration, comment;
			std::shared_ptr<const hise::JavadocParser::Report> documentation;
			Range<int> formalScope;
			bool definedInstance = false;
			std::vector<PublicParameter> publicParameters;
			StringArray parameterIds; // Canonical public and formal names, including unplaced prototypes.
			std::vector<Range<int>> uses;
			metadata::Unit unit = metadata::Unit::None;
		};
		struct Cable
		{
			Range<int> arrow, endpoint, conversion;
			String source, target, origin, mode, warning, sourceRange, targetRange, parameterHelp;
			metadata::Unit input, expected, output;
			bool normalised, unscaled, raw, matching;
			double defaultValue;
		};
		Range<int> block;
		std::vector<Symbol> symbols;
		struct TestHelp
		{
			Range<int> range;
			String description, suiteName;
		};
		std::vector<TestHelp> testHelp;
		// Consumer ranges point to the original declarations, not the expanded graph's private names.
		std::vector<Bindings::Use> libraryUses;
		LibraryScope libraryScope;
		std::vector<Cable> cables;
		const Symbol* symbolAt(int index) const
		{
			for (const auto& symbol : symbols)
			{
				if (symbol.declaration.contains(index)) return &symbol;
				for (auto use : symbol.uses) if (use.contains(index)) return &symbol;
			}
			return nullptr;
		}
	};

	static Model authorModel(Bindings& bound);

	/** Definition and invocation ranges in the original document, independent of subsequent edits. */
	struct SourceMap
	{
		struct Binding
		{
			ValueTree target;
			Identifier property;
			Range<int> range;
			String literal;
			hise::UriLocation::Callstack definitionStack;
			var initial;
			String replacement;
			bool formulaBody = false;
		};

		struct Field
		{
			ValueTree target;
			Identifier property;
			String name, replacement;
			var initial;
		};

		struct Annotation
		{
			int offset = 0;
			bool bracket = false;
			StringArray nested;
			ValueTree node;
			std::vector<Field> fields;
		};

		struct Term
		{
			ValueTree node;
			Range<int> range;
			String text;
		};

		struct Chain
		{
			ValueTree nodes, offlinePrefix;
			std::vector<Term> terms;
			std::vector<int> order;
		};

		std::vector<Binding> bindings;
		std::vector<Annotation> annotations;
		std::vector<Chain> chains;
#if !HISE_NO_GUI_TOOLS
		void initialise(const String& source);
		bool record(const ValueTree& tree, const Identifier& property);
		bool recordOrder(const ValueTree& nodes);
		Result apply(CodeDocument& document);

	private:
		String compiled, previous;
#endif
	};

	struct CableProbe
	{
		String nodeId, label; // nodeId identifies the generated analyse.cable_probe.
		hise::UriLocation location;
		std::vector<double> expected;
		double tolerance = 0.001;
		String placementId; // Concrete graph ID of the closest named placement, otherwise the cable source.
	};

	struct CableTest
	{
		String suiteName; // Empty for cable runs, otherwise the root SNEX function name.
		String description;
		hise::UriLocation location;
		double sampleRate = 48000.0;
		std::vector<double> inputs;
		std::vector<CableProbe> probes;
		ValueTree network;
	};

	struct Output
	{
		std::vector<CableTest> cableTests;
		std::vector<CableProbe> probes;
		ValueTree network;
		SourceMap sourceMap;
		metadata::Node node;
		Array<hise::UriError> errors, warnings;
		std::vector<Finding> findings;
		Model model;
		int templateExpansions = 0;
	};

	using Blocks = std::map<std::pair<String, String>, Bindings>;

	/** Consume bound syntax once, retaining the original locations of imported declarations. */
	static Output expand(Input input, const metadata::Catalogue& catalogue, Bindings consumer,
	                     Blocks blocks, bool analyse);

	/** Resolve a block of type declarations without instantiating or writing a DSP network. */
	static Output parameters(const Input& input);
	/** Publish editable graph source only after the snapshot recompiles as a network. */
	static Result convert(const ValueTree& network, String& source);
	/** Build the network tree and source mappings, not executable SNEX. */
	static Output compile(const Input& input, const metadata::Catalogue& catalogue);
	/** Resolve semantic facts without writing a network. */
	static Output analyse(const Input& input, const metadata::Catalogue& catalogue);

	/** Source-only context, available even when a graph block is unfinished or inactive. */
	struct Cursor
	{
		enum Kind { Outside, Suppressed, Directive, Expression, Factory, Property, Field, Value,
		            Member, UnitLiteral, Conversion, FormulaOutput, Instance, PropertyClass, ConstantType } kind = Outside;
		bool statementStart = false, parameters = false, importing = false, angleInclude = false;
		int braceDepth = 0, blockStart = 0;
		bool library = false, pin = false, importPath = false;
		String blockId, version;
		StringArray qualifiers;
		Range<int> word;
		String owner, key;
	};

	static Cursor cursorAt(const String& source, int index);
};
} // namespace dsl
} // namespace scriptnode
