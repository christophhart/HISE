/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex {
namespace Types {
using namespace juce;
using namespace scriptnode;

struct LibraryNodeBase
{
	static void install(StructType* st, FunctionData f, void* pointer)
	{
		f.id = st->id.getChildId(f.id.getIdentifier());
		st->addJitCompiledMemberFunction(f);
		st->injectMemberFunctionPointer(f, pointer);
	}

	// Resolve the declared parameter index at compile time. The resulting call uses the same
	// native binding as an explicit named setter, including its existing MIR label.
	static void addIndexedSetter(StructType* st, const NativeNodeInfo* info)
	{
		FunctionData setter;
		setter.id = st->id.getChildId("setParameter");
		setter.returnType = TypeInfo(Types::ID::Void);
		setter.addArgs("value", TypeInfo(Types::ID::Double));
		setter.templateParameters.add(TemplateParameter(setter.id.getChildId("P"), 0, false));
		setter.inliner = Inliner::createHighLevelInliner(setter.id, [st, info](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();
			if (d->templateParameters.size() != 1 || !d->templateParameters[0].constantDefined)
				return Result::fail("Expected a constant parameter index");

			const int index = d->templateParameters[0].constant;
			const NativeNodeInfo::Parameter* target = nullptr;
			for (const auto& parameter : info->parameters)
			{
				if (index < 0 || parameter.index != index) continue;
				if (target != nullptr) return Result::fail("Ambiguous parameter index " + String(index));
				target = &parameter;
			}

			for (const auto& parameter : info->harnessParameters)
				if (parameter.index == index) target = &parameter;

			if (target == nullptr) return Result::fail("Invalid parameter index " + String(index));
			auto id = st->id.getChildId("set" + target->name);
			auto call = new Operations::FunctionCall(d->location, nullptr, { id, TypeInfo(Types::ID::Void) }, {});
			call->setObjectExpression(d->object);
			call->addArgument(d->args[0]);
			d->target = call;
			return Result::ok();
		});
		st->addJitCompiledMemberFunction(setter);
	}

	// This config flag defines which channel data types will be constructed
	enum class ChannelConfig
	{
		Mono       = 0x01, // ProcessData<1>
		Stereo     = 0x02, // ProcessData<2>
		StereoMono = 0x03, // ProcessData<1> && ProcessData<2>
		Dynamic    = 0x04, // only ProcessDataDyn 
		All        = 0x07  // ProcessData<1> && ProcessData<2> && ProcessDataDyn
	};

	template <typename MonoType, typename PolyType, ChannelConfig CC=ChannelConfig::StereoMono>
	static void registerPolyNodeTemplate(Compiler* compiler, const String& fullFactoryPath, int channels);
};

#define SN_REGISTER_POLY_LIBRARY_NODE(templateClass) LibraryNodeBase::registerPolyNodeTemplate<templateClass<1>, templateClass<NUM_POLYPHONIC_VOICES>>(&c, #templateClass, numChannels);
#define SN_REGISTER_MONO_LIBRARY_NODE(monoClass) LibraryNode<monoClass>(c, numChannels, NamespacedIdentifier::fromString(#monoClass).getParent().id);

#define SN_REGISTER_POLY_NODE_CHANNEL(templateClass, NC) LibraryNodeBase::registerPolyNodeTemplate<templateClass<1>, templateClass<NUM_POLYPHONIC_VOICES>, NC>(&c, #templateClass, numChannels);
#define SN_REGISTER_MONO_NODE_CHANNEL(monoClass, NC) LibraryNode<monoClass, NC>(c, numChannels, NamespacedIdentifier::fromString(#monoClass).getParent().id);




template <class Node, LibraryNodeBase::ChannelConfig CC=LibraryNodeBase::ChannelConfig::StereoMono> struct LibraryNode: public LibraryNodeBase
{
	using T = Node;

	LibraryNode(Compiler& c_, int numChannels_, const Identifier& factoryId_,
		const TemplateParameter::List& typeParameters_ = {}) :
		c(c_),
		numChannels(numChannels_),
		factoryId(NamespacedIdentifier(factoryId_)),
		typeParameters(typeParameters_)
	{
		auto nodeId = factoryId.toString() + "::" + T::getStaticId().toString();
		if (!typeParameters.isEmpty())
			nodeId << "<" << typeParameters[0].constant << ">";
		nodeInfo = scriptnode::NativeNodeFunctionMap::getNodeInfo(nodeId);
		jassert(nodeInfo != nullptr);

		createStructType();
		addParameterCallbacks();
#if SNEX_HAS_NODE_DOCUMENTATION
		if (nodeId == "fx::reverb")
			if (auto help = snex::docs::nodes::reverb(snex::docs::DocumentationContext::Autocomplete))
				st->setApiMetadata(help);
#endif
		addConstructorAndDestructor();
	}

	~LibraryNode()
	{
		if (typeParameters.isEmpty())
		{
			setSizeFromObject();
			c.registerExternalComplexType(st);
		}
	}

	ComplexType::Ptr createTemplateType()
	{
		jassert(!typeParameters.isEmpty());
		setSizeFromObject();
		st->setCompiler(c);
		st->finaliseExternalDefinition();
		return st;
	}

private:

	void setSizeFromObject()
	{
		st->setSizeFromObjectSize(nodeInfo->size);
		st->finaliseAlignment();

		auto actualSize = nodeInfo->size;
		auto expectedSize = st->getRequiredByteSize();

		jassertEqual(expectedSize, actualSize);
	}

	void addMethod(ScriptnodeCallbacks::ID cb, const char* nativeSuffix,
		int numChannelsToUse=-1, bool useDefaultChannels=true)
	{
		auto functionPtr = nodeInfo->findFunction(nativeSuffix);
		jassert(functionPtr != nullptr);
		auto nc = useDefaultChannels ? numChannels : numChannelsToUse;

		install(st, ScriptnodeCallbacks::getPrototype(&c, cb, nc), functionPtr);

	}

	void createStructType()
	{
		auto id = factoryId.getChildId(T::getStaticId());
		st = new StructType(id, typeParameters);

		st->setInternalProperty(WrapIds::IsNode, 1);
		// Non-templated nodes also need complex argument suffixes for MIR overloads.
		st->setInternalProperty("UseMirLabels", true);
		st->setInternalProperty(WrapIds::GetSelfAsObject, true);
		st->setInternalProperty(WrapIds::NumChannels, numChannels);
		st->setInternalProperty(WrapIds::IsObjectWrapper, 0);

		addMethod(ScriptnodeCallbacks::PrepareFunction, "prepare_vp_PrepareSpecs");
		addMethod(ScriptnodeCallbacks::HandleEventFunction, "handleHiseEvent_vp_HiseEvent");
		addMethod(ScriptnodeCallbacks::ResetFunction, "reset_v");

		if constexpr (scriptnode::prototypes::check::setExternalData<Node>::value)
			addMethod(ScriptnodeCallbacks::SetExternalDataFunction, "setExternalData_vp_ExternalData_i");

		if constexpr (scriptnode::prototypes::check::connectToRuntimeTarget<Node>::value)
			addMethod(ScriptnodeCallbacks::ConnectToRuntimeTarget, "connectToRuntimeTarget_vip_runtime_target_connection");

		if constexpr (scriptnode::prototypes::check::handleModulation<Node>::value)
			addMethod(ScriptnodeCallbacks::HandleModulation, "handleModulation_id");

		if constexpr ((int)CC & (int)ChannelConfig::Mono)
		{
			addMethod(ScriptnodeCallbacks::ProcessFunction, "process_vp_ProcessData_1_", 1, false);
			addMethod(ScriptnodeCallbacks::ProcessFrameFunction, "processFrame_vp_span_float_1_", 1, false);
		}
		if constexpr ((int)CC & (int)ChannelConfig::Stereo)
		{
			addMethod(ScriptnodeCallbacks::ProcessFunction, "process_vp_ProcessData_2_", 2, false);
			addMethod(ScriptnodeCallbacks::ProcessFrameFunction, "processFrame_vp_span_float_2_", 2, false);
		}
		if constexpr ((int)CC & (int)ChannelConfig::Dynamic)
		{
			addMethod(ScriptnodeCallbacks::ProcessFunction, "process_vp_ProcessDataDyn", -1, false);
			addMethod(ScriptnodeCallbacks::ProcessFrameFunction, "processFrame_vp_dyn_float_", -1, false);
		}
	}

	void addParameterCallbacks()
	{
		if (!nodeInfo->parameters.empty()) addIndexedSetter(st, nodeInfo);

		auto addSetter = [&](const NativeNodeInfo::Parameter& parameter)
		{
			FunctionData f;
			f.id = st->id.getChildId("set" + parameter.name);
			f.returnType = TypeInfo(Types::ID::Void);
			f.addArgs("value", TypeInfo(Types::ID::Double));
			f.document(String("Sets the node parameter `") + parameter.name + "`.",
				{ { "value", "New parameter value in the node's native range" } });
			st->addJitCompiledMemberFunction(f);
			st->injectMemberFunctionPointer(f, parameter.function);
		};
		for (const auto& parameter : nodeInfo->parameters) addSetter(parameter);
		for (const auto& parameter : nodeInfo->harnessParameters) addSetter(parameter);
	}

	void addConstructorAndDestructor()
	{
		{
			FunctionData constructor;
			constructor.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, jit::FunctionClass::Constructor));
			constructor.returnType = TypeInfo(Types::ID::Void);

			st->addJitCompiledMemberFunction(constructor);
			auto function = nodeInfo->findFunction(T::getStaticId().toString() + "_v");
			jassert(function != nullptr);
			st->injectMemberFunctionPointer(constructor, function);
		}

		{
			FunctionData destructor;
			destructor.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, jit::FunctionClass::Destructor));
			destructor.returnType = TypeInfo(Types::ID::Void);

			st->addJitCompiledMemberFunction(destructor);
			auto function = nodeInfo->findFunction("_dest" + T::getStaticId().toString() + "_v");
			jassert(function != nullptr);
			st->injectMemberFunctionPointer(destructor, function);
		}
	}

	const scriptnode::NativeNodeInfo* nodeInfo = nullptr;
	StructType* st;

	Compiler& c;
	int numChannels;
	NamespacedIdentifier factoryId;
	TemplateParameter::List typeParameters;
};

