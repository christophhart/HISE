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
namespace jit {
using namespace juce;

void FunctionCollectionBase::initialiseScriptnodeFunctions(SnexCallableObjectBase::FunctionCollection& fc,
                                                          CallbackSafety*)
{
	auto getConstexprIntValue = [this](const Identifier& id, int defaultValue) -> int
	{
		auto fData = getFunction(NamespacedIdentifier(id));

		if (fData.isResolved() && fData.returnType.getType() == Types::ID::Integer &&
			fData.args.size() == 0)
		{
			return fData.call<int>();
		}

		return defaultValue;
	};

	fc.nodeProperties.isModNode = getConstexprIntValue("isModNode", false);
	fc.nodeProperties.isPolyphonic = getConstexprIntValue("isPolyphonic", false);
	fc.nodeProperties.hasTail = getConstexprIntValue("hasTail", true);
	fc.nodeProperties.isSuspendedOnSilence = getConstexprIntValue("isSuspendedOnSilence", false);
	fc.nodeProperties.getFixChannelAmount = getConstexprIntValue("getFixChannelAmount", -1);
	fc.nodeProperties.isProcessingHiseEvent = getConstexprIntValue("isProcessingHiseEvent", false);
	fc.nodeProperties.isNormalisedModulation = getConstexprIntValue("isNormalisedModulation", false);
}

Result FunctionCollectionBase::InitialState::beginInstance()
{
	if (program == nullptr || !program->liveRoots.isEmpty())
		return Result::fail("Expected an inactive compiled program");

	for (const auto& entry : globals)
		std::memcpy(entry.first, entry.second.getData(), entry.second.getSize());

	return program->initialiseNativeRoots(constructors);
}

void FunctionCollectionBase::InitialState::endInstance()
{
	if (program != nullptr)
		program->destroyNativeRoots();
}

Result FunctionCollectionBase::initialiseNativeRoots(const Array<NativeRoot>& roots, InitialState* initial)
{
	jassert(liveRoots.isEmpty());
	if (initial != nullptr)
	{
		if (initial->program != nullptr)
			return Result::fail("Initial state already belongs to a compiled program");

		initial->globals.clear();
		for (const auto& symbol : getAllVariables())
		{
			auto id = symbol.id.getIdentifier();
			auto storage = getRootStorage(id);
			if (storage.address == nullptr || storage.size == 0)
				return Result::fail("Cannot capture initial storage for " + id.toString());
			initial->globals.emplace_back(storage.address, MemoryBlock(storage.address, storage.size));
		}
		initial->constructors = roots;
		initial->program = this;
	}
	liveRoots.ensureStorageAllocated(roots.size());
	try
	{
		for (const auto& root : roots)
		{
			auto storage = getNativeRootStorage(root.id);
			if (storage.address == nullptr || root.offset > storage.size || root.size > storage.size - root.offset)
				throw String("Invalid storage for native root " + root.id.toString());

			auto address = static_cast<uint8*>(storage.address) + root.offset;
			if (root.persistentConstructor || root.construct != nullptr)
			{
				if (root.persistentConstructor)
				{
					auto result = root.persistentConstructor(address);
					if (result.failed())
						throw result.getErrorMessage();
				}
				else
					root.construct(address);

				liveRoots.add({ address, reinterpret_cast<void*>(root.destruct), nullptr });
				continue;
			}

			auto resolve = [&](const NamespacedIdentifier& id)
			{
				auto f = resolveLifecycleBody(root.receiver, id);
				if (f.function == nullptr) throw String("Missing lifecycle body: " + id.toString());
				return f;
			};

			// Resolve teardown first. A failing constructor must not arm its own destructor.
			FunctionData destructor;
			if (root.destructorId.isValid()) destructor = resolve(root.destructorId);
			if (root.constructorId.isValid()) resolve(root.constructorId).callVoid(address);
			// Even a constructor-only step marks the instance active until endInstance().
			liveRoots.add({ address, destructor.function, destructor.object });
		}
	}
	catch (const String& error)
	{
		destroyNativeRoots();
		return Result::fail(error);
	}
	catch (...)
	{
		destroyNativeRoots();
		return Result::fail("Root construction failed");
	}
	return Result::ok();
}

void FunctionCollectionBase::destroyNativeRoots()
{
	while (!liveRoots.isEmpty())
	{
		auto root = liveRoots.removeAndReturn(liveRoots.size() - 1);
		if (root.function == nullptr) continue;
		try
		{
			FunctionData destructor;
			destructor.function = root.function;
			destructor.object = root.context;
			destructor.callVoid(root.address);
		}
		catch (...)
		{
			// Teardown also runs from backend destructors. A failing interpreter body must not
			// skip cleanup of the remaining native owners or mask the original construction error.
			DBG("SNEX root destructor failed");
		}
	}
}

void* FunctionCollectionBase::getMainObjectPtr()
{
	return getVariablePtr(getMainId().getIdentifier());
}

snex::NamespacedIdentifier FunctionCollectionBase::getMainId()
{
	return NamespacedIdentifier("instance");
}


FrontendFunctionCollection::FrontendFunctionCollection(BaseScope* parentScope, const NamespacedIdentifier& classInstanceId)
{
	pimpl = new ClassScope(parentScope, classInstanceId, nullptr);
}


FrontendFunctionCollection::~FrontendFunctionCollection()
{
	if(pimpl != nullptr)
		delete pimpl;
}


VariableStorage FrontendFunctionCollection::getVariable(const Identifier& id) const
{
	auto s = pimpl->rootData->getClassName().getChildId(id);

	if (auto r = pimpl->rootData->contains(s))
	{
		return pimpl->rootData->getDataCopy(s);
	}

	jassertfalse;
	return {};
}


snex::jit::ComplexType::Ptr FrontendFunctionCollection::getMainObjectType() const
{
	auto symbols = pimpl->rootData->getAllVariables();

	for (auto s : symbols)
	{
		if (s.id == getMainId())
			return s.typeInfo.getTypedIfComplexType<ComplexType>();
	}

	return nullptr;
}

void* FrontendFunctionCollection::getVariablePtr(const Identifier& id) const
{
	auto s = pimpl->rootData->getClassName().getChildId(id);

	if (pimpl->rootData->contains(s))
		return pimpl->rootData->getDataPointer(s);

	return nullptr;
}

size_t FrontendFunctionCollection::getMainObjectSize() const
{
	if(auto t = getMainObjectType())
		return t->getRequiredByteSize();

	return 0;
}

juce::String FrontendFunctionCollection::dumpTable()
{
	return pimpl->getRootData()->dumpTable();
}

Array<NamespacedIdentifier> FrontendFunctionCollection::getFunctionIds() const
{
	return pimpl->getRootData()->getFunctionIds();
}

juce::Array<snex::jit::Symbol> FrontendFunctionCollection::getAllVariables() const
{
	return pimpl->getRootClass()->getRootData()->getAllVariables();
}



FunctionData FrontendFunctionCollection::getFunction(const NamespacedIdentifier& functionId)
{
	auto s = pimpl->getRootData()->getClassName().getChildId(functionId.getIdentifier());

	if (pimpl->getRootData()->hasFunction(s))
	{
		Array<FunctionData> matches;
		pimpl->getRootData()->addMatchingFunctions(matches, s);

		// We don't allow overloaded functions for JIT compilation anyway...
		return matches.getFirst();
	}

	return {};
}



bool JitObject::isStateless()
{
	return functionClass->getAllVariables().isEmpty();
}

snex::jit::FunctionData JitObject::operator[](const NamespacedIdentifier& functionId) const
{
	if (*this)
	{
		return functionClass->getFunction(functionId);
	}
		

	return {};
}


FunctionData JitObject::operator[](const Identifier& functionId) const
{
	return operator[](NamespacedIdentifier(functionId));
}

Array<NamespacedIdentifier> JitObject::getFunctionIds() const
{
	if (*this)
	{
		return functionClass->getFunctionIds();
	}

	return {};
}

JitObject::operator bool() const
{
	return functionClass != nullptr;
}

bool JitObject::initMainObject(ObjectStorage<16, 16>& obj)
{
	if (functionClass != nullptr)
	{
		auto d = functionClass->getMainObjectPtr();
		auto numBytes = functionClass->getMainObjectSize();

		obj.setSize(numBytes);
		memcpy(obj.getObjectPtr(), d, numBytes);
		return true;
	}

	return false;
}

Result JitObject::initialiseScriptnodeFunctions(SnexCallableObjectBase::FunctionCollection& fc) const
{
	using FC = SnexCallableObjectBase::FunctionCollection;
	using Slot = FC::CallbackSlot;
	FC newFunctions;
	FunctionCollectionBase::CallbackSafety safety;
	getFunctionCollection()->initialiseScriptnodeFunctions(newFunctions, &safety);

	// Only the consumer knows which concrete functions are bound to realtime entry points.
	for (int i = 0; i < (int)Slot::numCallbacks; ++i)
	{
		auto slot = static_cast<Slot>(i);
		if (slot == Slot::prepare || slot == Slot::setExternalData || slot == Slot::connectToRuntimeTarget
		    || safety.paths[i].isEmpty())
			continue;

		return Result::fail("Callback " + FC::getCallbackSignatureList({ slot }) +
		                    " must be realtime-safe. Unsafe call chain: " + safety.paths[i]);
	}

	if (safety.unsafeParameter.isNotEmpty())
		return Result::fail("Parameter callbacks must be realtime-safe. Unsafe call chain: " + safety.unsafeParameter);

	if (auto r = newFunctions.bindCables(); r.failed()) return r;
	newFunctions.initialise();

	if ((bool)newFunctions)
	{
		std::swap(fc, newFunctions);
		return Result::ok();
	}
		
	return newFunctions.isEmpty() ? Result::ok() : newFunctions.getReport();
}

snex::jit::FunctionData JitCompiledClassBase::getFunction(const Identifier& id)
{
	auto typePtr = dynamic_cast<StructType*>(classType.get());
	auto sId = typePtr->id.getChildId(id);
	return memberFunctions->getNonOverloadedFunction(sId);
}



bool setupSpecialType(Types::ProcessDataDyn& data, const var& v)
{
	// Must be set before calling this method...
	jassert(data.getNumChannels() != 0);

	if (v.isBuffer())
	{
		if (data.getNumChannels() == 1)
		{
			auto& vb = *v.getBuffer();
			data.referTo(vb.buffer.getArrayOfWritePointers(), 1, vb.size);
		}
		else
			throw String("Channel mismatch: expected " + String(data.getNumChannels()) + " channels");

		return true;
	}
	else if (v.isArray())
	{
		auto& ar = *v.getArray();

		if (ar.size() == data.getNumChannels())
		{
			int length = 0;

			for (int ch = 0; ch < ar.size(); ch++)
			{
				if (ar[ch].isBuffer())
				{
					auto& cb = *ar[ch].getBuffer();

					if (ch == 0)
						length = cb.size;

					if (cb.size != length)
						throw String("buffer length mismatch at channel " + String(ch));

					auto channels = data.getRawChannelPointers();
					channels[ch] = &cb[0];
				}

				else
					throw String("Expected Buffer at channel index " + String(ch));
			}

			

			if (length == 0)
				throw String("Can't find buffers");

			data.referTo(data.getRawChannelPointers(), data.getNumChannels(), length);

			return true;
		}
		else
		{
			throw  String("channel amount mismatch: expected " + String(data.getNumChannels()) + " channels");
		}
	}

	return false;
}

bool setupSpecialType(block& b, const var& v)
{
	if (v.isBuffer())
	{
		auto& vb = *v.getBuffer();
		
		b.referToRawData(vb.buffer.getWritePointer(0), vb.size);
		return true;
	}
	
	throw String("argument must be Buffer Type");
}



}
}
