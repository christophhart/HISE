#pragma once
#include "../node_api/nodes/WrapperDescriptors.h"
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
	bool requiredOnTarget = false; // A native default may be absent on another target.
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
	// Presence alone cannot distinguish a real handler from an SN_EMPTY_* stub.
	enum class Implementation { Unknown, Empty, Active };
	Implementation implementation = Implementation::Unknown;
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
/** Physical container contract. Ordinary factories supply at most one non-child specialization.
    No composition means dedicated handling, never an implicit serial chain. */
struct ContainerComposition
{
	enum Base { None, Serial, Split, Multi, Branch } base = None;
	String wrapper;
	enum Source { NoArgument, Constant, Property, Context } source = NoArgument;
	String argument;
	var value; // Constant or lookup key in the supplied properties / compilation context.
};

struct ContainerSpecialization
{
	ContainerComposition::Base base = ContainerComposition::None;
	String wrapper;
	NamedValueSet arguments;
	String factoryPath; // Preserve on import; leave empty to select the canonical factory.
};

struct Node
{
	enum Kind { Leaf, Wrapper, Container };
	ContainerComposition composition;
	String factoryPath;
	Kind kind = Leaf;
	/** Builtin template details, including native defaults not expanded by configuration.resolve(). */
	const WrapperDescriptor* wrapperDescriptor() const;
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
		/** Zero means invalid; exponent zero represents runtime unity. */
		int multiplier(double value) const
		{
			return value >= 0 && value <= fixedFactories.size() && value < 31 && value == (int)value
				? 1 << (int)value : 0;
		}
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
	// Factory selection is independent of SNEX template arguments and actual per-voice state.
	enum class VoicePolicy { Unknown, MonoFallback, Shared, Separate, Illegal };
	VoicePolicy voicePolicy = VoicePolicy::Unknown;
	int fixedChannels = 0; // Zero means no verified fixed-channel constraint.
	Support hasTail = Support::Unknown, suspendedOnSilence = Support::Unknown;
	Support cloneCable = Support::Unknown;
	// Generator facts, not permission to instantiate a node or bind a host resource.
	struct Native
	{
		using Target = hise::runtime_target::RuntimeTarget;
		Target fixedTarget = Target::Undefined;
		String modeNamespace;
		bool needsModConfig = false, voiceTemplateArgument = false, optionalSnex = false;
		bool routing = false, publicMod = false, ringBuffer = false, fixedParameters = false;
	} native;
	Support controlNode = Support::Unknown, polyphonic = Support::Unknown;
	Support compilation = Support::Unknown; // Yes = required, No = forbidden, Unknown = unconstrained.
	// Maintainer-reviewed SNEX exclusions only. Native C++ compilation is independent.
	enum class SnexExclusion { None, DebugTool, HostSignal, LegacyHost, ExternalDsp };
	SnexExclusion snexExclusion = SnexExclusion::None;
	// Intended library implementation only. Neither an availability flag nor a code generation rule.
	enum class SnexImplementation { Unassigned, StandardLibrary, Native, NativeWithParameters, Custom };
	SnexImplementation snexImplementation = SnexImplementation::Unassigned;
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

	/** Check a concrete native binding without retaining its callbacks or relying on vector order. */
	Result validateNativeSetters(const NativeNodeInfo& info) const;
	/** Compare declared modulation slots to the actual post-sort map, without performing any swaps. */
	Result validateModulationRemap(const modulation::ParameterProperties& declared,
	                               const modulation::ParameterProperties& dense) const;
	const Parameter* findParameter(const String& id) const;
	const Property* findProperty(const String& id) const;
	StringArray propertyIds() const;
	StringArray propertyValues(const String& id) const;
};

/** Inspect only the wrapper layers that preserve the public parameter declaration. */
namespace extraction
{
	template <class T> struct Registration
	{
		using Leaf = T;
		static constexpr int channels = 0;
		static constexpr bool illegal = false;
		static void addSlots(Node&) {}
	};