template <typename T> struct LibraryVoiceTraits
{
	static constexpr int count = T::NumVoices;
	static constexpr bool poly = T::isPolyphonic();
};

// The follower stores PolyData<AttackRelease, NV> but has no static voice accessors.
template <int NV> struct LibraryVoiceTraits<dynamics::envelope_follower<NV>>
{
	static constexpr int count = NV;
	static constexpr bool poly = NV > 1;
};

// selector uses PolyData for its channel index and a non-static isPolyphonic().
template <int NV> struct LibraryVoiceTraits<routing::selector<NV>>
{
	static constexpr int count = NV;
	static constexpr bool poly = NV > 1;
};

template <typename MonoType, typename PolyType, LibraryNodeBase::ChannelConfig CC>
void LibraryNodeBase::registerPolyNodeTemplate(Compiler* compiler, const String& fullFactoryPath, int channels)
{
	static constexpr int NumPolyVoices = LibraryVoiceTraits<PolyType>::count;

	static constexpr bool MIM = !LibraryVoiceTraits<MonoType>::poly;
	static constexpr bool PIP = LibraryVoiceTraits<PolyType>::poly;

	static_assert(std::is_same<MonoType, PolyType>() || (MIM && PIP),
		"MonoType & PolyType must be monophonic / polyphonic");
	static_assert(std::is_same<MonoType, PolyType>() || (NumPolyVoices == NUM_POLYPHONIC_VOICES),
		"NumVoices must be NUM_POLYPHONIC_VOICES");

	auto factoryPath = NamespacedIdentifier::fromString(fullFactoryPath);

	TemplateObject nodeTemplate({ factoryPath, {} });
	nodeTemplate.argList.add(TemplateParameter(factoryPath.getChildId("NV"), 0, false));
	nodeTemplate.makeClassType = [compiler, channels, factoryPath](const TemplateObject::ConstructData& d)
	{
		ComplexType::Ptr p;
		if (!d.expectTemplateParameterAmount(1) || !d.expectIsNumber(0))
			return p;

		TemplateParameter::List parameters(d.tp);
		parameters.getReference(0).argumentId = factoryPath.getChildId("NV");

		if (d.tp[0].constant == 1)
		{
			LibraryNode<MonoType, CC> node(*compiler, channels, factoryPath.getParent().id, parameters);
			return node.createTemplateType();
		}

		if (d.tp[0].constant == NUM_POLYPHONIC_VOICES)
		{
			LibraryNode<PolyType, CC> node(*compiler, channels, factoryPath.getParent().id, parameters);
			return node.createTemplateType();
		}

		String error;

		error << "Unsupported " << factoryPath.toString() << " voice count: ";
		error << String(d.tp[0].constant);
		error << "Use `1` or NUM_POLYPHONIC_VOICES (" << String(NUM_POLYPHONIC_VOICES) << ")";

		*d.r = Result::fail(error);
		return p;
	};

	compiler->addTemplateClass(nodeTemplate);

	// Both native implementations must exist before the MIR external function map is captured.
	auto monoGain = compiler->getComplexType(factoryPath, { TemplateParameter(1) }, true);
	auto polyGain = compiler->getComplexType(factoryPath, { TemplateParameter(NUM_POLYPHONIC_VOICES) }, true);
	jassert(monoGain != nullptr && polyGain != nullptr);
}

