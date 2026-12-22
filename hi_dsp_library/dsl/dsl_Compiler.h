#pragma once

#include "dsl_Pass.h"

namespace scriptnode
{
namespace dsl
{
/** One invocation per active graph block. The caller owns the per-translation-unit catalogue. */
struct Compiler
{
	struct Input
	{
		String source;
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
		metadata::Unit expected = metadata::Unit::None, actual = metadata::Unit::None;
	};

	struct Output
	{
		String code;
		metadata::Node node;
		Array<hise::UriError> errors, warnings;
		std::vector<Finding> findings;
	};

	static Output compile(const Input& input, const metadata::Catalogue& catalogue);
	static Output analyse(const Input& input, const metadata::Catalogue& catalogue);

	/** Source-only context, available even when a graph block is unfinished or inactive. */
	struct Cursor
	{
		enum Kind { Outside, Suppressed, Directive, Expression, Factory, Property, Field, Value } kind = Outside;
		bool statementStart = false;
		int braceDepth = 0;
		Range<int> word;
		String owner, key;
	};

	static Cursor cursorAt(const String& source, int index);
};
} // namespace dsl
} // namespace scriptnode
