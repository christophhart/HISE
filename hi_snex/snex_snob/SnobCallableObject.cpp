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
namespace snob {

using namespace juce;
using namespace hise;

struct FunctionCall
{
	using BoundFunction = Runtime::BoundFunction;
	using CallPtr = var(*)(BoundFunction, const var::NativeFunctionArgs&);

private:

	template <typename RT, typename... Ts, size_t... I>
	static var invoke(BoundFunction func, const var::NativeFunctionArgs& args, std::index_sequence<I...>)
	{
		if constexpr (std::is_same_v<RT, void>)
		{
			func.call<void>(static_cast<Ts>(args.arguments[I])...);
			return {};
		}
		else
			return var(func.call<RT>(static_cast<Ts>(args.arguments[I])...));
	}

	template <typename RT, typename... Ts>
	static var callT(BoundFunction func, const var::NativeFunctionArgs& args)
	{
		return invoke<RT, Ts...>(func, args, std::index_sequence_for<Ts...>{});
	}

	template <typename RT, typename... Ts> static CallPtr toCallPtr(const Types::ID* args, int numArgs)
	{
		if (numArgs == 0)
			return &FunctionCall::callT<RT, Ts...>;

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

	static void fillCallable(Callable& cb, BoundFunction binding)
	{
		auto fptr = getCallPtr(cb);

		cb.callback = [fptr, binding](const var::NativeFunctionArgs& args) -> var
		{
			return fptr(binding, args);
		};
	}
};

CallableObject::CallableObject(const CreateData& cd_, const MemoryBlock& mb) :
	CallableObject(cd_, mb, Runtime::parseMetadata(mb, cd_.numChannels))
{}

CallableObject::CallableObject(const CreateData& cd_, const MemoryBlock& mb,
                                           std::pair<Result, Artifact::Metadata> parsed) :
	SnexCallableObjectBase(cd_.withParameters(parsed.second.parameters)),
	snobData(mb)
{
	lastCompileResult = parsed.first;
}

#if !HISE_HEADLESS_SNEX_COMPILER
CallableObject::CallableObject(const CreateData& cd_, std::unique_ptr<SnexSession::CodeProvider> source) :
	SnexCallableObjectBase(cd_), sourceProvider(std::move(source))
{
	lastCompileResult = Result::ok();
}
#endif

void CallableObject::clearRuntimeCallables()
{
	// Invalidate wrappers before dropping the code. Teardown can still call the old host.
	bumpCompileCounter();
	functionMap.clear();
	scriptnodeFunctions.clear();
	instance.clear();
	SnexCallableObjectBase::clearRuntimeCallables();
}

void CallableObject::finaliseRuntimeCallables()
{
	if (!lastCompileResult.wasOk())
		return;

#if !HISE_HEADLESS_SNEX_COMPILER
	// Source export needs host signatures during name resolution.
	if (snobData.getSize() == 0)
	{
		cppgen::SnexCppConverter exporter(cd, std::move(sourceProvider));
		exporter.setRuntimeCallables(runtimeCallables);
		auto [result, data] = exporter.createSnob();
		if (!result.wasOk())
		{
			lastCompileResult = Result::fail(result.toMessageWithLocation());
			return;
		}
		snobData = std::move(data);
	}
#endif

	instance.setProjectNodes(cd.projectNodes);
	instance.setRuntimeDefinitions(cd.preprocessors);
	instance.setEnableDebugCalls(!cd.optimizations.contains(jit::OptimizationIds::NoDebugCalls));
	{
		UriErrorLogger::SimpleProfiler loading("SNOB loading");
		lastCompileResult = instance.load(snobData, cd.numChannels, runtimeCallables);
	}
	bumpCompileCounter();
	if (lastCompileResult.failed())
		return;

	auto mt = instance.getMetadata();
	jassert(mt != nullptr);

	functionMap.clear();

	for (auto m : mt->functions)
	{
		if (FunctionCollection::isCableFunction(m.id) || m.abiSignature.isEmpty() || m.abiSignature.containsChar('*'))
			continue;

		if (auto sig = Callable::parseSignature(m.abiSignature))
		{
			Callable cb;
			cb.fillSignature(sig);
			auto ptr = instance.findFunction(m.id, m.abiSignature);
			jassert(ptr != nullptr);
			FunctionCall::fillCallable(cb, ptr);
			functionMap.push_back({ m.id, cb });
		}
	}

	if (cd.context >= CreateData::Context::ScriptnodeCallbacks)
		lastCompileResult = initialiseScriptnodeFunctions();
}

Result CallableObject::initialiseScriptnodeFunctions()
{
	if (lastCompileResult.wasOk())
	{
		auto mt = instance.getMetadata();
		jassert(mt != nullptr);

		using FC = SnexCallableObjectBase::FunctionCollection;

		FC newCollection;

		using EF = Artifact::ExportedFunction;

		auto metadata2cb = [](const EF& f) -> FC::CallbackSlot
		{
			if (f.id == "reset" && f.abiSignature == "void()")
				return FC::CallbackSlot::reset;
			if (f.id == "prepare" && f.abiSignature == "void(PrepareSpecs*)")
				return FC::CallbackSlot::prepare;
			if (auto slot = f.processingSlot(); slot != FC::CallbackSlot::unknown)
				return slot;
			if (f.id == "handleHiseEvent" && f.abiSignature == "void(HiseEvent*)")
				return FC::CallbackSlot::handleHiseEvent;
			if (f.id == "handleModulation" && f.abiSignature == "int(double*)")
				return FC::CallbackSlot::handleModulation;
			if (f.id == "setExternalData" && f.abiSignature == "void(ExternalData*,int)")
				return FC::CallbackSlot::setExternalData;
			if (f.id == "connectToRuntimeTarget" && f.abiSignature == "void(int,runtime_target::connection*)")
				return FC::CallbackSlot::connectToRuntimeTarget;

			return FC::CallbackSlot::unknown;
		};

		for (auto m : mt->functions)
		{
			const auto binding = instance.findFunction(m.id, m.abiSignature);
			if (!binding)
				return Result::fail("Missing SNOB function: " + m.id);

			if (FC::isCableFunction(m.id))
			{
				auto signature = m.id.startsWith("snexCableBind") ? "void(CableBinding*)" : "void(double)";
				newCollection.addCableFunction(m.id, binding.object, binding.function,
				                                m.abiSignature == signature);
				continue;
			}
			const auto parameterIndex = FC::ParameterCall::getParameterCallbackIndex(m.id);

			if (parameterIndex != -1)
			{
				if (m.abiSignature != "void(double)")
					return Result::fail("Invalid SNOB parameter signature: " + m.id);

				newCollection.parameterFunctions.push_back({ parameterIndex, binding.object, binding.function });
				continue;
			}

			auto nc = metadata2cb(m);

			if (nc != FC::CallbackSlot::unknown)
				newCollection.functions[(int)nc] = { binding.object, binding.function };
		}

		for (const auto& p : cd.parameters)
		{
			const auto& callbacks = newCollection.parameterFunctions;
			auto matches = [&](const auto& callback) { return callback.parameterIndex == p.index; };
			if (std::count_if(callbacks.begin(), callbacks.end(), matches) != 1)
				return Result::fail("Expected one SNOB parameter callback for " + p.getId());
		}

		if (auto r = newCollection.bindCables(); r.failed()) return r;
		newCollection.nodeProperties = mt->nodeProperties;
		newCollection.initialise();
		auto result = newCollection.getReport();

		if (result.wasOk())
			std::swap(this->scriptnodeFunctions, newCollection);

		return result;
	}
	
	return lastCompileResult;
}

void CallableObject::registerCallbacks()
{

}


} // namespace snob
} // namespace snex
