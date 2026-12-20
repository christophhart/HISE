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

namespace snex {
namespace cppgen {
using namespace juce;

class SnexSessionExporter
{
public:

	SnexSessionExporter() = default;

	struct CppCodeCollection
	{
		struct Item
		{
			String filePathUri;
			String classId;
			String content;
		};

		Result result = Result::ok();
		std::pair<String, String> includeFile;
		std::vector<Item> generatedFiles;

		String dump() const;

		bool writeToFiles(const File& baseDirectory) const;
	};

	CppCodeCollection createCppCode(ReferenceCountedArray<SnexSession>& list);

private:
	Result generate(SnexSession& session, CppCodeCollection::Item& item) const;
};

}
}
