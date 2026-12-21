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

	struct Output
	{
		String code;
		docs::Node node;
		Array<hise::UriError> errors;
	};

	static Output compile(const Input& input, const docs::Catalogue& catalogue);
};
} // namespace dsl
} // namespace scriptnode
