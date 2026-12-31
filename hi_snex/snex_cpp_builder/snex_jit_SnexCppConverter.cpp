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

juce::String SnexCppConverter::createCode(const std::map<String, StringArray>& enums) const
{
	juce::String result;
	auto emitParameters = [&](const String& owner)
	{
		const auto it = enums.find(owner);
		if (it == enums.end()) return;
		result << "struct Parameters { ";
		int index = 0;
		for (const auto& name : it->second) result << "static constexpr int " << name << " = " << index++ << "; ";
		result << "static constexpr int NumParameters = " << index << "; };\n";
	};
	emitParameters({});
	jit::ParserHelpers::TokenIterator tokens(source);
	auto cursor = source.getCharPointer();

	while (!tokens.isEOF())
	{
		auto start = tokens.location.location;
		auto end = tokens.p;

		// Copy the source between tokens verbatim, including comments and whitespace.
		result << juce::String(cursor, start);
		// The include scan expands SNEX_NODE and friends into compiler-only property statements.
		// Their values are already in the session metadata, not part of the node's C++ body.
		if (tokens.currentType == JitTokens::__internal_property)
		{
			tokens.skip();
			if (tokens.matchIf(JitTokens::openParen) && tokens.currentValue.toString() == "SnexNodeId")
			{
				tokens.skip();
				if (tokens.matchIf(JitTokens::comma)) emitParameters(tokens.currentValue.toString());
			}
			while (!tokens.isEOF() && tokens.currentType != JitTokens::semicolon)
				tokens.skip();
			cursor = tokens.p;
			if (!tokens.isEOF())
				tokens.skip();
			continue;
		}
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

#if HISE_INCLUDE_GRAPH_PREPROCESSOR && HISE_INCLUDE_SNOB
void SnexCppConverter::prepareGraphNode(SnexCallableObjectBase::CreateData& cd, const scriptnode::metadata::Node& node)
{
	cd.context = SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode;
	cd.parameters.clear();
	cd.parameterUnits.clear();
	for (const auto& parameter : node.parameters)
	{
		cd.parameters.push_back(parameter.info);
		cd.parameterUnits.add(scriptnode::metadata::unitName(parameter.unit));
	}
}

std::pair<UriError, MemoryBlock> SnexCppConverter::createGraphSnob(SnexCallableObjectBase::CreateData cd,
                                                                 const String& source,
                                                                 const scriptnode::metadata::Node& node)
{
	prepareGraphNode(cd, node);
	auto provider = std::make_unique<SnexSession::RawStringProvider>(source, cd.getUri(), Identifier(cd.getInstanceId()));
	SnexCppConverter converter(cd, std::move(provider));
	return converter.createSnob();
}
#endif

std::pair<UriError, MemoryBlock> SnexCppConverter::createSnob()
{
#if HISE_INCLUDE_SNOB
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
	gs.projectNodes = cd.projectNodes;
	gs.setPreprocessorDefinitions(cd.preprocessors);

	auto transformers = ScriptnodeCallbacks::createCodeTransformers(cd);

	for (auto transformer : transformers)
		gs.registerCodeTransformer(transformer);

	for (auto o : cd.optimizations)
		gs.addOptimization(o);

	gs.setUriClasses(this, nullptr, getBaseLocation());
	
	Preprocessor::PreparedSource prepared;
	bool snexExclusive = false;
	String specialized;
	StringArray libraryList;
	NamespaceHandler::ParameterEnums enums;
	try
	{
		UriErrorLogger::SimpleProfiler sp("SNOB source preparation");
		Preprocessor authoring(s.code);
		authoring.setCurrentFileName(cd.getUri());
		if (auto r = authoring.prepareForSnob(gs.getPreprocessorDefinitions(), prepared); r.failed())
			return { UriError::fromResult(r, this), MemoryBlock() };
		snexExclusive = authoring.isSnexExclusive();
		if (auto r = prepared.specialize(cd.preprocessors, specialized, libraryList); r.failed())
			return { UriError::fromResult(r, this), MemoryBlock() };
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		if (s.code.contains("#parameters") || s.code.contains("#graph"))
		{
			s.sourceLines = cd.sourceLines;
			Preprocessor scan(s.code);
			scan.setCurrentFileName(cd.getUri());
			scan.setIncludableLibraryNamespaces(SnexObjectDatabase::getAvailableLibraryList());
			scan.addDefinitionsFromScope(gs.getPreprocessorDefinitions());
			String processed;
			auto report = Diagnostics::prepare(s, scan, processed, true);
			if (!report->rootScope) return { report->errors.getFirst(), MemoryBlock() };
			for (const auto& issue : report->blockIssues)
				if (issue.errorType == UriError::Error) return { issue, MemoryBlock() };
			enums = report->parameterEnums;
		}
#endif
		if (!transformers.isEmpty())
		{
			Compiler transformer(gs);
			transformer.getNamespaceHandler().parameterEnums = enums;
			transformer.sourceLibraries = libraryList;
			// Scriptnode transformers append wrappers. Preserve deferred RUNTIME_ branches in the payload.
			const auto original = specialized;
			gs.transformPreparedCode(transformer, specialized);
			if (!specialized.startsWith(original))
				return { UriError::fail("SNOB wrappers must append to the prepared source"), MemoryBlock() };
			prepared.code << specialized.substring(original.length());
		}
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

	// The scope borrows these classes during compilation and SNOB export.
	auto callableClasses = gs.addRuntimeCallables(runtimeCallables);
	Compiler c(gs);
	c.setContext(cd.context, snexExclusive);
	c.setLinkedNamespaces(cd.linkedNamespaces);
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

	c.getNamespaceHandler().parameterEnums = std::move(enums);
	UriLocationBuilder::Ptr locations;
	if (!cd.sourceLines.empty())
	{
		locations = new UriLocationBuilder(specialized, specialized);
		locations->sourceLines = cd.sourceLines;
	}
	auto obj = c.compilePreprocessedCode(specialized, locations);

	if (!c.getCompileResult().wasOk())
	{
		auto e = logger.errors.getFirst();

		if (e.wasOk())
			e = UriError::fromResult(c.getCompileResult(), this);

		return {e , MemoryBlock() };
	}

	MemoryBlock output;

	UriErrorLogger::SimpleProfiler exportTimer("SNOB export");
	auto ok = snex::snob::Exporter::write(c, obj, source, cd.optimizations,
	                                                       libraryList, s.numChannels, output, runtimeCallables,
	                                                       cd.preprocessors, cd.parameters,
	                                                       prepared.code, prepared.runtimeIds, cd.parameterUnits);

	if (ok.wasOk())
		return { UriError::ok(), output };
	else
		return { UriError::fromResult(ok, this), MemoryBlock() };
#else
	return { UriError::fail("SNOB export requires HISE_INCLUDE_SNOB=1"), MemoryBlock() };
#endif
}

}
}
