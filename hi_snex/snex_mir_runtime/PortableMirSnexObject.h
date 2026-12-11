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

#pragma once

namespace snex {
namespace mir_runtime {
using namespace juce;
using namespace hise;

struct PortableMirSnexObject : public SnexCallableObjectBase
{
	PortableMirSnexObject(const MemoryBlock& mb, const Identifier& instanceId, int numChannels_);

	void finaliseRuntimeCallables() override;

	void setEnableDebugCalls(bool shouldBeEnabled)
	{
		instance.setEnableDebugCalls(shouldBeEnabled);
	}

	void registerCallbacks() override;

	struct Factory : public CompilerFactory
	{
		Factory(const StringArray& o) :
		  CompilerFactory(o)
		{};

		void registerTypes() override;

		Result addSourceToCompile(const UriLocation::WithExpression& baseLocation, const String& source, int numChannels);
		void setCodeTransformers(const jit::CodeTransformer::List& list) { transformers = list; }

		std::pair<bool, String> createCppCode(const UriLocation::WithExpression& url) const override;

		Result registerSnob(const UriLocation::WithExpression& baseLocation, const MemoryBlock& mb, int numChannels);

		Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("snob"); }

	private:

		struct Item : public ReferenceCountedObject
		{
			SnexCallableObjectBase::Ptr create(const SnexCallableObjectBase::CreateData& cd) const;

			UriLocation::WithExpression baseLocation;
			mir_runtime::PortableMirArtifact::Metadata metadata;
			MemoryBlock mb;
			int numChannels;
		};

		ReferenceCountedArray<Item> snobItems;
		jit::CodeTransformer::List transformers;
	};

	MemoryBlock getSnobData() const { return snobData; }

	PolyHandler* getPolyHandler() override { return &polyHandler; }

private:

	PolyHandler polyHandler;
	int numChannels = 2;
	MemoryBlock snobData;
	Result r;
	snex::mir_runtime::PortableMirRuntime instance;
};

} // namespace mir_runtime
} // namespace snex
