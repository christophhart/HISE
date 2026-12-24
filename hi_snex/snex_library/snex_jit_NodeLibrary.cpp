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

		auto f = ScriptnodeCallbacks::getPrototype(&c, cb, nc);
		f.id = st->id.getChildId(f.id.getIdentifier());
		st->addJitCompiledMemberFunction(f);
		st->injectMemberFunctionPointer(f, functionPtr);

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

		for (const auto& parameter : nodeInfo->parameters)
		{
			FunctionData f;
			f.id = st->id.getChildId("set" + parameter.name);
			f.returnType = TypeInfo(Types::ID::Void);
			f.addArgs("value", TypeInfo(Types::ID::Double));
			f.document(String("Sets the node parameter `") + parameter.name + "`.",
				{ { "value", "New parameter value in the node's native range" } });
			st->addJitCompiledMemberFunction(f);
			st->injectMemberFunctionPointer(f, parameter.function);
		}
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

template <typename MonoType, typename PolyType, LibraryNodeBase::ChannelConfig CC>
void LibraryNodeBase::registerPolyNodeTemplate(Compiler* compiler, const String& fullFactoryPath, int channels)
{
	static constexpr int NumPolyVoices = PolyType::NumVoices;

	static constexpr bool MIM = MonoType::isPolyphonic() == false;
	static constexpr bool PIP = PolyType::isPolyphonic() == true;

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

juce::Result CoreNodeLibrary::registerTypes()
{
	SN_REGISTER_POLY_NODE_CHANNEL(core::gain, LibraryNodeBase::ChannelConfig::All);
	SN_REGISTER_POLY_NODE_CHANNEL(core::oscillator, LibraryNodeBase::ChannelConfig::Mono);
	SN_REGISTER_MONO_LIBRARY_NODE(core::peak);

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