	// Only a plain external binding proves one local slot. Its public index is irrelevant here.
	template <class T, int Index, snex::ExternalData::DataType Type>
	struct Registration<wrap::data<T, data::pimpl::plain<Index, Type>>> : Registration<T>
	{
		static void addSlots(Node& n)
		{
			Registration<T>::addSlots(n);
			n.externalSlots[snex::ExternalData::getDataTypeName(Type, true)] = 1;
		}
	};

	template <int C, class T> struct Registration<wrap::fix<C, T>> : Registration<T>
	{
		static_assert(C > 0);
		static constexpr int channels = C;
	};

	template <class T> struct Registration<wrap::illegal_poly<T>> : Registration<T>
	{
		static constexpr bool illegal = true;
	};

	template <class P> std::true_type parameterBase(const control::pimpl::parameter_node_base<P>*);
	std::false_type parameterBase(...);

	/** Resolve constructor-only input IDs after the parameter list exists, including for snapshots. */
	void describeScaling(Node& n);

	// These constructor facts have no public getter. Match the exact family, never its bare ID.
	template <class T> void describe(Node&, const T*) {}

	template <int NV, class P> void describe(Node& n, const control::input_toggle<NV, P>*)
	{
		for (auto& c : n.callbacks)
			if (c.id == Callback::Prepare) c.implementation = Callback::Implementation::Active;
	}

	template <class P> void describe(Node& n, const control::xy<P>*)
	{
		n.modulationOutput = true;
		n.outputNames = StringArray{ "X", "Y" };
	}

	inline void dynamicOutputs(Node& n)
	{
		// The dynamic list editor permits zero slots. A disconnected list is still a switch.
		n.modulationOutput = true;
		n.outputCountProperty = "NumParameters";
		n.properties.push_back({ n.outputCountProperty, Node::Property::Integer, 0, 0, 8 });
	}

	template <int NV, class P> void describe(Node& n, const control::branch_cable<NV, P>*) { dynamicOutputs(n); }
	template <class P> void describe(Node& n, const control::sliderbank<P>*) { dynamicOutputs(n); }

	template <class P, class L> void describe(Node& n, const control::clone_cable<P, L>*)
	{
		// The legacy constructor always flags events; the handler actually depends on its logic.
		constexpr bool events = control::clone_cable<P, L>::isProcessingHiseEvent();
		n.processesEvents = events ? Node::Support::Yes : Node::Support::No;
		n.callbacks.push_back({ Callback::HandleHiseEvent, events ? Callback::Implementation::Active
		                                                         : Callback::Implementation::Empty });
	}

	template <int NV> void describe(Node& n, const dynamics::envelope_follower<NV>*)
	{
		n.processesEvents = Node::Support::No;
		n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Empty });
	}
}

struct Factory
{
	String name;

	/** Seed a reviewed native declaration, including host-only types that cannot be constructed here. */
	static Node declaration(const String& factoryPath);

	/** Pass the factory pair explicitly. Only the reviewed mono leaf is constructed. */
	template <class Mono, class Poly = void> Node registeredNode() const
	{
		using M = extraction::Registration<Mono>;
		using P = extraction::Registration<Poly>;
		using V = Node::VoicePolicy;
		static_assert(!M::illegal);
		static_assert(std::is_void_v<Poly> || P::illegal || M::channels == P::channels);
		auto n = node<typename M::Leaf>();
		M::addSlots(n);
		n.fixedChannels = M::channels;
		n.illegalPoly = P::illegal;
		n.voicePolicy = P::illegal ? V::Illegal : std::is_void_v<Poly> ? V::MonoFallback
		              : std::is_same_v<Mono, Poly> ? V::Shared : V::Separate;
		return n;
	}

