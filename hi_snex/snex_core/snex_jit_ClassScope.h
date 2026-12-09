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

#pragma once

namespace snex {
namespace jit {
using namespace juce;
USE_ASMJIT_NAMESPACE;




class ClassScope : public BaseScope
{
public:

	ClassScope(BaseScope* parent, const NamespacedIdentifier& id, ComplexType::Ptr typePtr_) :
		BaseScope(id, parent),
		typePtr(typePtr_.get())
	{
		jassert(id.isValid() == (typePtr != nullptr));

		if (auto gs = dynamic_cast<GlobalScope*>(parent))
		{
			gs->setCurrentClassScope(this);

			runtime = new AsmJitRuntime();
			rootData = new RootClassData();
		}
		else
			jassert(typePtr != nullptr);

		if (id.isValid())
			scopeType = BaseScope::Class;

		jassert(scopeType == BaseScope::Class);
	};

	bool isRootClass()
	{
		auto isRoot = getParent()->getScopeType() == BaseScope::Global;
		jassert(isRoot == (typePtr == nullptr));
		return isRoot;
	}

	ClassScope* getRootClass()
	{
		if (isRootClass())
			return this;

        BaseScope* c = this;

		while (c->getParent()->getScopeType() != BaseScope::Global)
			c = c->getParent();

		auto rs = dynamic_cast<ClassScope*>(c);
		jassert(rs != nullptr);

		return rs;
	}

	

	ScopedPointer<AsmJitRuntime> runtime;
	ReferenceCountedObjectPtr<RootClassData> rootData;
	ComplexType::WeakPtr typePtr;
	NamespaceHandler* handler = nullptr;

	Array<NamespacedIdentifier> rootNamespaceIds;

	struct LocalVariableInfo
	{
		bool isParameter;
		Symbol id;
		Types::ID type;
	};

private:

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClassScope);
};

}
}
