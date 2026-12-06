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

namespace snex
{
namespace cppgen
{
SnexCppConverter::SnexCppConverter(const juce::String& source_) :
	source(source_)
{}

juce::String SnexCppConverter::createCode() const
{
	juce::String result;
	jit::ParserHelpers::TokenIterator tokens(source);
	auto cursor = source.getCharPointer();

	while (!tokens.isEOF())
	{
		auto start = tokens.location.location;
		auto end = tokens.p;

		// Copy the source between tokens verbatim, including comments and whitespace.
		result << juce::String(cursor, start);
		result << (tokens.currentType == JitTokens::bool_ ? juce::String("int") : juce::String(start, end));

		cursor = end;
		tokens.skip();
	}

	result << juce::String(cursor, tokens.p);
	return result;
}
}
}
