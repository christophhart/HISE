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

#include "snex_LanguageServer.h"
#include "../../../hi_snex/snex_cli/snex_TestSignalGenerator.h"
#include "../../../hi_snex/snex_cli/snex_CommandLineHelpers.h"
#include "snex_ProtocolTransport.cpp"
#include "snex_LspDocument.cpp"
#include "snex_LspCompletion.cpp"
#include "snex_LspNavigation.cpp"
#include "snex_LanguageServer.cpp"
#include "snex_ApiExport.cpp"
#if JUCE_DEBUG && HISE_INCLUDE_SNEX_API_DOCS && HISE_INCLUDE_SCRIPTNODE_DOCS && HISE_INCLUDE_SCRIPTNODE_METADATA
#include "JavadocChecks.cpp"
#endif
#include "../../../hi_snex/snex_cli/snex_Cli.cpp"
#if !JUCE_DEBUG && (JUCE_MAC || JUCE_WINDOWS)
#include "InstanceBenchmark.cpp"
#endif

using namespace juce;
using namespace hise;

namespace snex
{
// The IDE supplies its own factory. The standalone compiler has no project DLL.
std::unique_ptr<SnexCallableObjectBase::Factory> SnexCallableObjectBase::Holder::getSnexCallableObjectFactory()
{
	return {};
}
}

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

#if !JUCE_DEBUG && (JUCE_MAC || JUCE_WINDOWS)
	if (tokens.size() == 3 && tokens[0] == "--benchmark-instances")
		return shutdownMessageLoop(snex::instanceBenchmark::run(tokens[1], tokens[2]));
#endif

	if (tokens.contains("--lsp"))
	{
		if (tokens.size() != 1)
		{
			std::fputs("--lsp must be used alone\n", stderr);
			return 1;
		}
		return snex::cli::LanguageServer().run();
	}

#if HISE_INCLUDE_SNEX_API_DOCS
#if JUCE_DEBUG && HISE_INCLUDE_SCRIPTNODE_DOCS && HISE_INCLUDE_SCRIPTNODE_METADATA
	if (tokens[0] == "--test-javadoc" && tokens.size() <= 2)
	{
		auto path = tokens.size() == 2 ? tokens[1] : String("tools/snex_compiler/Builds/JavadocFixture.bin");
		return snex::cli::testJavadoc(File::getCurrentWorkingDirectory().getChildFile(path));
	}
#endif
	if (!tokens.isEmpty() && tokens[0] == "--export-api")
		return snex::cli::ApiExport::run(tokens);
#endif

	const auto result = snex::cli::perform(tokens);
	std::cout << result.consoleOutput;
	std::cerr << result.errorOutput;
	return shutdownMessageLoop(result.exitCode);
}


