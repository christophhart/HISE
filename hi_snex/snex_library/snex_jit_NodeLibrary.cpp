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
	template <typename MonoType, typename PolyType, int FixNumChannels=-1> static void registerPolyNodeTemplate(Compiler* compiler, const String& fullFactoryPath, int channels)
	{
		static constexpr int NumPolyVoices = PolyType::NumVoices;

		static constexpr bool MIM = MonoType::isPolyphonic() == false;
		static constexpr bool PIP = PolyType::isPolyphonic() == true;

		static_assert(std::is_same<MonoType, PolyType>() || (MIM && PIP), "MonoType & PolyType must be monophonic / polyphonic");
		static_assert(std::is_same<MonoType, PolyType>() || (NumPolyVoices == NUM_POLYPHONIC_VOICES), "NumVoices must be NUM_POLYPHONIC_VOICES");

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
				LibraryNode<MonoType, FixNumChannels> node(*compiler, channels, factoryPath.getParent().id, parameters);
				return node.createTemplateType();
			}

			if (d.tp[0].constant == NUM_POLYPHONIC_VOICES)
			{
				LibraryNode<PolyType, FixNumChannels> node(*compiler, channels, factoryPath.getParent().id, parameters);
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
};

#define SN_REGISTER_POLY_LIBRARY_NODE(templateClass) LibraryNodeBase::registerPolyNodeTemplate<templateClass<1>, templateClass<NUM_POLYPHONIC_VOICES>>(&c, #templateClass, numChannels);
#define SN_REGISTER_MONO_LIBRARY_NODE(monoClass) LibraryNode<monoClass>(c, numChannels, NamespacedIdentifier::fromString(#monoClass).getParent().id);

#define SN_REGISTER_POLY_FIXCHAN_NODE(templateClass, NC) LibraryNodeBase::registerPolyNodeTemplate<templateClass<1>, templateClass<NUM_POLYPHONIC_VOICES>, NC>(&c, #templateClass, numChannels);
#define SN_REGISTER_MONO_FIXCHAN_NODE(monoClass, NC) LibraryNode<monoClass, NC>(c, numChannels, NamespacedIdentifier::fromString(#monoClass).getParent().id);