struct ProjectLibraryBuilder : LibraryNodeBase
{
	using Provider = std::shared_ptr<ProjectNodeProvider>;
	using CB = ScriptnodeCallbacks;

	// External StructType storage uses 16-byte alignment. Include tail padding in the native
	// size so range iteration uses the same stride as SpanType placement and indexing.
	struct alignas(16) Instance
	{
		Provider provider;
		OpaqueNode node;

		~Instance()
		{
			if (provider)
				provider->destroy(node);
		}

		static OpaqueNode& get(void* storage) { return static_cast<Instance*>(storage)->node; }

		template <int N> static void process(void* storage, ProcessData<N>& data)
		{
			ProcessDataDyn view(data.getRawDataPointers(), data.getNumSamples(), N);
			view.copyNonAudioDataFrom(data);
			get(storage).process(view);
		}

		template <int N> static void processFrame(void* storage, span<float, N>& frame)
		{
			get(storage).processFrame(frame);
		}

		static void prepare(void* storage, PrepareSpecs* ps)
		{
			auto& node = get(storage);
			if (!node.ownsSnexNode()) return node.prepare(*ps);
			// An enclosing node may call frames from a block or pass a one-sample block. The
			// registered overloads constrain dispatch; block size alone does not identify it.
			auto& child = node.as<SnexCallableObjectNode>();
			const auto block = child.getBlockChannels();
			const auto frame = child.getFrameChannels();
			const bool useBlock = block != 0 && StaticNodeProperties::isChannelMatch(ps->numChannels, block);
			child.prepareForModes(*ps, useBlock || (block != 0 && frame == 0), !useBlock && frame != 0);
		}

		static void setValue(void* storage, int index, double value)
		{
			if (auto parameter = get(storage).getParameter(index))
				parameter->callback(value);
		}
	};

