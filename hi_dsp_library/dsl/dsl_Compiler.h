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
		struct Symbol
		{
			String name, kind, factory;
			Range<int> declaration;
			std::vector<Range<int>> uses;
			metadata::Unit unit = metadata::Unit::None;
		};
		struct Cable
		{
			Range<int> arrow, endpoint, conversion;
			String source, target, origin, mode, warning, sourceRange, targetRange;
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

	struct Output
	{
		String code;
		metadata::Node node;
		Array<hise::UriError> errors, warnings;
		std::vector<Finding> findings;
		Model model;
	};

	/** Resolve a block of type declarations without instantiating or writing a DSP network. */
	static Output parameters(const Input& input);
	static Output compile(const Input& input, const metadata::Catalogue& catalogue);
	static Output analyse(const Input& input, const metadata::Catalogue& catalogue);

	/** Source-only context, available even when a graph block is unfinished or inactive. */
	struct Cursor
	{
		enum Kind { Outside, Suppressed, Directive, Expression, Factory, Property, Field, Value,
		            Member, UnitLiteral, Conversion, FormulaOutput } kind = Outside;
		bool statementStart = false, parameters = false, importing = false;
		int braceDepth = 0;
		Range<int> word;
		String owner, key;
	};

	static Cursor cursorAt(const String& source, int index);
};
} // namespace dsl
} // namespace scriptnode
