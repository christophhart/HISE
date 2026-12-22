#pragma once

namespace scriptnode::docs
{
using namespace juce;

/** Optional authoring layer. Neither node construction nor DSL validation requires help text. */
#if HISE_INCLUDE_SCRIPTNODE_DOCS
void describe(metadata::Node& node);
Result describeFx(metadata::Node& node);
Result describeControl(metadata::Node& node);
Result describeEnvelope(metadata::Node& node);
String graphKeyword(const String& name);
String parameterDetails(const metadata::Parameter& parameter);
String markdown(const metadata::Node& node, const String& member = {});
#else
inline void describe(metadata::Node&) {}
inline Result describeFx(metadata::Node&) { return Result::ok(); }
inline Result describeControl(metadata::Node&) { return Result::ok(); }
inline Result describeEnvelope(metadata::Node&) { return Result::ok(); }
inline String graphKeyword(const String&) { return {}; }
inline String markdown(const metadata::Node&, const String& = {}) { return {}; }
#endif
}