	static void addSetters(StructType* st, const StringArray& names)
	{
		if (names.isEmpty()) return;

		// Lower both setter spellings to one native entry point, with no limit on parameter count.
		FunctionData native;
		native.id = NamespacedIdentifier("__projectSetValue");
		native.returnType = TypeInfo(Types::ID::Void);
		native.addArgs("index", TypeInfo(Types::ID::Integer));
		native.addArgs("value", TypeInfo(Types::ID::Double));
		install(st, native, (void*)Instance::setValue);
		auto target = st->id.getChildId(native.id.getIdentifier());
		StringArray added;
		for (int i = -1; i < names.size(); ++i)
		{
			if (i >= 0 && names[i].isEmpty()) continue;
			auto name = i < 0 ? String("setParameter") : "set" + Types::Helpers::getValidCppVariableName(names[i]);
			if (added.contains(name)) continue;
			added.add(name);
			FunctionData f;
			f.id = st->id.getChildId(name);
			f.returnType = TypeInfo(Types::ID::Void);
			f.addArgs("value", TypeInfo(Types::ID::Double));
			if (i < 0) f.templateParameters.add(TemplateParameter(f.id.getChildId("P"), 0, false));
			f.inliner = Inliner::createHighLevelInliner(f.id, [target, i, count = names.size()](InlineData* b)
			{
				auto d = b->toSyntaxTreeData();
				int index = i;
				if (index < 0)
				{
					if (d->templateParameters.size() != 1 || !d->templateParameters[0].constantDefined)
						return Result::fail("Expected a constant parameter index");
					index = d->templateParameters[0].constant;
					if (!isPositiveAndBelow(index, count))
						return Result::fail("Invalid parameter index " + String(index));
				}
				auto call = new Operations::FunctionCall(d->location, nullptr, { target, TypeInfo(Types::ID::Void) }, {});
				call->setObjectExpression(d->object);
				call->addArgument(new Operations::Immediate(d->location, VariableStorage(index)));
				call->addArgument(d->args[0]);
				d->target = call;
				return Result::ok();
			});
			st->addJitCompiledMemberFunction(f);
		}
	}

	static void addCallbacks(StructType* st, Compiler& c, int channels, ProjectNodeProvider::Channels modes)
	{
		for (auto symbol : { FunctionClass::Constructor, FunctionClass::Destructor })
		{
			FunctionData f;
			f.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, symbol));
			f.returnType = TypeInfo(Types::ID::Void);
			if (symbol == FunctionClass::Constructor)
				st->addJitCompiledMemberFunction(f); // Placement is bound to the type, not a callable native method.
			else
				install(st, f, (void*)prototypes::static_wrappers<Instance>::destruct);
		}
		auto add = [&](CB::ID id, void* pointer)
		{
			install(st, CB::getPrototype(&c, id, channels), pointer);
		};
		add(CB::PrepareFunction, (void*)Instance::prepare);
		add(CB::ResetFunction, (void*)+[](void* p) { Instance::get(p).reset(); });
		add(CB::HandleEventFunction, (void*)+[](void* p, HiseEvent* e) { Instance::get(p).handleHiseEvent(*e); });
		add(CB::SetExternalDataFunction, (void*)+[](void* p, const ExternalData* data, int index)
		{
			Instance::get(p).setExternalData(*data, index);
		});
		add(CB::HandleModulation, (void*)+[](void* p, double* v) { return (int)Instance::get(p).handleModulation(*v); });
		add(CB::ConnectToRuntimeTarget, (void*)+[](void* p, int connect, const runtime_target::connection* target)
		{
			Instance::get(p).connectToRuntimeTarget(connect != 0, *target);
		});
		auto audio = [&](CB::ID id, int count, void* pointer)
		{
			const auto mask = id == CB::ProcessFunction ? modes.block : modes.frame;
			const bool supported = count < 0 ? (mask & StaticNodeProperties::DynamicMask) != 0
			                                 : StaticNodeProperties::isChannelMatch(count, mask);
			if (mask != 0 && supported)
				install(st, CB::getPrototype(&c, id, count), pointer);
		};
		audio(CB::ProcessFunction, 1, (void*)Instance::process<1>);
		audio(CB::ProcessFunction, 2, (void*)Instance::process<2>);
		audio(CB::ProcessFrameFunction, 1, (void*)Instance::processFrame<1>);
		audio(CB::ProcessFrameFunction, 2, (void*)Instance::processFrame<2>);
		audio(CB::ProcessFunction, -1, (void*)+[](void* p, ProcessDataDyn& data) { Instance::get(p).process(data); });
		audio(CB::ProcessFrameFunction, -1, (void*)+[](void* p, dyn<float>& frame)
		{
			auto& node = Instance::get(p);
			if (node.ownsSnexNode()) return node.as<SnexCallableObjectNode>().processFrame(frame);
			switch (frame.size())
			{
				case 1: Instance::get(p).processFrame(OpaqueNode::MonoFrame::as(frame.begin())); break;
				case 2: Instance::get(p).processFrame(OpaqueNode::StereoFrame::as(frame.begin())); break;
				default: jassertfalse; break;
			}
		});
	}

	static void registerNode(Compiler* compiler, int channels, const Provider& provider, const String& id)
	{
		auto path = NamespacedIdentifier("project").getChildId(id);
		TemplateObject nodeTemplate({ path, {} });
		nodeTemplate.argList.add(TemplateParameter(path.getChildId("NV"), 0, false));
		nodeTemplate.makeClassType = [compiler, channels, provider, id, path](const TemplateObject::ConstructData& d)
			-> ComplexType::Ptr
		{
			if (!d.expectTemplateParameterAmount(1) || !d.expectIsNumber(0)) return nullptr;
			const int voices = d.tp[0].constant;
			if (voices != 1 && voices != NUM_POLYPHONIC_VOICES)
			{
				*d.r = Result::fail("Unsupported " + path.toString() + " voice count: " + String(voices));
				return nullptr;
			}
			TemplateParameter::List parameters(d.tp);
			parameters.getReference(0).argumentId = path.getChildId("NV");
			auto st = new StructType(path, parameters);
			st->setInternalProperty(WrapIds::IsNode, 1);
			st->setInternalProperty(WrapIds::GetSelfAsObject, true);
			st->setInternalProperty(WrapIds::NumChannels, channels);
			st->setInternalProperty(WrapIds::IsObjectWrapper, 0);
			st->bindOwnedStorage([provider, id, poly = voices != 1](void* storage)
			{
				// Arm provider teardown only after successful creation. Roll back even if create throws.
				auto destroy = [](Instance* p) { p->~Instance(); };
				std::unique_ptr<Instance, decltype(destroy)> instance(new (storage) Instance(), destroy);
				auto result = provider->create(id, poly, instance->node);
				if (result.wasOk())
				{
					instance->provider = provider;
					instance.release();
				}
				return result;
			});
			addCallbacks(st, *compiler, channels, provider->channels(id));
			addSetters(st, provider->parameters(id));
			st->setSizeFromObjectSize(sizeof(Instance));
			st->finaliseAlignment();
			st->setCompiler(*compiler);
			st->finaliseExternalDefinition();
			return st;
		};
		compiler->addTemplateClass(nodeTemplate);
		// Materialise both variants before the MIR external function map is captured.
		for (int voices : { 1, NUM_POLYPHONIC_VOICES })
			compiler->getComplexType(path, { TemplateParameter(voices) }, true);
	}
};

