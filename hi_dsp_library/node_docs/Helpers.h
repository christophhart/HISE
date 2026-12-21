#pragma once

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

struct Parameter
{
	parameter::pod info;
	StringArray names;
	bool unscaled = false;
	String description;
};

struct Callback
{
	enum Id { Prepare, Reset, Process, ProcessFrame, HandleHiseEvent, HandleModulation, SetExternalData, Count };
	Id id;
	String description;
};

/** Owned structural data only. No live DSP instances or parameter callbacks. */
struct Node
{
	enum Kind { Leaf, Wrapper, Container };
	String factoryPath;
	Kind kind = Leaf;
	String description;
	ConfigurationSignature configuration;
	std::vector<Parameter> parameters; // Dense order, retaining the original declared index in info.
	std::vector<Callback> callbacks;
	bool modulationOutput = false;
	StringArray outputNames; // Ordered switch slots, independent of input parameter IDs.
	bool needsModulationWrapper = false;
	bool illegalPoly = false;
	bool outsideSignalPath = false;
	// Local capacities by plural ExternalData name, not public network slot counts.
	std::map<String, int> externalSlots;
	enum Channels { Unknown = 0, Mono = 1, Stereo = 2, Dynamic = 4 };
	int snexChannels = Unknown;
	String parameterPrefix;

	const Parameter* findParameter(const String& id) const;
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
		if constexpr (HISE_INCLUDE_SCRIPTNODE_DOCS && hasDescription)
			n.description = T::getDescription();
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
	Result add(Node node);
	const Node* find(const String& path) const;
	const auto& entries() const { return nodes; }
	var toJSON() const;
	Result load(const var& data);

private:
	std::map<String, Node> nodes;
};
}
