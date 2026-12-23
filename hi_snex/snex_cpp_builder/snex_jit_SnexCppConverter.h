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
	SnexCppConverter(const SnexCallableObjectBase::CreateData& cd_, std::unique_ptr<SnexSession::CodeProvider>&& cp);

	String createCode(const std::map<String, StringArray>& enums = {}) const;

	std::pair<UriError, MemoryBlock> createSnob();
#if HISE_INCLUDE_GRAPH_PREPROCESSOR && HISE_INCLUDE_SNOB
#if HISE_DSL_EXPERIMENTAL
	static void prepareGraphNode(SnexCallableObjectBase::CreateData& cd, const scriptnode::metadata::Node& node);
#endif
	/** Compile one imported type from a mixed source with its graph blocks masked. */
	static std::pair<UriError, MemoryBlock> createGraphSnob(SnexCallableObjectBase::CreateData cd,
	                                                       const String& source, const scriptnode::metadata::Node& node);
#endif
	

	String getUriProcessorId() const override { return cd.getProcessorId(); }
	std::pair<bool, String> getUriContent(const String& uri) const override;

	void handleAsyncUpdate() override {};

	void setRuntimeCallables(const SnexCallableObjectBase::RuntimeCallableList& list);

private:

	UriLocation getBaseLocation() const { return cd.url.second; }

	const SnexCallableObjectBase::CreateData cd;
	std::unique_ptr<SnexSession::CodeProvider> cp;
	String source;

	SnexCallableObjectBase::RuntimeCallableList runtimeCallables;
};
}
}