void registerProjectNodes(jit::Compiler& c, int numChannels, const std::shared_ptr<ProjectNodeProvider>& provider)
{
	if (provider)
		for (const auto& id : provider->ids())
			ProjectLibraryBuilder::registerNode(&c, numChannels, provider, id);
}

juce::Result MathNodeLibrary::registerTypes()
{
	SN_REGISTER_POLY_LIBRARY_NODE(math::mul);
	SN_REGISTER_POLY_LIBRARY_NODE(math::add);
	SN_REGISTER_POLY_LIBRARY_NODE(math::fill1);
	SN_REGISTER_POLY_LIBRARY_NODE(math::sin);
	SN_REGISTER_POLY_LIBRARY_NODE(math::pi);
	SN_REGISTER_POLY_LIBRARY_NODE(math::rect);
	SN_REGISTER_POLY_LIBRARY_NODE(math::sig2mod);
	SN_REGISTER_POLY_LIBRARY_NODE(math::mod2sig);
	SN_REGISTER_POLY_LIBRARY_NODE(math::mod_inv);
	SN_REGISTER_POLY_LIBRARY_NODE(math::inv);
	SN_REGISTER_POLY_LIBRARY_NODE(math::abs);
	SN_REGISTER_POLY_LIBRARY_NODE(math::clear);
	SN_REGISTER_POLY_LIBRARY_NODE(math::sub);
	SN_REGISTER_POLY_LIBRARY_NODE(math::div);
	SN_REGISTER_POLY_LIBRARY_NODE(math::tanh);
	SN_REGISTER_POLY_LIBRARY_NODE(math::fmod);
	SN_REGISTER_POLY_LIBRARY_NODE(math::clip);
	SN_REGISTER_POLY_LIBRARY_NODE(math::square);
	SN_REGISTER_POLY_LIBRARY_NODE(math::intensity);
	SN_REGISTER_POLY_LIBRARY_NODE(math::sqrt);
	SN_REGISTER_POLY_LIBRARY_NODE(math::pow);
	
	SN_REGISTER_MONO_LIBRARY_NODE(math::map);
	SN_REGISTER_MONO_LIBRARY_NODE(math::table);
	SN_REGISTER_MONO_LIBRARY_NODE(math::pack);

	return Result::ok();
}

juce::Result FilterNodeLibrary::registerTypes()
{
	SN_REGISTER_POLY_LIBRARY_NODE(filters::allpass);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::biquad);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::ladder);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::linkwitzriley);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::moog);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::one_pole);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::ring_mod);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::svf);
	SN_REGISTER_POLY_LIBRARY_NODE(filters::svf_eq);
	return Result::ok();
}

juce::Result DynamicsNodeLibrary::registerTypes()
{
	SN_REGISTER_MONO_LIBRARY_NODE(dynamics::comp);
	SN_REGISTER_POLY_LIBRARY_NODE(dynamics::envelope_follower);
	SN_REGISTER_MONO_LIBRARY_NODE(dynamics::gate);
	SN_REGISTER_MONO_LIBRARY_NODE(dynamics::limiter);
	SN_REGISTER_MONO_LIBRARY_NODE(dynamics::updown_comp);
	return Result::ok();
}

