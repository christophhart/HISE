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

#include "../JuceLibraryCode/JuceHeader.h"

#include "snex_TestSignalGenerator.h"
#include "snex_CommandLineHelpers.h"
#include "snex_CommandLineRunner.h"
#include "snex_TestSignalGenerator.cpp"
#include "snex_CommandLineHelpers.cpp"
#include "snex_CommandLineRunner.cpp"

using namespace juce;
using namespace hise;

/** Big fat problems:

- MIR function signature only being specialised on overload means that the resolver doesn't work with a single defined function
- remove the entire Console class, fucks up the SNOB backend

- throw scriptnode errors at channel mismatch, no frame availability, check all other scriptnode error types

*/

int shutdownMessageLoop(int errorCode)
{
	if (auto mm = MessageManager::getInstanceWithoutCreating())
	{
		mm->runDispatchLoopUntil(30);
		mm->stopDispatchLoop();
		MessageManager::deleteInstance();
	}

	return errorCode;
}

int main(int argc, char* argv[])
{
	StringArray tokens;
	for (int i = 1; i < argc; ++i)
		tokens.add(String::fromUTF8(argv[i]));

	tokens.trim();
	tokens.removeEmptyStrings();
	tokens.removeDuplicates(true);

	auto actions = std::make_unique<snex::cli::CommandLineRunner>();
	
	if (auto error = actions->parse(tokens))
	{
		actions = nullptr;
		return shutdownMessageLoop(error);
	}

	auto returnCode = actions->perform();
	actions = nullptr;
	return shutdownMessageLoop(returnCode);
}


