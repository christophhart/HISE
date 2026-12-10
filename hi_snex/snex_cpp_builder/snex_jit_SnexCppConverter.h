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

#pragma once

namespace snex
{
namespace cppgen
{
/** Converts SNEX source into C++ source without changing identifiers or comments. */
class SnexCppConverter: public UriErrorLogger
{
public:
	SnexCppConverter(const UriLocation& baseLocation, const juce::String& source);

	String createCode() const;

	std::pair<UriError, MemoryBlock> createSnob(const StringArray& optimizations, int numChannels = 2);
	void setCodeTransformers(const jit::CodeTransformer::List& list) { transformers = list; }

	String getUriProcessorId() const override { return baseLocation.processorId; }
	std::pair<bool, String> getUriContent(const String& uri) const override;

	void handleAsyncUpdate() override {};

	void setRuntimeCallables(const SnexCallableObjectBase::RuntimeCallableList& list);

private:

	SnexCallableObjectBase::RuntimeCallableList runtimeCallables;
	jit::CodeTransformer::List transformers;

	UriLocation baseLocation;
	String source;
};
}
}