juce::Result JuceNodeLibrary::registerTypes()
{
	SN_REGISTER_MONO_LIBRARY_NODE(jdsp::jchorus);
	SN_REGISTER_MONO_LIBRARY_NODE(jdsp::jcompressor);
	SN_REGISTER_MONO_LIBRARY_NODE(jdsp::jlinkwitzriley);
	SN_REGISTER_POLY_LIBRARY_NODE(jdsp::jdelay);
	SN_REGISTER_POLY_LIBRARY_NODE(jdsp::jdelay_cubic);
	SN_REGISTER_POLY_LIBRARY_NODE(jdsp::jdelay_thiran);
	SN_REGISTER_POLY_NODE_CHANNEL(jdsp::jpanner, LibraryNodeBase::ChannelConfig::Stereo);
	return Result::ok();
}

juce::Result RoutingNodeLibrary::registerTypes()
{
	SN_REGISTER_POLY_LIBRARY_NODE(routing::selector);
	SN_REGISTER_MONO_NODE_CHANNEL(routing::ms_encode, LibraryNodeBase::ChannelConfig::Stereo);
	SN_REGISTER_MONO_NODE_CHANNEL(routing::ms_decode, LibraryNodeBase::ChannelConfig::Stereo);
	// Keep native object lifetime and import labels independent of both template arguments.
	// The SNEX wrapper owns the authored parameter and supplies its fixed hash as an immediate.
	using Native = scriptnode::NativeRuntimeCable;
	using CB = ScriptnodeCallbacks;
	auto binding = new StructType(NamespacedIdentifier("CableBinding"));
	binding->setBorrowedOpaque<Native::Call>();
	c.registerExternalComplexType(binding);
	auto endpoint = new StructType(NamespacedIdentifier("RuntimeCable"));
	endpoint->setInternalProperty("UseMirLabels", true);
	auto install = [endpoint](FunctionData f, void* pointer)
	{
		LibraryNodeBase::install(endpoint, f, pointer);
	};
	for (auto symbol : { FunctionClass::Constructor, FunctionClass::Destructor })
	{
		FunctionData f;
		f.id = endpoint->id.getChildId(FunctionClass::getSpecialSymbol(endpoint->id, symbol));
		f.returnType = TypeInfo(Types::ID::Void);
		install(f, symbol == FunctionClass::Constructor ? (void*)Native::construct : (void*)Native::destroy);
	}
	FunctionData bind;
	bind.id = NamespacedIdentifier("bind");
	bind.returnType = TypeInfo(Types::ID::Void);
	bind.addArgs("binding", TypeInfo(binding, true, true));
	install(bind, (void*)Native::bind);
	FunctionData value;
	value.id = NamespacedIdentifier("setValue");
	value.returnType = TypeInfo(Types::ID::Void);
	value.addArgs("value", TypeInfo(Types::ID::Double));
	install(value, (void*)Native::setValue);
	for (auto id : { CB::PrepareFunction, CB::ConnectToRuntimeTarget })
	{
		auto f = CB::getPrototype(&c, id, numChannels);
		f.addArgs("hash", TypeInfo(Types::ID::Integer));
		install(f, id == CB::PrepareFunction ? (void*)Native::prepare : (void*)Native::connect);
	}
	endpoint->setSizeFromObjectSize(sizeof(Native::Cable));
	c.registerExternalComplexType(endpoint);

	TemplateClassBuilder cable(c, getLibraryNamespace().getChildId("global_cable"));
	cable.addTypeTemplateParameter("Index");
	cable.addTypeTemplateParameter("Parameter");
	cable.setInitialiseStructFunction([endpoint, channels = numChannels](const auto& cd, StructType* st)
	{
		if (!cd.expectIsComplexType(0) || !cd.expectIsComplexType(1)) return;
		auto index = cd.tp[0].type.template getTypedIfComplexType<StructType>();
		if (index == nullptr || index->id.toString() != "runtime_target::fixed" ||
		    !ParameterBuilder::Helpers::isParameterClass(cd.tp[1].type))
		{
			*cd.r = Result::fail("Expected SN_RUNTIME_TARGET(hash) and a parameter class");
			return;
		}
		st->setInternalProperty(WrapIds::IsNode, 1);
		st->setInternalProperty(WrapIds::GetSelfAsObject, true);
		st->setInternalProperty(WrapIds::NumChannels, channels);
		st->setInternalProperty("CableHash", index->getTemplateInstanceParameters()[0].constant);
		st->addMember("endpoint", TypeInfo(endpoint));
		st->addMember("parameters", cd.tp[1].type);
	});
	cable.addFunction([](StructType* st)
	{
		FunctionData f;
		f.id = st->id.getChildId("getParameter");
		f.returnType = TypeInfo(st->getMemberComplexType("parameters"), false, true);
		f.inliner = Inliner::createHighLevelInliner(f.id, [st, type = f.returnType](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();
			d->target = new Operations::MemoryReference(d->location, d->object, type,
			                                            (int)st->getMemberOffset("parameters"));
			return Result::ok();
		});
		return f;
	});
	auto forward = [&cable, endpoint](FunctionData prototype, bool hash, bool noop)
	{
		cable.addFunction([=](StructType* st)
		{
			auto f = prototype;
			f.id = st->id.getChildId(f.id.getIdentifier());
			f.inliner = Inliner::createHighLevelInliner(f.id, [=](InlineData* b)
			{
				auto d = b->toSyntaxTreeData();
				if (noop)
				{
					d->target = new Operations::Noop(d->location);
					return Result::ok();
				}
				auto name = prototype.id.getIdentifier();
				if (name == Identifier("setParameter"))
				{
					if (d->templateParameters.size() != 1 || !d->templateParameters[0].constantDefined ||
					    d->templateParameters[0].constant != 0)
						return Result::fail("global_cable only has parameter 0 (Value)");
					name = "setValue";
				}
				auto id = endpoint->id.getChildId(name);
				auto call = new Operations::FunctionCall(d->location, nullptr, { id, TypeInfo(Types::ID::Void) }, {});
				auto offset = (int)st->getMemberOffset("endpoint");
				call->setObjectExpression(new Operations::MemoryReference(d->location, d->object,
				                                                        TypeInfo(endpoint, false, true), offset));
				for (auto a : d->args) call->addArgument(a);
				if (hash)
				{
					int index = st->getInternalProperty("CableHash", -1);
					call->addArgument(new Operations::Immediate(d->location, VariableStorage(index)));
				}
				d->target = call;
				return Result::ok();
			});
			return f;
		});
	};
	forward(value, false, false);
	value.id = NamespacedIdentifier("setParameter");
	value.templateParameters.add(TemplateParameter(value.id.getChildId("P"), 0, false));
	forward(value, false, false);
	for (auto id : { CB::PrepareFunction, CB::ConnectToRuntimeTarget, CB::ResetFunction, CB::HandleEventFunction })
	{
		bool hashed = id == CB::PrepareFunction || id == CB::ConnectToRuntimeTarget;
		forward(CB::getPrototype(&c, id, numChannels), hashed, !hashed);
	}
	for (int channels : { 1, 2 })
		for (auto id : { CB::ProcessFunction, CB::ProcessFrameFunction })
			forward(CB::getPrototype(&c, id, channels), false, true);
	cable.flush();
	return Result::ok();
}

