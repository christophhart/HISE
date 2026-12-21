#pragma once

namespace scriptnode::docs
{
using namespace juce;

/** Optional authoring layer. Neither node construction nor DSL validation requires help text. */
#if HISE_INCLUDE_SCRIPTNODE_DOCS
void describe(metadata::Node& node);
String graphKeyword(const String& name);
String markdown(const metadata::Node& node, const String& member = {});
#else
inline void describe(metadata::Node&) {}
inline String graphKeyword(const String&) { return {}; }
inline String markdown(const metadata::Node&, const String& = {}) { return {}; }
#endif
}
