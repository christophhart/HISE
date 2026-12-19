#include "snex_jit_SnexCppConverter.h"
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
namespace cppgen {


SnexCppConverter::SnexCppConverter(const SnexCallableObjectBase::CreateData& cd_, std::unique_ptr<SnexSession::CodeProvider>&& cp_):
  cd(cd_),
  cp(std::move(cp_)),
  source(cp != nullptr ? cp->getContent(cd.getUri()).second : cd.getCodeFromFileUri())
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

std::pair<bool, String> SnexCppConverter::getUriContent(const String& uri) const
{
	if (uri == cd.getUri())
		return { true, source };
	else
		return { false, String() };
}

void SnexCppConverter::setRuntimeCallables(const SnexCallableObjectBase::RuntimeCallableList& list)
{
	runtimeCallables = list;
}

std::pair<UriError, MemoryBlock> SnexCppConverter::createSnob()
{
#if HISE_MINIMAL_SNEX_RUNTIME
	Diagnostics::Source s;
	s.code = source;
	s.baseLocation = getBaseLocation();
	s.numChannels = cd.numChannels;

	struct SimpleLogger : public UriErrorLogger::Listener
	{
		void onError(const UriError& e, int numOccurrences) override
		{
			if (e.errorType == UriError::Info)
				return;

			errors.add(e);
		}
		void onClear(SourceType s) override {};

		Array<UriError> errors;
	} logger;

	addListener(&logger, false);

	GlobalScope gs;
	gs.setPreprocessorDefinitions(cd.preprocessors);

	auto transformers = ScriptnodeCallbacks::createCodeTransformers(cd);

	for (auto transformer : transformers)
		gs.registerCodeTransformer(transformer);

	for (auto o : cd.optimizations)
		gs.addOptimization(o);

	gs.setUriClasses(this, nullptr, getBaseLocation());
	
	Preprocessor::PreparedSource prepared;
	String specialized;
	StringArray libraryList;
	try
	{
		UriErrorLogger::SimpleProfiler sp("SNOB source preparation");
		if (!transformers.isEmpty())
		{
			Compiler transformer(gs);
			gs.transformCode(transformer, s.code);
		}
		Preprocessor authoring(s.code);
		if (auto r = authoring.prepareForSnob(gs.getPreprocessorDefinitions(), prepared); r.failed())
			return { UriError::fromResult(r, this), MemoryBlock() };
		if (auto r = prepared.specialize(cd.preprocessors, specialized, libraryList); r.failed())
			return { UriError::fromResult(r, this), MemoryBlock() };
	}
	catch (UriError& e)
	{
		return { e, MemoryBlock() };
	}

	if (!runtimeCallables.empty())
	{
		Preprocessor pp(specialized);
		pp.setAvailableRuntimeMethods(runtimeCallables);
		pp.process();
		runtimeCallables = pp.getUsedRuntimeMethods();
	}

	// The scope borrows these classes during compilation and portable export.
	auto callableClasses = gs.addRuntimeCallables(runtimeCallables);
	Compiler c(gs);
	c.setUriErrorLogger(this, getBaseLocation());
	c.setUseInterpreter(false);

	try
	{
		UriErrorLogger::SimpleProfiler sp("registering libraries");
		auto libraries = SnexObjectDatabase::resolveLibraries(c, cd.numChannels, libraryList);

		SnexObjectDatabase::registerObjects(c, cd.numChannels, libraries);
	}
	catch (UriError& e)
	{
		e.sourceType = UriError::SourceType::Include;
		return { e, MemoryBlock() };
	}

	auto obj = c.compilePreprocessedCode(specialized);

	if (!c.getCompileResult().wasOk())
	{
		auto e = logger.errors.getFirst();

		if (e.wasOk())
			e = UriError::fromResult(c.getCompileResult(), this);

		return {e , MemoryBlock() };
	}

	MemoryBlock output;

	UriErrorLogger::SimpleProfiler exportTimer("SNOB export");
	auto ok = snex::mir_runtime::PortableMirExporter::write(c, obj, source, cd.optimizations,
	                                                       libraryList, s.numChannels, output, runtimeCallables,
	                                                       cd.preprocessors, cd.parameters,
	                                                       prepared.code, prepared.runtimeIds);

	if (ok.wasOk())
		return { UriError::ok(), output };
	else
		return { UriError::fromResult(ok, this), MemoryBlock() };
#else
	return { UriError::fail("The portable MIR runtime is not available"), MemoryBlock() };
#endif
}

}
}
