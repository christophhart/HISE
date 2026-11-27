#pragma once

namespace snex {
namespace jit {

/** Scan a SNEX source snapshot for editor-visible scopes and typed definitions.
 *  This does not compile or execute the source. A new tree is returned for each call.
 */
hise::UriLocationTree::Ptr buildDiagnosticTree(const juce::String& source,
	const hise::UriLocation& baseLocation, int numChannels);

/** A definition found by the editor-only scope resolver. */
struct DiagnosticSymbol
{
	hise::UriLocationTree::Ptr node;
	TypeInfo type;
	juce::String name;
	juce::String detail;
	bool isFunction = false;
};

/** Resolve visible definitions for an expression ending in an optional partial name.
 *  Examples: "va", "other.va", "Other::va", "Namespace::Other::va".
 */
juce::Array<DiagnosticSymbol> resolveDiagnosticSymbols(const hise::UriLocationTree::Ptr& tree,
	const hise::UriLocation& cursor, const juce::String& expression);

} // namespace jit
} // namespace snex
