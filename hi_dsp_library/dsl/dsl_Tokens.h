#pragma once

namespace scriptnode
{
namespace dsl
{

#define SCRIPTNODE_GRAPH_KEYWORDS(X) \
	X(using_, "using") X(define_, "define") X(template_, "template") X(export_, "export") X(import_, "import") X(const_, "const")
#define SCRIPTNODE_GRAPH_OPERATORS(X) X(rawCable, "|=>") X(dollar, "$") X(at, "@") \
	X(range, "..") X(cable, "=>") X(matchRange, "<=>") X(branch, "?") \
	X(mul, "*") X(divide, "/") X(mod, "%") X(not_, "!") X(and_, "&") X(xor_, "^") X(tilde, "~") \
	X(addAssign, "+=") X(subAssign, "-=") X(mulAssign, "*=") X(divAssign, "/=")

struct GraphToken : public hise::BaseToken
{
	static constexpr bool hasRangeOperator = true;
	inline static constexpr const char* constantTypes[] = { "value", "convert", "range", "expr", "operator" };
	HISE_TOKEN_VOCABULARY(SCRIPTNODE_GRAPH_KEYWORDS, SCRIPTNODE_GRAPH_OPERATORS)
};

#undef SCRIPTNODE_GRAPH_KEYWORDS
#undef SCRIPTNODE_GRAPH_OPERATORS

} // namespace dsl
} // namespace scriptnode