namespace control_bridge
{
using Converter = scriptnode::conversion_logic::dynamic;
using Range = scriptnode::control::multilogic::minmax2norm;
using Fader = scriptnode::faders::linear;

template <typename T> static StructType* create(const NamespacedIdentifier& id)
{
	auto st = new StructType(id);
	st->setInternalProperty("UseMirLabels", true);
	for (auto symbol : { FunctionClass::Constructor, FunctionClass::Destructor })
	{
		FunctionData f;
		f.id = id.getChildId(FunctionClass::getSpecialSymbol(id, symbol));
		f.returnType = TypeInfo(Types::ID::Void);
		auto construct = +[](void* p) { new (p) T(); };
		auto destroy = +[](void* p) { static_cast<T*>(p)->~T(); };
		LibraryNodeBase::install(st, f, symbol == FunctionClass::Constructor ? (void*)construct : (void*)destroy);
	}
	st->setSizeFromObjectSize(sizeof(T));
	return st;
}

static void prepare(void* p, PrepareSpecs* ps)
{
	static_cast<Converter*>(p)->prepare(*ps);
}

static double convert(void* p, int mode, double input)
{
	auto& converter = *static_cast<Converter*>(p);
	converter.currentMode = static_cast<Converter::Mode>(mode);
	return converter.getValue(input);
}

static double scale(void* p, int inverse, double input, double minimum, double maximum,
                    double skew, double step, double polarity)
{
	auto apply = [=](auto& logic)
	{
		logic.template setParameter<0>(input);
		logic.template setParameter<1>(minimum);
		logic.template setParameter<2>(maximum);
		logic.template setParameter<3>(skew);
		logic.template setParameter<4>(step);
		logic.template setParameter<5>(polarity);
		return logic.getValue();
	};

	// minmax uses the base implementation; minmax2norm hides both the setters and getValue().
	auto& range = *static_cast<Range*>(p);
	return inverse ? apply(range) : apply(static_cast<scriptnode::control::multilogic::range_parameters&>(range));
}

struct Pma
{
	// Construct once with the SNEX object: pma_unscaled registers node properties in its constructor.
	scriptnode::control::multilogic::pma normalised;
	scriptnode::control::multilogic::pma_unscaled unscaled;

	static double apply(void* p, int raw, double input, double multiply, double add)
	{
		auto& state = *static_cast<Pma*>(p);
		auto evaluate = [=](auto& logic)
		{
			logic.template setParameter<0>(input);
			logic.template setParameter<1>(multiply);
			logic.template setParameter<2>(add);
			return logic.getValue();
		};
		return raw ? evaluate(state.unscaled) : evaluate(state.normalised);
	}
};

static double gain(void* p, int index, int count, double input)
{
	if (!isPositiveAndBelow(index, count)) return 0.0;
	auto& fader = *static_cast<Fader*>(p);
	// Match the output slots dispatched by control::xfader::setValue().
	switch (index)
	{
	case 0: return fader.getFadeValue<0>(count, input);
	case 1: return fader.getFadeValue<1>(count, input);
	case 2: return fader.getFadeValue<2>(count, input);
	case 3: return fader.getFadeValue<3>(count, input);
	case 4: return fader.getFadeValue<4>(count, input);
	case 5: return fader.getFadeValue<5>(count, input);
	case 6: return fader.getFadeValue<6>(count, input);
	case 7: return fader.getFadeValue<7>(count, input);
	case 8: return fader.getFadeValue<8>(count, input);
	default: return 0.0;
	}
}
} // namespace control_bridge

