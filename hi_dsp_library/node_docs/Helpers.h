#pragma once
#if HISE_INCLUDE_SCRIPTNODE_DOCS
#include "../../hi_tools/hi_tools/JavadocBinding.h"
#endif

namespace scriptnode::metadata
{
using namespace juce;

/** A public specialization key. Omitted native defaults are distinct from explicit expansion defaults. */
struct ConfigurationArgument
{
	enum Kind { Integer, Number, Enum, Type };
	Identifier id;
	Kind kind = Integer;
	StringArray symbols;
	bool optional = false;
	var defaultValue;
	String help;
};

enum class ConfigurationLayer { TemplateParameter, Constructor, BeforePrepare, BeforeSetExternalData };

struct ArgumentBinding
{
	Identifier id;
	ConfigurationLayer layer = ConfigurationLayer::TemplateParameter;
	int index = -1;
	String setter;
	NamedValueSet translations;
};

/** Ordered specialization values for the emitter. The caller supplies the child type, never the author. */
struct BoundConfiguration
{
	struct Setter
	{
		ConfigurationLayer layer;
		String method;
		var value;
	};
	Array<var> templateArguments;
	std::vector<Setter> setters;
};

struct TargetBinding
{
	enum Access { Unknown, ForwardToChild, GetSelf };
	String type;
	int childIndex = -1;
	Access access = Unknown;
	std::vector<ArgumentBinding> arguments;

	Result bind(const NamedValueSet& values, const String& childType, BoundConfiguration& output) const;
};

struct ConfigurationSignature
{
	std::vector<ConfigurationArgument> arguments;
	TargetBinding cpp, snex;

	/** Resolve either positional (array) or named (object) input into public keys in signature order. */
	Result resolve(const var& input, NamedValueSet& values) const;
	Result validate(bool wrapper) const;
};

/** Exact editable values take precedence over unique whitespace-free DSL aliases. */
struct Choices
{
	static int index(const StringArray& names, const String& spelling);
	static String symbol(const StringArray& names, int index);
};

/** Semantic units, independent of slider formatting and cable scaling. */
enum class Unit
{
	None, Norm, Hz, Ms, Seconds, Samples, Db, Gain, Percent, Pitch, St, Cents, Midi, MidiNorm, Bpm, Pan, Tempo, Count
};

const StringArray& unitNames();
String unitName(Unit unit);
Unit parseUnit(const String& name);

struct Conversion
{
	String mode;
	Unit input, output;
};

struct Parameter
{
	parameter::pod info;
	StringArray names;
	bool unscaled = false;
	Unit unit = Unit::None;
	bool hasIndexedChoices() const;
};

struct Callback
{
	enum Id { Prepare, Reset, Process, ProcessFrame, HandleHiseEvent, HandleModulation, SetExternalData, Count };
	Id id;
	String name() const;
};

struct Documentation
{
	enum Kind { ParameterHelp, PropertyHelp, CallbackHelp, OutputHelp };
	struct Member
	{
		Kind kind;
		String id, text, details;
	};
	String summary, details, returns;
	StringArray related, tags;
	Array<hise::javadoc::Documentation::Admonition> notes;
	Array<hise::javadoc::Documentation::Example> examples;
	std::vector<Member> members;

	String get(Kind kind, const String& id) const;
	bool empty() const;
};

/** Owned structural data only. No live DSP instances or parameter callbacks. */
struct Node
{
	enum Kind { Leaf, Wrapper, Container };
	String factoryPath;
	Kind kind = Leaf;
	Documentation documentation;
#if HISE_INCLUDE_SCRIPTNODE_DOCS
	String fallbackSummary;
#endif
	ConfigurationSignature configuration;
	/** A nested XML Properties/Property entry. Choice indices pair XML names with native types. */
	struct Property
	{
		enum Kind { Plain, Integer, Choice };
		String id;
		Kind kind = Plain;
		var defaultValue;
		int minimum = 0, maximum = 0;
		StringArray choices, cppTypes;

