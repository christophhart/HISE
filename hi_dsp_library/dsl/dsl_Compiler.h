#pragma once

#include "dsl_Pass.h"

namespace scriptnode
{
namespace dsl
{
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

		hise::UriLocation locationAt(int offset) const;
	};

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

	struct Output
	{
		ValueTree network;
		SourceMap sourceMap;
		metadata::Node node;
		Array<hise::UriError> errors, warnings;
		std::vector<Finding> findings;
		Model model;
	};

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
		bool statementStart = false, parameters = false, importing = false;
		int braceDepth = 0;
		Range<int> word;
		String owner, key;
	};

	static Cursor cursorAt(const String& source, int index);
};
} // namespace dsl
} // namespace scriptnode