template <class Node, int FixNumChannels=-1> struct LibraryNode: public LibraryNodeBase
{
	using T = Node;

	struct internal_static_wrappers
	{
		template <int NumChannels> static void process(void* obj, ProcessData<NumChannels>& data)
		{
			static_cast<T*>(obj)->process(data);
		}

		template <int NumChannels> static void processFrame(void* obj, span<float, NumChannels>& data)
		{
			static_cast<T*>(obj)->processFrame(data);
		}
	};

	LibraryNode(Compiler& c_, int numChannels_, const Identifier& factoryId_,
		const TemplateParameter::List& typeParameters_ = {}) :
		c(c_),
		numChannels(numChannels_),
		factoryId(NamespacedIdentifier(factoryId_)),
		typeParameters(typeParameters_)
	{
		createStructType();
		addParameterCallbacks();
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
		st->setSizeFromObject(*object);
		st->finaliseAlignment();

		auto actualSize = sizeof(T);
		auto expectedSize = st->getRequiredByteSize();

		jassertEqual(expectedSize, actualSize);
	}

	void addMethod(ScriptnodeCallbacks::ID cb, void* functionPtr)
	{
		auto f = ScriptnodeCallbacks::getPrototype(&c, cb, numChannels);
		f.id = st->id.getChildId(f.id.getIdentifier());
		st->addJitCompiledMemberFunction(f);
		st->injectMemberFunctionPointer(f, functionPtr);
	}

	void createStructType()
	{
		auto id = factoryId.getChildId(T::getStaticId());
		st = new StructType(id, typeParameters);

		using namespace scriptnode::prototypes;

		st->setInternalProperty(WrapIds::IsNode, 1);
		st->setInternalProperty(WrapIds::GetSelfAsObject, true);
		st->setInternalProperty(WrapIds::NumChannels, numChannels);
		st->setInternalProperty(WrapIds::IsObjectWrapper, 0);

		addMethod(ScriptnodeCallbacks::PrepareFunction, (void*)static_wrappers<T>::prepare);
		addMethod(ScriptnodeCallbacks::HandleEventFunction, (void*)static_wrappers<T>::handleHiseEvent);
		addMethod(ScriptnodeCallbacks::ResetFunction, (void*)static_wrappers<T>::reset);

		if constexpr (check::setExternalData<Node>::value)
			addMethod(ScriptnodeCallbacks::SetExternalDataFunction, (void*)static_wrappers<T>::setExternalData);

		if constexpr (check::handleModulation<Node>::value)
			addMethod(ScriptnodeCallbacks::HandleModulation, (void*)static_wrappers<T>::handleModulation);

		

		if constexpr (FixNumChannels == -1)
		{
			auto addProcessCallbacks = [&](int i)
				{
					auto pi = ScriptnodeCallbacks::getPrototype(&c, ScriptnodeCallbacks::ProcessFunction, i).withParent(id);
					auto fi = ScriptnodeCallbacks::getPrototype(&c, ScriptnodeCallbacks::ProcessFrameFunction, i).withParent(id);

					st->addJitCompiledMemberFunction(pi);
					st->addJitCompiledMemberFunction(fi);

#define CASE(idx) case idx: pi.function = (void*)internal_static_wrappers::process<idx>; \
							fi.function = (void*)internal_static_wrappers::processFrame<idx>; \
							break;

					switch (i)
					{
						CASE(1);
						CASE(2);
						CASE(3);
						CASE(4);
						CASE(5);
						CASE(6);
						CASE(7);
						CASE(8);
						CASE(9);
						CASE(10);
						CASE(11);
						CASE(12);
						CASE(13);
						CASE(14);
					}
#undef CASE

					st->injectMemberFunctionPointer(pi, pi.function);
					st->injectMemberFunctionPointer(fi, fi.function);
				};

			for (int i = 1; i <= numChannels; i++)
				addProcessCallbacks(i);
		}
		else
		{
			auto pi = ScriptnodeCallbacks::getPrototype(&c, ScriptnodeCallbacks::ProcessFunction, FixNumChannels).withParent(id);
			auto fi = ScriptnodeCallbacks::getPrototype(&c, ScriptnodeCallbacks::ProcessFrameFunction, FixNumChannels).withParent(id);

			st->addJitCompiledMemberFunction(pi);
			st->addJitCompiledMemberFunction(fi);

			st->injectMemberFunctionPointer(pi, internal_static_wrappers::process<FixNumChannels>);
			st->injectMemberFunctionPointer(fi, internal_static_wrappers::processFrame<FixNumChannels>);
		}

		
	}

	void addParameterCallbacks()
	{
		scriptnode::ParameterDataList list;
		object->createParameters(list);

		for (auto& p : list)
		{
			FunctionData f;
			f.id = st->id.getChildId("set" + Types::Helpers::getValidCppVariableName(p.info.getId()));
			f.returnType = TypeInfo(Types::ID::Void);
			f.addArgs("value", TypeInfo(Types::ID::Double));
			st->addJitCompiledMemberFunction(f);
			st->injectMemberFunctionPointer(f, (void*)p.callback.getFunction());
		}
	}

	void addConstructorAndDestructor()
	{
		using namespace scriptnode::prototypes;

		{
			FunctionData constructor;
			constructor.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, jit::FunctionClass::Constructor));
			constructor.returnType = TypeInfo(Types::ID::Void);

			st->addJitCompiledMemberFunction(constructor);
			st->injectMemberFunctionPointer(constructor, (void*)static_wrappers<T>::create);
		}

		{
			FunctionData destructor;
			destructor.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, jit::FunctionClass::Destructor));
			destructor.returnType = TypeInfo(Types::ID::Void);

			st->addJitCompiledMemberFunction(destructor);
			st->injectMemberFunctionPointer(destructor, (void*)static_wrappers<T>::destruct);
		}
	}

	// Some polyphonic nodes (eg. fx::haas) are too large for the registration thread's stack.
	std::unique_ptr<T> object = std::make_unique<T>();
	StructType* st;

	Compiler& c;
	int numChannels;
	NamespacedIdentifier factoryId;
	TemplateParameter::List typeParameters;
};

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
	SN_REGISTER_POLY_LIBRARY_NODE(core::gain);
	SN_REGISTER_POLY_LIBRARY_NODE(core::oscillator);
	SN_REGISTER_MONO_LIBRARY_NODE(core::peak);

	return Result::ok();
}

juce::Result FxNodeLibrary::registerTypes()
{
	SN_REGISTER_POLY_FIXCHAN_NODE(fx::haas, 2);
	SN_REGISTER_MONO_LIBRARY_NODE(fx::reverb);
	SN_REGISTER_POLY_LIBRARY_NODE(fx::phase_delay);
	SN_REGISTER_POLY_LIBRARY_NODE(fx::bitcrush);
	SN_REGISTER_POLY_LIBRARY_NODE(fx::sampleandhold);

	return Result::ok();
}

} // namespace Types
} // namespace snex