#pragma once

namespace snex
{
namespace jit
{
struct ComplexType;
}

namespace cppgen
{
/** Emits C++ ABI checks for a finalised SNEX data struct.
 *  The caller must include the original C++ definition and the standard
 *  <cstddef> and <type_traits> headers before the generated code.
 */
class StaticAssertBuilder
{
public:
	explicit StaticAssertBuilder(const jit::ComplexType* type);

	juce::String createCode() const;

private:
	const jit::ComplexType* type;
};
}
}
