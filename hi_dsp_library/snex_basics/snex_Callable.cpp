#include "snex_Callable.h"
/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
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
*   Commercial licenses for using HISE in an closed source project are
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

using namespace Types;

var Callable::call(const var::NativeFunctionArgs& args) const
{
	return callback(args);
}

bool Callable::addArgs(ID t)
{
	if (isPositiveAndBelow(numArgs, NumMaxArguments))
	{
		if (t == ID::Block)
			args[numArgs] = var(new VariantBuffer(0));
		else
			args[numArgs] = var();

		argumentTypes[numArgs] = t;
		numArgs++;
		return true;
	}

	return false;
}

const ID* Callable::getArgumentTypes() const { return argumentTypes.data(); }

int Callable::getNumArguments() const { return numArgs; }

bool Callable::isValidCallableTree(const UriLocationTree& tree)
{
	if (tree.category == Identifier("function"))
	{
		auto validType = [](const DynamicObject::Ptr data)
		{
			auto type = data->getProperty("typeInfo").toString();
			auto t = Types::Helpers::getTypeFromTypeName(type);

			if (t == Types::ID::Dynamic || t == Types::ID::Pointer)
				return false;

			// SOON: Add support for these types through a 
			// VariantBuffer and ScriptMessageHolder
			if (t == Types::ID::Block || t == Types::ID::Event)
				return false;

			auto isConst = (bool)data->getProperty("isConst");
			auto isRef = (bool)data->getProperty("isRef");

			if (isRef)
				return false;

			return true;
		};

		if (!validType(tree.data))
			return false;
		
		auto numParameters = 0;

		for (auto p : tree)
		{
			if (p->category == Identifier("parameter"))
			{
				numParameters++;

				if (numParameters > NumMaxArguments)
					return false;

				if (!validType(p->data))
					return false;
			}
		}

		return true;
	}

	return false;
}

void Callable::setArgument(int index, VariableStorage value)
{
	if (argumentTypes[index] == Types::ID::Block)
	{
		auto b = args[index].getBuffer();
		auto ptr = reinterpret_cast<VariableStorage*>(value.getDataPointer());
		jassertfalse; // TODO: fix this!
	}
	else
		args[index] = value.toVar();
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withUri(const String& uri) const
{
	auto copy = *this;
	copy.uri = uri;
	return copy;
}

SnexCallableObjectBase::CreateData SnexCallableObjectBase::CreateData::withInstanceId(const String& instanceId) const
{
	auto copy = *this;
	copy.instanceId = instanceId;
	return copy;
}

SnexCallableObjectBase::Ptr SnexCallableObjectBase::Factory::create(const CreateData& cd)
{
	auto id = Identifier(cd.uri);

	for (const auto& item : items)
	{
		if (auto n = item(cd))
		{
			if (createdObjects.addIfNotAlreadyThere(n.get()))
				n->registerCallbacks();
			return n;
		}
	}

	return nullptr;
}

var SnexCallableObjectBase::call(const Identifier& id, const var::NativeFunctionArgs& a) const
{
	for (const auto& p : functionMap)
	{
		if (p.first == id)
			return p.second.call(a);
	}
	
	return var();
}

void SnexCallableObjectBase::addRuntimeCallable(const Identifier& id, const Callable& f)
{
	runtimeCallables.push_back({ id, f });
}

void SnexCallableObjectBase::clearRuntimeCallables()
{
	runtimeCallables.clear();
}

void SnexCallableObjectBase::setExternalDataHolder(ExternalDataHolder* holder)
{
	jassert(holder != this);
	externalDataSource = holder != this ? holder : nullptr;
}

int SnexCallableObjectBase::getNumDataObjects(ExternalData::DataType type) const
{
	if (auto holder = externalDataSource.get())
		return holder->getNumDataObjects(type);

	return 0;
}

Table* SnexCallableObjectBase::getTable(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getTable(index);

	return nullptr;
}

SliderPackData* SnexCallableObjectBase::getSliderPack(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getSliderPack(index);

	return nullptr;
}

MultiChannelAudioBuffer* SnexCallableObjectBase::getAudioFile(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getAudioFile(index);

	return nullptr;
}

FilterDataObject* SnexCallableObjectBase::getFilterData(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getFilterData(index);

	return nullptr;
}

SimpleRingBuffer* SnexCallableObjectBase::getDisplayBuffer(int index)
{
	if (auto holder = externalDataSource.get())
		return holder->getDisplayBuffer(index);

	return nullptr;
}

bool SnexCallableObjectBase::removeDataObject(ExternalData::DataType type, int index)
{
	if (auto holder = externalDataSource.get())
		return holder->removeDataObject(type, index);

	return false;
}

void SnexCallableObjectBase::linkTo(ExternalData::DataType type, ExternalDataHolder& src, int srcIndex, int dstIndex)
{
	if (auto holder = externalDataSource.get())
		holder->linkTo(type, src, srcIndex, dstIndex);
}

} // namespace snex