	template <class T, bool hasDescription = true> Node node() const
	{
		auto n = declaration(name + "." + T::getStaticId().toString());
#if HISE_INCLUDE_SCRIPTNODE_DOCS
		if constexpr (hasDescription && prototypes::check::getDescription<T>::value)
			n.fallbackSummary = T::getDescription();
#endif
		T instance;
		using S = Node::Support;
		if constexpr (prototypes::check::hasTail<T>::value)
			n.hasTail = instance.hasTail() ? S::Yes : S::No;
		if constexpr (prototypes::check::isSuspendedOnSilence<T>::value)
			n.suspendedOnSilence = instance.isSuspendedOnSilence() ? S::Yes : S::No;
		if constexpr (decltype(extraction::parameterBase(&instance))::value)
			n.controlNode = S::Yes;
		using Offline = control::pimpl::no_processing;
		if constexpr (std::is_base_of_v<Offline, T>)
		{
			n.outsideSignalPath = S::Yes;
			if constexpr (prototypes::check::prepare<T>::value)
			{
				// An override is not proof of useful work. Only the inherited stub is known empty.
				if constexpr (std::is_same_v<decltype(&T::prepare), decltype(&Offline::prepare)>)
					n.callbacks.push_back({ Callback::Prepare, Callback::Implementation::Empty });
				else
					n.callbacks.push_back({ Callback::Prepare });
			}
		}
		ParameterDataList list;
		instance.createParameters(list);
		for (const auto& p : list)
			n.parameters.push_back({ p.info, p.getParameterNames().toStringArray() });
		std::stable_sort(n.parameters.begin(), n.parameters.end(), [](const Parameter& a, const Parameter& b)
		{
			return a.info.index < b.info.index;
		});
		extraction::describe(n, &instance);
		extraction::describeScaling(n);
		return n;
	}
};

/** Built explicitly on the authoring thread. Additional node publications belong to the caller's copy. */
/** Pass by value to children. Explicit suppression wins even in a polyphonic network. */
struct MidiContext
{
	bool enabled = false, suppressed = false;
	bool active() const { return enabled && !suppressed; }
	MidiContext entering(const Node& record) const;
};

struct Catalogue
{
	static Result createBuiltin(Catalogue& output);
	/** Register only this family for consumers that do not need the entire graph catalogue. */
	Result addFx();
	Result addMath();
	Result addProcessors();
	Result addSources();
	Result addControl();
	Result assignSnexImplementations();
	Result addEnvelope();
	Result add(Node node);
#if HISE_INCLUDE_SCRIPTNODE_DOCS
	Result add(Node node, const hise::javadoc::Resource& source);
	/** Check generated links after all families have registered, not while adding a single node. */
	Result validateJavadocLinks(const hise::javadoc::Resource& source) const;
#endif
	const Node* find(const String& path) const;
	Result resolveContainer(const String& factory, const NamedValueSet& properties, const NamedValueSet& context,
	                        ContainerSpecialization& output) const;
	Result resolveContainerFactory(const ContainerSpecialization& input, String& output) const;
	/** Authorable short names, grouped by specialization family. Never infer availability from SNEX. */
	StringArray getGraphWrappers() const;
	/** Resolve an authorable name, not merely a registered target. */
	const Node* findGraphWrapper(const String& spelling) const;
	Result validateGraphName(const String& spelling) const;
	/** Resolve property choices and check the physical composition's additional constraints. */
	Result resolveGraphProperty(const Node& record, const Node::Property& property, var& value) const;
	/** Preferred spelling for emission, and positional key and choices for authoring. */
	String getGraphName(const Node& record) const;
	String getGraphArgumentName(const Node& record) const;
	StringArray getGraphArgumentValues(const Node& record, const String& key) const;
	/** True only when children form a serial signal path (including wrapped chains). */
	bool isSerial(const String& path) const;
	bool isContainer(const String& path) const;
	bool isOffline(const String& path) const;
	/** Physical dynamic mode is independent of whether the XML stores a current parameter value. */
	bool isDynamicOversampling(const String& factory) const;
	/** Translate a logical integer specialization to its dedicated physical factory and back.
	    Dynamic oversampling uses template factor zero, not the current runtime multiplier. */
	Result resolveGraphFactory(const Node& record, const var& argument, String& factory) const;
	const Node* getGraphProjection(const Node& physical, var& argument) const;
	const auto& entries() const { return nodes; }
	var toJSON() const;
	Result load(const var& data);

private:
	Result validateCompositions() const;
	Result addValidated(Node node);
	std::map<String, Node> nodes;
};
}
