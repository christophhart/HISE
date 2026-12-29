#pragma once

namespace scriptnode::docs
{
using namespace juce;

/** Optional authoring layer. Neither node construction nor DSL validation requires help text. */
#if HISE_INCLUDE_SCRIPTNODE_DOCS
namespace javadoc
{
/** Qualified help also covers host factories that project to compositions rather than DSP records. */
const hise::javadoc::Resource& getResource();
}
#if USE_BACKEND
/** Short editor text only. An empty result leaves the host or project description intact. */
String shortHelp(const String& factoryPath, const String& parameter = {});
/** Cache per available factory, not per keystroke or preview instance. */
StringArray searchTags(const String& factoryPath);
#endif
Result describeFx(metadata::Node& node);
Result describeControl(metadata::Node& node);
Result describeEnvelope(metadata::Node& node);
String graphKeyword(const String& name);
String parameterDetails(const metadata::Parameter& parameter);
String markdown(const metadata::Node& node, const String& member = {});
#else
inline Result describeFx(metadata::Node&) { return Result::ok(); }
inline Result describeControl(metadata::Node&) { return Result::ok(); }
inline Result describeEnvelope(metadata::Node&) { return Result::ok(); }
inline String graphKeyword(const String&) { return {}; }
inline String markdown(const metadata::Node&, const String& = {}) { return {}; }
#endif
}
