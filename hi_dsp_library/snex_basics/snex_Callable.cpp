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
			createdObjects.add(n.get());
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

} // namespace snex


