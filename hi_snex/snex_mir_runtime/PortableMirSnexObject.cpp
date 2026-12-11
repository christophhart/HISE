/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex {
namespace mir_runtime {

using namespace juce;
using namespace hise;

struct PortableMirFunctionCall
{
	typedef var(*CallPtr)(void*, const var::NativeFunctionArgs& args);

private:

	template <typename RT> static var callT0(void* func, const var::NativeFunctionArgs& args)
	{
		auto typed = (RT(*)())func;

		if constexpr (std::is_same<RT, void>())
		{
			typed();
			return var();
		}
		else
			return var(typed());
	}


	template <typename RT, typename A1> static var callT(void* func, const var::NativeFunctionArgs& args)
	{
		auto typed = (RT(*)(A1))func;

		if constexpr (std::is_same<RT, void>())
		{
			typed((A1)args.arguments[0]);
			return var();
		}
		else
			return var(typed((A1)args.arguments[0]));
	}


	template <typename RT, typename A1, typename A2> static var callT(void* func, const var::NativeFunctionArgs& args)
	{
		auto typed = (RT(*)(A1, A2))func;

		if constexpr (std::is_same<RT, void>())
		{
			typed((A1)args.arguments[0], (A2)args.arguments[1]);
			return var();
		}
		else
			return var(typed((A1)args.arguments[0], (A2)args.arguments[1]));
	}

	template <typename RT, typename A1, typename A2, typename A3> static var callT(void* func, const var::NativeFunctionArgs& args)
	{
		auto typed = (RT(*)(A1, A2, A3))func;

		if constexpr (std::is_same<RT, void>())
		{
			typed((A1)args.arguments[0], (A2)args.arguments[1], (A3)args.arguments[2]);
			return var();
		}
		else
			return var(typed((A1)args.arguments[0], (A2)args.arguments[1], (A3)args.arguments[2]));
	}

	template <typename RT, typename... Ts> static CallPtr toCallPtr(const Types::ID* args, int numArgs)
	{
		if (numArgs == 0)
		{
			if constexpr (sizeof...(Ts) == 0)
				return &PortableMirFunctionCall::callT0<RT>;
			else
				return &PortableMirFunctionCall::callT<RT, Ts...>;
		}

		if constexpr (sizeof...(Ts) < Callable::NumMaxArguments)
		{
			switch (args[0])
			{
			case Types::ID::Integer:
				return toCallPtr<RT, Ts..., int>(
					args + 1, numArgs - 1);

			case Types::ID::Double:
				return toCallPtr<RT, Ts..., double>(
					args + 1, numArgs - 1);

			case Types::ID::Float:
				return toCallPtr<RT, Ts..., float>(
					args + 1, numArgs - 1);

			default:
				return nullptr;
			}
		}

		return nullptr;
	}

	static CallPtr getCallPtr(const Callable& cb)
	{
		switch (cb.returnType)
		{
		case Types::ID::Void:
			return toCallPtr<void>(cb.getArgumentTypes(), cb.getNumArguments());
		case Types::ID::Integer:
			return toCallPtr<int>(cb.getArgumentTypes(), cb.getNumArguments());
		case Types::ID::Double:
			return toCallPtr<double>(cb.getArgumentTypes(), cb.getNumArguments());
		case Types::ID::Float:
			return toCallPtr<float>(cb.getArgumentTypes(), cb.getNumArguments());
		}
	}

public:

	static void fillCallable(Callable& cb, void* rawPointer)
	{
		auto fptr = getCallPtr(cb);

		cb.callback = [fptr, rawPointer](const var::NativeFunctionArgs& args) -> var
		{
			return fptr(rawPointer, args);
		};
	}
};

PortableMirSnexObject::PortableMirSnexObject(const MemoryBlock& mb, const Identifier& instanceId, int numChannels_) :
	numChannels(numChannels_),
	snobData(mb),
	r(snex::mir_runtime::PortableMirRuntime::validate(snobData, numChannels)),
	polyHandler(false)
{}

void PortableMirSnexObject::finaliseRuntimeCallables()
{
	if (!r.wasOk())
	{
		lastCompileResult = r;
		return;
	}

	r = instance.load(snobData, numChannels, runtimeCallables);

	if (!r.wasOk())
	{
		lastCompileResult = r;
		return;
	}

	auto mt = instance.getMetadata();
	jassert(mt != nullptr);

	using FC = SnexCallableObjectBase::FunctionCollection;

	FC newCollection;

	using EF = mir_runtime::PortableMirArtifact::ExportedFunction;

	auto metadata2cb = [](const EF& f) -> FC::CallbackSlot
		{
			if (f.id == "reset" && f.abiSignature == "void()")
				return FC::CallbackSlot::reset;
			if (f.id == "prepare" && f.abiSignature == "void(PrepareSpecs*)")
				return FC::CallbackSlot::prepare;
			if (f.id == "process" && f.abiSignature == "void(ProcessData<1>*)")
				return FC::CallbackSlot::process1;
			if (f.id == "process" && f.abiSignature == "void(ProcessData<2>*)")
				return FC::CallbackSlot::process2;
			if (f.id == "process" && f.abiSignature == "void(ProcessDataDyn*)")
				return FC::CallbackSlot::processDyn;
			if (f.id == "processFrame" && f.abiSignature == "void(span<float, 1>*)")
				return FC::CallbackSlot::processFrame1;
			if (f.id == "processFrame" && f.abiSignature == "void(span<float, 2>*)")
				return FC::CallbackSlot::processFrame2;
			if (f.id == "processFrame" && f.abiSignature == "void(dyn<float>*)")
				return FC::CallbackSlot::processFrameDyn;
			if (f.id == "handleHiseEvent" && f.abiSignature == "void(HiseEvent*)")
				return FC::CallbackSlot::handleHiseEvent;
			if (f.id == "handleModulation" && f.abiSignature == "int(double*)")
				return FC::CallbackSlot::handleModulation;
			if (f.id == "setExternalData" && f.abiSignature == "void(ExternalData*,int)")
				return FC::CallbackSlot::setExternalData;

			return FC::CallbackSlot::unknown;
		};

	for (auto m : mt->functions)
	{
		auto nc = metadata2cb(m);

		auto parameterIndex = ScriptnodeCallbacks::getParameterCallbackIndex(m.id);

		if (parameterIndex != -1)
		{
			newCollection.parameterFunctions.push_back({ parameterIndex, nullptr, instance.findFunction(m.id, m.abiSignature) });
			continue;
		}

		if (nc != FC::CallbackSlot::unknown)
		{
			newCollection.functions[(int)nc] = { nullptr, instance.findFunction(m.id, m.abiSignature) };
		}

		if (m.abiSignature.isEmpty() || m.abiSignature.containsChar('*'))
			continue;

		if (auto sig = Callable::parseSignature(m.abiSignature))
		{
			Callable cb;
			cb.fillSignature(sig);
			auto ptr = instance.findFunction(m.id);
			jassert(ptr != nullptr);
			PortableMirFunctionCall::fillCallable(cb, ptr);
			functionMap.push_back({ m.id, cb });
		}
	}

	newCollection.initialise();

	lastCompileResult = newCollection.getReport();

	if (lastCompileResult.wasOk())
	{
		std::swap(this->scriptnodeFunctions, newCollection);
		bumpCompileCounter();
	}

}

void PortableMirSnexObject::registerCallbacks()
{

}

void PortableMirSnexObject::Factory::registerTypes()
{
	for (auto sn : snobItems)
	{
		this->items.push_back([sn](const SnexCallableObjectBase::CreateData& cd)
		{
			return sn->create(cd);
		});
	}
}

Result PortableMirSnexObject::Factory::addSourceToCompile(const UriLocation::WithExpression& baseLocation, const String& source, int numChannels)
{
	auto hash = PortableMirArtifact::hashSource(source);

	ReferenceCountedObjectPtr<Item> itemToModify;

	for (auto sn : snobItems)
	{
		if (sn->baseLocation == baseLocation)
		{
			if (numChannels != sn->numChannels)
				return Result::fail("Snob loader: numChannels mismatch");

			if (sn->metadata.sourceHash == hash)
				return Result::ok();

			itemToModify = sn;
			break;
		}
	}

	auto addSnobData = [&](const MemoryBlock& mb)
	{
		PortableMirRuntime runtime;

		auto [ok, metadata] = runtime.parseMetadata(mb, numChannels);

		if (!ok.wasOk())
			return ok;

		if (itemToModify == nullptr)
		{
			itemToModify = new Item();
			snobItems.add(itemToModify);
		}

		itemToModify->baseLocation = baseLocation;
		itemToModify->mb = mb;
		itemToModify->numChannels = numChannels;
		itemToModify->metadata = metadata;

		rebuild();

		return Result::ok();
	};

	if (source.startsWith("SNOB") && baseLocation.second.uri.endsWith(".snob"))
	{
		MemoryBlock mb;
		
		File snobFile(baseLocation.second.uri);
		if (snobFile.loadFileAsData(mb))
			return addSnobData(mb);
		else
			return Result::fail("Can't load snob data at " + baseLocation.second.uri);
	}

#if HISE_INCLUDE_SNEX
	

	snex::cppgen::SnexCppConverter scc(baseLocation.second, source);

	scc.setRuntimeCallables(callables);
	scc.setCodeTransformers(transformers);

	auto snob = scc.createSnob(optimizations, numChannels);

	if (!snob.first.wasOk())
		return Result::fail(snob.first.errorMessage);

	return addSnobData(snob.second);
	
#else
	return Result::fail("Compiling SNOB files requires the full SNEX compiler");
#endif
}

std::pair<bool, String> PortableMirSnexObject::Factory::createCppCode(const UriLocation::WithExpression& url) const
{
#if HISE_INCLUDE_SNEX
	using namespace snex::cppgen;

	for (auto i : snobItems)
	{
		if (url == i->baseLocation)
		{
			Base b(Base::OutputType::AddTabs);

			String def;

			def << "static String b64 = ";
			def << i->mb.toBase64Encoding().quoted();
			b << def;

			return { true, b.toString() };
		}
	}
#endif

	return { false, String() };
}

Result PortableMirSnexObject::Factory::registerSnob(const UriLocation::WithExpression& baseLocation, const MemoryBlock& mb, int numChannels)
{
	PortableMirRuntime runtime;

	auto [ok, metadata] = runtime.parseMetadata(mb, numChannels);

	if (ok.failed())
		return ok;

	ReferenceCountedObjectPtr<Item> newItem(new Item());

	newItem->baseLocation = baseLocation;
	newItem->metadata = metadata;
	newItem->mb = mb;
	newItem->numChannels = numChannels;

	snobItems.add(newItem);

	return Result::ok();
}

SnexCallableObjectBase::Ptr PortableMirSnexObject::Factory::Item::create(const SnexCallableObjectBase::CreateData& cd) const
{
	SnexCallableObjectBase::Ptr p;

	if (cd.uri == baseLocation.second.uri && cd.instanceId == baseLocation.first)
		p = new PortableMirSnexObject(mb, cd.instanceId, numChannels);

	return p;
}

} // namespace mir_runtime
} // namespace snex