		Result resolve(var& value) const;
		String cppTypeFor(const String& name) const;
		String nameForCppType(const String& type) const;
	};
	struct Oversampling
	{
		String dynamicFactory, xmlParameter;
		StringArray fixedFactories; // Index = native exponent - 1. Unity is dynamic only.
		bool enabled() const { return dynamicFactory.isNotEmpty(); }
		int exponent(int64 factor) const
		{
			for (int i = 0; i <= fixedFactories.size() && i < 31; ++i)
				if (factor == (1 << i)) return i;
			return -1;
		}
	} oversampling;
	StringArray unitGroup; // Ordered by inference priority, not wiring order.
	Unit outputUnit = Unit::None;
	bool forwardUnit = false;
	std::vector<Conversion> conversions;
	const Conversion* conversion(const String& mode) const;
	const Conversion* conversion(Unit input, Unit output) const;
	String outputCountProperty;
	bool hasSwitchOutputs() const { return outputCountProperty.isNotEmpty() || !outputNames.isEmpty(); }
	std::vector<Property> properties;
	std::vector<Parameter> parameters; // Dense order, retaining the original declared index in info.
	std::vector<Callback> callbacks;
	bool modulationOutput = false;
	StringArray outputNames; // Ordered switch slots, independent of input parameter IDs.
	bool needsModulationWrapper = false;
	bool illegalPoly = false;
	enum class Support { Unknown, No, Yes };
	Support controlNode = Support::Unknown, polyphonic = Support::Unknown;
	Support compilation = Support::Unknown; // Yes = required, No = forbidden, Unknown = unconstrained.
	bool needsMidiParent = false;
	Support normalizedOutput = Support::Unknown; // Independent of the input parameters' unscaled flags.
	Support outsideSignalPath = Support::Unknown, processesAudio = Support::Unknown, processesEvents = Support::Unknown;

	bool canAutoPlace() const
	{
		return controlNode == Support::Yes && outsideSignalPath == Support::Yes
		    && processesAudio == Support::No && processesEvents == Support::No;
	}

	bool hasCallback(Callback::Id id) const
	{
		for (auto c : callbacks) if (c.id == id) return true;
		return false;
	}
	// Local capacities by plural ExternalData name, not public network slot counts.
	std::map<String, int> externalSlots;
	enum Channels { Unknown = 0, Mono = 1, Stereo = 2, Dynamic = 4 };
	int snexChannels = Unknown;
	String snexInclude;
	String parameterPrefix;

	const Parameter* findParameter(const String& id) const;
	const Property* findProperty(const String& id) const;
	StringArray propertyIds() const;
	StringArray propertyValues(const String& id) const;
};

struct Factory
{
	String name;

	template <class T, bool hasDescription = true> Node node() const
	{
		Node n;
		n.factoryPath = name + "." + T::getStaticId().toString();
#if HISE_INCLUDE_SCRIPTNODE_DOCS
		if constexpr (hasDescription) n.fallbackSummary = T::getDescription();
#endif
		T instance;
		ParameterDataList list;
		instance.createParameters(list);
		for (const auto& p : list)
			n.parameters.push_back({ p.info, p.getParameterNames().toStringArray() });
		std::stable_sort(n.parameters.begin(), n.parameters.end(), [](const Parameter& a, const Parameter& b)
		{
			return a.info.index < b.info.index;
		});
		return n;
	}
};

/** Built explicitly on the authoring thread. Additional node publications belong to the caller's copy. */
struct Catalogue
{
	static Result createBuiltin(Catalogue& output);
	/** Register only this family for consumers that do not need the entire graph catalogue. */
	Result addFx();
	Result addControl();
	Result addEnvelope();
	Result add(Node node);
#if HISE_INCLUDE_SCRIPTNODE_DOCS
	Result add(Node node, const hise::javadoc::Resource& source);
	/** Check generated links after all families have registered, not while adding a single node. */
	Result validateJavadocLinks(const hise::javadoc::Resource& source) const;
#endif
	const Node* find(const String& path) const;
	const auto& entries() const { return nodes; }
	var toJSON() const;
	Result load(const var& data);

private:
	Result addValidated(Node node);
	std::map<String, Node> nodes;
};
}