juce::Result ControlNodeLibrary::registerTypes()
{
	namespace bridge = control_bridge;
	auto ns = getLibraryNamespace();
	auto converter = bridge::create<bridge::Converter>(ns.getChildId("converter_logic"));
	auto prepare = ScriptnodeCallbacks::getPrototype(&c, ScriptnodeCallbacks::PrepareFunction, numChannels);
	LibraryNodeBase::install(converter, prepare, (void*)bridge::prepare);
	FunctionData convert;
	convert.id = NamespacedIdentifier("convert");
	convert.returnType = TypeInfo(Types::ID::Double);
	convert.addArgs("mode", TypeInfo(Types::ID::Integer));
	convert.addArgs("input", TypeInfo(Types::ID::Double));
	LibraryNodeBase::install(converter, convert, (void*)bridge::convert);
	c.registerExternalComplexType(converter);

	auto range = bridge::create<bridge::Range>(ns.getChildId("range_logic"));
	FunctionData scale;
	scale.id = NamespacedIdentifier("convert");
	scale.returnType = TypeInfo(Types::ID::Double);
	scale.addArgs("inverse", TypeInfo(Types::ID::Integer));
	for (auto name : { "input", "min", "max", "skew", "step", "polarity" })
		scale.addArgs(name, TypeInfo(Types::ID::Double));
	LibraryNodeBase::install(range, scale, (void*)bridge::scale);
	c.registerExternalComplexType(range);

	auto pma = bridge::create<bridge::Pma>(ns.getChildId("pma_logic"));
	FunctionData apply;
	apply.id = NamespacedIdentifier("apply");
	apply.returnType = TypeInfo(Types::ID::Double);
	apply.addArgs("raw", TypeInfo(Types::ID::Integer));
	for (auto name : { "input", "multiply", "add" })
		apply.addArgs(name, TypeInfo(Types::ID::Double));
	LibraryNodeBase::install(pma, apply, (void*)bridge::Pma::apply);
	c.registerExternalComplexType(pma);

	auto fader = bridge::create<bridge::Fader>(ns.getChildId("xfader_logic"));
	FunctionData gain;
	gain.id = NamespacedIdentifier("gain");
	gain.returnType = TypeInfo(Types::ID::Double);
	gain.addArgs("index", TypeInfo(Types::ID::Integer));
	gain.addArgs("count", TypeInfo(Types::ID::Integer));
	gain.addArgs("input", TypeInfo(Types::ID::Double));
	LibraryNodeBase::install(fader, gain, (void*)bridge::gain);
	c.registerExternalComplexType(fader);
	return Result::ok();
}

juce::Result AnalyseNodeLibrary::registerTypes()
{
	SN_REGISTER_MONO_LIBRARY_NODE(analyse::cable_probe);
	return Result::ok();
}

juce::Result CoreNodeLibrary::registerTypes()
{
	LibraryNodeBase::registerPolyNodeTemplate<NativeNodeFunctionMap::GlobalMod<1>,
		NativeNodeFunctionMap::GlobalMod<NUM_POLYPHONIC_VOICES>>(&c, "core::global_mod", numChannels);
	SN_REGISTER_POLY_LIBRARY_NODE(core::extra_mod);
	SN_REGISTER_POLY_LIBRARY_NODE(core::pitch_mod);
	SN_REGISTER_POLY_NODE_CHANNEL(core::gain, LibraryNodeBase::ChannelConfig::All);
	SN_REGISTER_POLY_NODE_CHANNEL(core::oscillator, LibraryNodeBase::ChannelConfig::Mono);
	SN_REGISTER_POLY_NODE_CHANNEL(core::phasor, LibraryNodeBase::ChannelConfig::Mono);
	SN_REGISTER_POLY_NODE_CHANNEL(core::phasor_fm, LibraryNodeBase::ChannelConfig::Mono);
	SN_REGISTER_POLY_NODE_CHANNEL(core::smoother, LibraryNodeBase::ChannelConfig::Mono);
	SN_REGISTER_MONO_LIBRARY_NODE(core::fix_delay);
	SN_REGISTER_MONO_NODE_CHANNEL(core::fm, LibraryNodeBase::ChannelConfig::Mono);
	SN_REGISTER_POLY_LIBRARY_NODE(core::ramp);
	SN_REGISTER_POLY_NODE_CHANNEL(core::file_player, LibraryNodeBase::ChannelConfig::Stereo);
	SN_REGISTER_MONO_NODE_CHANNEL(core::granulator, LibraryNodeBase::ChannelConfig::Stereo);
	SN_REGISTER_MONO_NODE_CHANNEL(core::mono2stereo, LibraryNodeBase::ChannelConfig::Stereo);
	SN_REGISTER_MONO_LIBRARY_NODE(core::peak);
	SN_REGISTER_MONO_LIBRARY_NODE(core::peak_unscaled);

	return Result::ok();
}

juce::Result FxNodeLibrary::registerTypes()
{
	SN_REGISTER_POLY_NODE_CHANNEL(fx::haas, LibraryNodeBase::ChannelConfig::Stereo);
	SN_REGISTER_MONO_LIBRARY_NODE(fx::reverb);
	SN_REGISTER_POLY_LIBRARY_NODE(fx::phase_delay);
	SN_REGISTER_POLY_LIBRARY_NODE(fx::bitcrush);
	SN_REGISTER_POLY_LIBRARY_NODE(fx::sampleandhold);

	return Result::ok();
}

} // namespace Types
} // namespace snex