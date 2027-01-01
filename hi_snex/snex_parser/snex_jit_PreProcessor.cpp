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


namespace snex {
namespace jit {
using namespace juce;

using String = juce::String;

struct Preprocessor::TextBlock
{
	TextBlock(String::CharPointerType program_, String::CharPointerType start_);;

	bool isPreprocessorDirective() const;

	void processError(ParserHelpers::Error& e)
	{
		if (e.location.program != program)
		{
			// CharPointer arithmetic advances by code points, but pointer subtraction counts storage units.
			const int delta = (int)CharacterFunctions::lengthUpTo(e.location.program, e.location.location);

			e.location.location = originalLocation + (isPreprocessorDirective() ? String(blockType).length() : 0) + delta;
			e.location.program = program;
		}
	}

	ParserHelpers::TokenIterator createParser();

	const String& parserSource()
	{
		if (processedCode.isEmpty()) setProcessedCode(toString());
		return processedCode;
	}

	bool is(Token t) const
	{
		return blockType == t;
	}

	void setLineRange(int startLine, int endLine)
	{
		lineRange = { startLine, jmax(startLine + 1, endLine) };
	}

	int getCharNumber() const
	{
		return (int)CharacterFunctions::lengthUpTo(program, originalLocation);
	}

	Range<int> getLineRange() const
	{
		return lineRange;
	}

	DEBUG_ONLY(std::string debugString);

	void flush(String::CharPointerType location);
	String toString() const;

	void replaceWithEmptyLines()
	{
		if (cleaned)
			return;

		// Preserve the existing directive padding and one output character per source code point.
		const size_t padding = isPreprocessorDirective() ? sizeof(blockType) : 0;
		std::string blank(padding + length, ' ');
		auto ptr = start;

		for (size_t i = padding; i < blank.size(); ++i)
			if (ptr.getAndAdvance() == '\n')
				blank[i] = '\n';

		setProcessedCode(String(blank));
		cleaned = true;
	}

	String subString(String::CharPointerType location) const;

	String::CharPointerType getStart() const { return start; }
	String::CharPointerType getEnd() const;

	void throwError(const String& e);

	void setProcessedCode(const String& newCode)
	{
		processedCode = newCode;
		start = processedCode.getCharPointer();
		length = processedCode.length();
	}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	void emitCode(const String& text)
	{
		blockType = PreprocessorTokens::code_;
		cleaned = false;
		setProcessedCode(text);
	}

	int originalLength = 0;
	Array<int> graphIndices;
	void trackGraphSource()
	{
		const int offset = getCharNumber();
		graphIndices.ensureStorageAllocated((int)length + 1);
		for (int i = 0; i <= (int)length; ++i)
			graphIndices.add(offset + i);
	}
#endif

	bool replace(String::CharPointerType startRep, String::CharPointerType endRep, const String& newText)
	{
		jassert(startRep < getEnd());

		// Copy whole character ranges instead of finding the string end on every append.
		String newCode(start, startRep);
		const auto replacement = newText.trim();
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		if (!graphIndices.isEmpty())
		{
			const int index = newCode.length();
			const int original = graphIndices[index];
			graphIndices.removeRange(index, (int)CharacterFunctions::lengthUpTo(startRep, endRep));
			graphIndices.insertMultiple(index, original, replacement.length());
		}
#endif
		newCode << replacement << String(endRep, getEnd());

		setProcessedCode(newCode);
		return false;
	}

private:

	void parseBlockStart();

	bool parseIfToken(Token t) const;

	Token blockType = "";
	String::CharPointerType originalLocation;
	String::CharPointerType start;
	String::CharPointerType program;
	size_t length = 0;

	String processedCode;

	Range<int> lineRange;
	bool cleaned = false;

};

Preprocessor::TextBlock::TextBlock(String::CharPointerType program_, String::CharPointerType start_) :
	start(start_),
	program(program_),
	originalLocation(start_)
{

}


bool Preprocessor::TextBlock::parseIfToken(Token t) const
{
	if (!isPreprocessorDirective())
		return false;

	return toString().startsWith(t);

}

bool Preprocessor::TextBlock::isPreprocessorDirective() const
{
	return blockType != PreprocessorTokens::code_;
}

snex::jit::ParserHelpers::TokenIterator Preprocessor::TextBlock::createParser()
{
	return ParserHelpers::TokenIterator(parserSource());
}

void Preprocessor::TextBlock::parseBlockStart()
{
	if (*start == '#')
	{
#define MATCH_TOKEN(x) if (parseIfToken(x)) blockType = x;
		MATCH_TOKEN(PreprocessorTokens::define_);
		MATCH_TOKEN(PreprocessorTokens::pragma_);
		MATCH_TOKEN(PreprocessorTokens::include_);
		MATCH_TOKEN(PreprocessorTokens::elif_);
		MATCH_TOKEN(PreprocessorTokens::if_);
		MATCH_TOKEN(PreprocessorTokens::else_);
		MATCH_TOKEN(PreprocessorTokens::endif_);
		MATCH_TOKEN(PreprocessorTokens::undef_);
        MATCH_TOKEN(PreprocessorTokens::error_);
#undef MATCH_TOKEN
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		for (auto marker : { PreprocessorTokens::graph_, PreprocessorTokens::endGraph_,
		                     PreprocessorTokens::parameters_, PreprocessorTokens::endParameters_,
		                     PreprocessorTokens::lib_, PreprocessorTokens::endLib_,
		                     PreprocessorTokens::test_, PreprocessorTokens::endTest_ })
		{
			if (!parseIfToken(marker)) continue;
			auto prefix = originalLocation;
			while (prefix > program)
			{
				auto prev = prefix;
				if (*--prev == '\n') break;
				prefix = prev;
			}
			if (String(prefix, originalLocation).trim().isNotEmpty() ||
				(marker != PreprocessorTokens::parameters_ && marker != PreprocessorTokens::graph_ &&
			     marker != PreprocessorTokens::lib_ && Preprocessor::stripComments(toString()).trim() != marker))
				throwError("Expected standalone " + String(marker));
			blockType = marker;
		}
#endif

		auto tokenLength = String(blockType).length();

		start += tokenLength;
		length -= tokenLength;

		auto s = toString();

		if (s.containsChar('\\'))
		{
			s = s.removeCharacters("\\");
			setProcessedCode(s);
		}
	}
	else
		blockType = PreprocessorTokens::code_;
}

void Preprocessor::TextBlock::flush(String::CharPointerType location)
{
	length = CharacterFunctions::lengthUpTo(start, location);
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	originalLength = (int)length;
#endif
	DEBUG_ONLY(debugString = toString().toStdString());

	parseBlockStart();
}

String Preprocessor::TextBlock::toString() const
{
	return { start, length };
}

String Preprocessor::TextBlock::subString(String::CharPointerType location) const
{
	if (*location)
	{
		jassert(location < getEnd());
		auto end = start + (int)length;
		return { location, end };
	}

	return {};
}

String::CharPointerType Preprocessor::TextBlock::getEnd() const
{
	return start + (int)length;
}

void Preprocessor::TextBlock::throwError(const String& error)
{
	ParserHelpers::CodeLocation l(originalLocation, program);
	ParserHelpers::Error e(l);
	e.errorMessage = error;
	throw e;
}

Preprocessor::Preprocessor(const juce::String& code_) :
	code(code_),
	r(Result::ok())
{

}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
String Preprocessor::sourceWithoutTests() const
{
	if (testRanges.empty()) return code;
	String result;
	int offset = 0;
	for (const auto& range : testRanges)
	{
		result << code.substring(offset, range.getStart());
		for (auto c : code.substring(range.getStart(), range.getEnd()))
			result << (c == '\n' || c == '\r' ? (char)c : ' ');
		offset = range.getEnd();
	}
	return result + code.substring(offset);
}

String Preprocessor::sourceWithoutGraphs() const
{
	String result;
	int offset = 0;
	for (const auto& range : graphRanges)
	{
		result << code.substring(offset, range.getStart());
		// Keep the body visible as inactive code. Pad both directives (including any <Name>)
		// so the virtual document and the original have identical character offsets.
		const auto start = range.getStart();
		const auto body = code.indexOfAnyOf("\r\n", start);
		const auto end = range.getEnd() - String(PreprocessorTokens::endGraph_).length();
		result << String("#if 0").paddedRight(' ', body - start)
		       << code.substring(body, end) << String("#endif").paddedRight(' ', range.getEnd() - end);
		offset = range.getEnd();
	}
	return result + code.substring(offset);
}
#endif

String Preprocessor::stripComments(const String& source)
{
	// Keep token separation and line numbers. Quoted paths and escaped quotes are not comments.
	auto p = source.getCharPointer();
	auto start = p;
	String result;
	while (!p.isEmpty())
	{
		if (*p == '"' || *p == '\'')
		{
			const auto quote = p.getAndAdvance();
			while (!p.isEmpty())
			{
				const auto ch = p.getAndAdvance();
				if (ch == quote)
					break;
				if (ch == '\\' && !p.isEmpty())
					++p;
			}
		}
		else if (*p == '/' && (p[1] == '/' || p[1] == '*'))
		{
			result << String(start, p) << ' ';
			const bool multi = p[1] == '*';
			p += 2;
			while (!p.isEmpty())
			{
				if (multi && *p == '*' && p[1] == '/')
				{
					p += 2;
					break;
				}
				if (*p == '\n')
				{
					if (!multi)
						break;
					result << '\n';
				}
				++p;
			}
			start = p;
		}
		else
			++p;
	}
	return result << String(start, p);
}

StringArray Preprocessor::projectNodeIds()
{
	StringArray ids;
	if (!code.contains("project")) return ids;
	auto blocks = parseTextBlocks();
	for (auto* block : blocks)
	{
		if (block->isPreprocessorDirective()) continue;
		const auto text = block->toString();
		ParserHelpers::TokenIterator token(text);
		while (!token.isEOF())
		{
			const bool project = token.currentType == JitTokens::identifier &&
			                     String(token.location.location, token.p) == "project";
			token.skip();
			if (!project || token.currentType != JitTokens::double_colon) continue;
			token.skip();
			if (token.currentType != JitTokens::identifier) continue;
			const String id(token.location.location, token.p);
			token.skip();
			// Only voice-templated nodes are dependencies, not e.g. project::helper().
			if (token.currentType == JitTokens::lessThan) ids.addIfNotAlreadyThere(id);
		}
	}
	return ids;
}

Result Preprocessor::obfuscateVariables(const NamespaceHandler& symbols, String& output)
{
	// Use one injective mapping for the entire translation unit. Identical spellings keep
	// shadowing each other. Do not guess the receiver type for qualified member accesses.
	std::set<String> variables, reserved, used;
	symbols.collectVariableNames(variables, reserved);
	struct Occurrence
	{
		String::CharPointerType begin, end;
		String name;
	};
	std::vector<Occurrence> occurrences;
	auto blocks = parseTextBlocks();
	for (auto* b : blocks)
	{
		if (b->isPreprocessorDirective())
			continue;
		const auto text = b->toString();
		try
		{
			ParserHelpers::TokenIterator t(text);
			auto cursor = text.getCharPointer();
			auto original = b->getStart();
			String previous, previous2;
			while (!t.isEOF())
			{
				const auto begin = t.location.location;
				const String spelling(begin, t.p);
				const bool identifier = t.currentType == JitTokens::identifier;
				const auto end = t.p;
				t.skip();
				if (identifier)
				{
					used.insert(spelling);
					if (spelling.startsWith("RUNTIME_") || previous == "." || previous == "::" ||
					    t.currentType == JitTokens::double_colon || t.currentType == JitTokens::openParen ||
					    previous == "struct" || previous == "using" || previous == "namespace")
						reserved.insert(spelling);
					// Variables in retained but currently inactive branches have no semantic entry yet.
					const auto& type = previous == "&" ? previous2 : previous;
					if (type == "auto" || type == "float" || type == "double" || type == "int" ||
					    type == "bool" || type == "block")
						variables.insert(spelling);
					original += (int)CharacterFunctions::lengthUpTo(cursor, begin);
					occurrences.push_back({ original, original + spelling.length(), spelling });
					cursor = end;
					original = occurrences.back().end;
				}
				previous2 = previous;
				previous = spelling;
			}
		}
		catch (ParserHelpers::Error& e)
		{
			return Result::fail(e.toString());
		}
	}

	MemoryOutputStream bytes;
	auto cursor = code.getCharPointer();
	std::map<String, String> replacements;
	int next = 0;
	for (const auto& token : occurrences)
	{
		if (reserved.count(token.name) || !variables.count(token.name))
			continue;
		auto& replacement = replacements[token.name];
		if (replacement.isEmpty())
		{
			do
				replacement = "v" + String(next++);
			while (used.count(replacement) || reserved.count(replacement));
		}
		bytes << String(cursor, token.begin) << replacement;
		cursor = token.end;
	}
	bytes << String(cursor);
	output = bytes.toUTF8();
	return Result::ok();
}

Result Preprocessor::prepareForSnob(const ExternalPreprocessorDefinition::List& definitions, PreparedSource& output)
{
	using namespace PreprocessorTokens;
	PreparedSource prepared;
	ExternalPreprocessorDefinition::List authoring;
	bool mayDefer = code.contains("RUNTIME_");
	for (const auto& d : definitions)
	{
		if (!d.name.startsWith("RUNTIME_"))
		{
			authoring.add(d);
			mayDefer |= d.value.contains("RUNTIME_");
		}
	}
	addDefinitionsFromScope(authoring);
	setIncludableLibraryNamespaces(SnexObjectDatabase::getAvailableLibraryList());

	// A chain can start with ordinary false branches and become deferred at an #elif.
	// Once an unconditional branch wins, no later branch may enter the artifact.
	struct Branch
	{
		bool parentActive, active = false, taken = false, deferred = false, seenElse = false;
	};
	std::vector<Branch> branches;
	try
	{
		if (!mayDefer)
		{
			prepared.code = stripComments(process());
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
			for (const auto& block : blocksFound)
				if (block.library) return Result::fail("Resolve #lib blocks before SNOB export");
#endif
			for (const auto& lib : getIncludedLibraries())
				prepared.libraries.addIfNotAlreadyThere(lib.second.toString());
			output = std::move(prepared);
			return Result::ok();
		}

		auto blocks = parseTextBlocks();
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		bool inParameters = false;
#endif
		for (auto* block : blocks)
		{
			auto& b = *block;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
			if (b.is(test_) || b.is(endTest_)) continue;
			if (b.is(parameters_)) { inParameters = true; continue; }
			if (b.is(endParameters_)) { inParameters = false; continue; }
			if (inParameters) continue;
#endif
			const bool active = branches.empty() || branches.back().active;
			const bool opening = b.is(if_);
			const bool alternative = b.is(elif_) || b.is(else_);
			if (opening)
				branches.push_back({ active });
			else if ((alternative || b.is(endif_)) && branches.empty())
				b.throwError("Unmatched conditional directive");

			if (b.is(endif_))
			{
				if (branches.back().deferred)
					prepared.code << "\n#endif\n";
				branches.pop_back();
				continue;
			}
			if (opening || alternative)
			{
				auto& branch = branches.back();
				if (branch.seenElse)
					b.throwError("Unexpected directive after #else");
				branch.seenElse = b.is(else_);
				branch.active = false;
				if (!branch.parentActive || branch.taken)
					continue;
			}
			else if (!active)
				continue;

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
			if (b.is(lib_) || b.is(endLib_))
				b.throwError("Resolve #lib blocks before SNOB export");
			if (b.is(graph_) || b.is(endGraph_))
				b.throwError("Expand graph blocks before exporting with deferred RUNTIME_ definitions");
#endif
			const bool deferred = std::any_of(branches.begin(), branches.end(),
			                                  [](const Branch& branch) { return branch.deferred; });
			if (b.is(pragma_))
			{
				if (!branches.empty())
					b.throwError("Place #pragma snexclusive outside conditional branches");
				parsePragma(b);
				continue;
			}
			if (b.is(define_) || b.is(undef_))
			{
				if (deferred)
					b.throwError("Definitions inside RUNTIME_ branches are not supported");
				if (b.toString().trimStart().startsWith("RUNTIME_"))
					b.throwError("RUNTIME_ names are reserved for numeric host definitions");
			}
			if (b.is(error_) && deferred)
			{
				prepared.code << "\n#error " << b.toString().trim() << '\n';
				continue;
			}
			try
			{
				while (!evaluate(b)) {}
				if (b.is(define_))
				{
					parseDefinition(b);
					continue;
				}
				if (b.is(include_))
				{
					parseInclude(b);
					prepared.code << "\n#include " << b.toString().trim() << '\n';
					continue;
				}
				bool runtime = false;
				if (b.toString().contains("RUNTIME_"))
				{
					auto tokens = b.createParser();
					while (!tokens.isEOF())
					{
						if (tokens.currentType == JitTokens::identifier &&
						    tokens.currentValue.toString().startsWith("RUNTIME_"))
						{
							prepared.runtimeIds.addIfNotAlreadyThere(tokens.currentValue.toString());
							runtime = true;
						}
						tokens.skip();
					}
				}
				if (opening || alternative)
				{
					auto& branch = branches.back();
					if (runtime)
					{
						prepared.code << (branch.deferred ? "\n#elif " : "\n#if ") << b.toString().trim() << '\n';
						branch.deferred = true;
						branch.active = true;
					}
					else if (b.is(else_) || parseCondition(b))
					{
						branch.taken = branch.active = true;
						if (branch.deferred)
							prepared.code << "\n#else\n";
					}
				}
				else if (!b.isPreprocessorDirective())
					prepared.code << b.toString() << '\n';
			}
			catch (ParserHelpers::Error& e)
			{
				b.processError(e);
				return Result::fail(e.toString());
			}
		}
		if (!branches.empty())
			return Result::fail("Missing #endif in SNOB source");
		prepared.code = stripComments(prepared.code);
		if (prepared.runtimeIds.isEmpty())
		{
			// Consume includes now so that no preprocessor is needed at load time.
			Preprocessor finalPass(prepared.code);
			finalPass.setIncludableLibraryNamespaces(availableLibraryNamespaces);
			prepared.code = finalPass.process();
			for (const auto& lib : finalPass.getIncludedLibraries())
				prepared.libraries.addIfNotAlreadyThere(lib.second.toString());
		}
	}
	catch (ParserHelpers::Error& e)
	{
		return Result::fail(e.toString());
	}
	output = std::move(prepared);
	return Result::ok();
}

Result Preprocessor::PreparedSource::specialize(const var& values, String& source, StringArray& activeLibraries,
                                               StringArray* effectiveDefinitions) const
{
	if (effectiveDefinitions)
		effectiveDefinitions->clear();
	if (runtimeIds.isEmpty())
	{
		source = code;
		activeLibraries = libraries;
		return Result::ok();
	}

	ExternalPreprocessorDefinition::List definitions;
	for (const auto& id : runtimeIds)
	{
		var value = values.getProperty(Identifier(id), var());
		if (value.isVoid() && id == "RUNTIME_SAMPLE_RATE") value = 44100.0;
		if (value.isVoid() && id == "RUNTIME_MAX_BLOCKSIZE") value = 512;
		if (!(value.isInt() || value.isInt64() || value.isDouble()) || !std::isfinite((double)value))
			return Result::fail("Missing or non-numeric runtime definition: " + id);
		ExternalPreprocessorDefinition d(ExternalPreprocessorDefinition::Type::Definition);
		d.name = id;
		d.value = value.toString();
		if (effectiveDefinitions)
		{
			effectiveDefinitions->add(id);
			effectiveDefinitions->add(d.value);
		}
		definitions.add(d);
	}
	Preprocessor pp(code);
	pp.setIncludableLibraryNamespaces(SnexObjectDatabase::getAvailableLibraryList());
	pp.addDefinitionsFromScope(definitions);
	try
	{
		source = pp.process();
		activeLibraries.clear();
		for (const auto& lib : pp.getIncludedLibraries())
			activeLibraries.addIfNotAlreadyThere(lib.second.toString());
		return Result::ok();
	}
	catch (ParserHelpers::Error& e)
	{
		return Result::fail(e.toString());
	}
}

void Preprocessor::parsePragma(TextBlock& b)
{
	if (stripComments(b.toString()).trim() != "snexclusive")
		b.throwError("Expected #pragma snexclusive");
	snexExclusive = true;
	b.replaceWithEmptyLines();
}

String Preprocessor::process()
{
	snexExclusive = false;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	testRanges.clear();
	hasActiveTestBlock = false;
#endif
	auto blocks = parseTextBlocks();

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	blocksFound.clear();
	graphRanges.clear();
	dslBlockLines.clear();
	Array<TextBlock*> directives;
	TextBlock* blockStart = nullptr;
	TextBlock* suiteStart = nullptr;
	int blockDepth = 0;
	Token expectedEnd = nullptr;
	SourceBlock input;
#endif

	Array<bool> conditions;
	Array<bool> branchTaken;

	for (int i = 0; i < blocks.size(); i++)
	{
		auto& b = *blocks[i];

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		// Check structural boundaries even in skipped branches, but never compile inactive bodies.
		using namespace PreprocessorTokens;
		if (b.is(test_) || b.is(endTest_))
		{
			if (blockStart) b.throwError("Unexpected #test inside DSL block");
			const bool opening = b.is(test_);
			if (opening)
			{
				suiteStart = &b;
				if (!conditions.contains(false)) hasActiveTestBlock = true;
				conditions.add(compileLibrarySuites);
				branchTaken.add(compileLibrarySuites);
				blockDepth = conditions.size();
			}
			else
			{
				if (conditions.size() != blockDepth) b.throwError("Missing #endif before #endtest");
				testRanges.emplace_back(suiteStart->getCharNumber(), b.getCharNumber() + b.originalLength);
				if (conditions.contains(false))
					deactivatedLines.addRange({ suiteStart->getLineRange().getStart(), b.getLineRange().getStart() + 1 });
				conditions.removeLast();
				branchTaken.removeLast();
				suiteStart = nullptr;
			}
			// No wrapper: keep the original line breaks, including collapsed inactive bodies.
			b.emitCode(code.substring(b.getCharNumber(), b.getCharNumber() + b.originalLength));
			b.replaceWithEmptyLines();
			continue;
		}
		if (suiteStart && conditions.size() == blockDepth && (isConditionToken(b) || b.is(endif_)))
			b.throwError("Conditional crosses block boundary before #endtest");
		if (b.is(graph_) || b.is(parameters_) || b.is(lib_))
		{
			if (suiteStart) b.throwError("Unexpected DSL block inside #test");
			if (blockStart) b.throwError("Nested #graph, #parameters or #lib");
			blockStart = &b;
			blockDepth = conditions.size();
			input = {};
			input.parameters = b.is(parameters_);
			input.library = b.is(lib_);
			expectedEnd = input.library ? endLib_ : input.parameters ? endParameters_ : endGraph_;
			input.header = b.getCharNumber();
			auto name = stripComments(b.toString()).trim();
			if (name.isNotEmpty())
			{
				if (!name.startsWithChar('<') || !name.endsWithChar('>')) b.throwError("Expected <Name>");
				input.name = name.substring(1, name.length() - 1).trim();
				if (input.name.isEmpty() || (!CharacterFunctions::isLetter(input.name[0]) && input.name[0] != '_'))
					b.throwError("Invalid block ID");
				for (auto c : input.name)
					if (c != '_' && !CharacterFunctions::isLetterOrDigit(c)) b.throwError("Invalid block ID");
			}
			b.replaceWithEmptyLines();
			continue;
		}
		if (b.is(endGraph_) || b.is(endParameters_) || b.is(endLib_))
		{
			if (!blockStart || !b.is(expectedEnd))
			{
				auto marker = b.is(endLib_) ? endLib_ : b.is(endGraph_) ? endGraph_ : endParameters_;
				b.throwError("Unexpected " + String(marker));
			}
			if (conditions.size() != blockDepth) b.throwError("Missing #endif before block end");
			if (conditionMode)
				dslBlockLines.add({ blockStart->getLineRange().getStart(), b.getLineRange().getStart() + 1 });
			// Also mask inactive graphs: SNOB preparation can defer runtime branches.
			if (b.is(endGraph_))
				graphRanges.emplace_back(input.header, b.getCharNumber() + String(endGraph_).length());
			blockStart = nullptr;
			if (!conditionMode && !conditions.contains(false))
			{
				input.originalIndices.add(b.getCharNumber());
				blocksFound.push_back(std::move(input));
			}
			b.replaceWithEmptyLines();
			continue;
		}
		if (blockStart && conditions.size() == blockDepth && (isConditionToken(b) || b.is(endif_)))
			b.throwError("Conditional crosses block boundary before " + String(expectedEnd));
#endif
		if (conditions.contains(false))
		{
			if (!isConditionToken(b))
			{
				// doesn't matter, always false...
				if (b.is(PreprocessorTokens::if_))
				{
					conditions.add(false);
					branchTaken.add(false);
				}

				bool deactivate = true;

				if (b.is(PreprocessorTokens::endif_))
				{
					conditions.removeLast();
					branchTaken.removeLast();
					deactivate = conditions.contains(false);
				}
				
				if (deactivate)
					deactivatedLines.addRange(b.getLineRange());
					
				b.replaceWithEmptyLines();
				continue;
			}
		}

		try
		{
			if (b.is(PreprocessorTokens::pragma_))
			{
				if (!conditions.isEmpty())
					b.throwError("Place #pragma snexclusive outside conditional branches");
				parsePragma(b);
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
				if (preserveDirectives)
				{
					b.emitCode("#pragma snexclusive\n");
					directives.add(&b);
				}
#endif
				continue;
			}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
			if (librarySource && !blockStart && !conditionMode && !b.isPreprocessorDirective())
				librarySource(b.getCharNumber(), b.toString());

			if (blockStart && !conditionMode && !b.isPreprocessorDirective())
				b.trackGraphSource();
#endif
			auto done = evaluate(b);

			while (!done)
				done = evaluate(b);

			if (b.is(PreprocessorTokens::include_))
			{
				parseInclude(b);
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
				if (preserveDirectives)
				{
					b.emitCode("#include" + b.toString());
					directives.add(&b);
				}
#endif
			}
			else if (b.is(PreprocessorTokens::define_))
				parseDefinition(b);
			else if (b.is(PreprocessorTokens::if_))
			{
				auto value = parseCondition(b);
				conditions.add(value);
				branchTaken.add(value);
			}
			else if (b.is(PreprocessorTokens::elif_))
			{
				if (conditions.isEmpty())
					b.throwError("Can't use #elif without #if");

				auto value = !branchTaken.getLast() && parseCondition(b);
				conditions.set(conditions.size() - 1, value);
				branchTaken.set(branchTaken.size() - 1, branchTaken.getLast() || value);
			}
			else if (b.is(PreprocessorTokens::endif_))
			{
				conditions.removeLast();
				branchTaken.removeLast();
			}
			else if (b.is(PreprocessorTokens::else_))
			{
				if (conditions.isEmpty())
					b.throwError("Can't use #else without #if");

				conditions.set(conditions.size() - 1, !branchTaken.getLast());
				branchTaken.set(branchTaken.size() - 1, true);
			}
			else if(!b.isPreprocessorDirective())
			{
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
				if (blockStart)
				{
					if (!conditionMode)
					{
						input.source << b.toString();
						input.originalIndices.addArray(b.graphIndices, 0, b.graphIndices.size() - 1);
					}
					b.replaceWithEmptyLines();
					continue;
				}
#endif
				if(!availableLibraryNamespaces.isEmpty())
					validateLibraryNamespaceInCode(b);

				if (!availableRuntimeMethods.empty())
					findRuntimeMethodCalls(b);
			}
		}
		catch (ParserHelpers::Error& e)
		{
			if (!conditionMode)
			{
				b.processError(e);
				throw e;
			}
		}
	}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (blockStart) blockStart->throwError("Missing " + String(expectedEnd));
#endif
	if (!conditionMode && !conditions.isEmpty()) 
	{
		ParserHelpers::CodeLocation l(code.getCharPointer() + code.length(), code.getCharPointer());
		ParserHelpers::Error e(l);
		e.errorMessage = "missing #endif";
		throw e;
	}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (preserveDirectives)
	{
		authoringSource = toString(blocks);
		for (auto* b : directives) b->replaceWithEmptyLines();
	}
#endif
	return toString(blocks);
}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
String Preprocessor::linkLibraryTypes(const std::map<String, String>& types, bool qualified)
{
	using namespace PreprocessorTokens;
	auto blocks = parseTextBlocks();
	String result;
	auto cursor = code.getCharPointer();
	bool inDsl = false;

	for (auto* b : blocks)
	{
		if (b->is(endParameters_) || b->is(endGraph_) || b->is(endLib_))
			inDsl = false;

		const bool header = b->is(parameters_) && !qualified;

		if (b->is(parameters_) || b->is(graph_) || b->is(lib_))
			inDsl = true;

		if (!header && (inDsl || b->isPreprocessorDirective()))
			continue;

		const auto text = b->toString();
		ParserHelpers::TokenIterator token(text);
		auto local = text.getCharPointer();
		auto original = b->getStart();
		bool member = false;

		while (!token.isEOF())
		{
			const auto begin = token.location.location;
			const bool identifier = token.currentType == JitTokens::identifier && !member;
			member = token.currentType == JitTokens::double_colon || token.currentType == JitTokens::dot;
			String name(begin, token.p);
			auto end = token.p;
			token.skip();

			if (!identifier)
				continue;

			if (qualified && name.startsWith("HiseLib_"))
				b->throwError("Reserved library implementation identifier");

			while (qualified && token.currentType == JitTokens::double_colon && !types.count(name))
			{
				token.skip();

				if (token.currentType != JitTokens::identifier)
					break;

				name << "::" << String(token.location.location, token.p);
				end = token.p;
				token.skip();
			}

			auto it = types.find(name);

			if (it == types.end())
				continue;

			original += (int)CharacterFunctions::lengthUpTo(local, begin);
			result << String(cursor, original) << it->second;
			// A qualified name can span lines. Keep later diagnostics on their authored lines.
			if (qualified)
				result << String(begin, end).retainCharacters("\n");
			original += (int)CharacterFunctions::lengthUpTo(begin, end);
			local = end;
			cursor = original;
		}
	}

	return result << String(cursor);
}
#endif

void Preprocessor::parseInclude(TextBlock& b)
{
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (libraryInclude)
	{
		const auto path = stripComments(b.toString()).trim();

		if (path.startsWithChar('"') && path.endsWithChar('"') && path.length() > 2
		    && libraryInclude(b.getCharNumber(), path.unquoted(), true))
			return;
	}
#endif
	auto p = b.createParser();

	auto lineNumber = b.getLineRange().getStart()+1;

	p.match(JitTokens::lessThan);
	auto idLocation = p.location;
	auto id = p.parseIdentifier();
	p.match(JitTokens::greaterThan);
	p.match(JitTokens::eof);

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (libraryInclude && libraryInclude(b.getCharNumber(), id.toString(), false))
		return;
#endif

	if (!availableLibraryNamespaces.isEmpty() && !availableLibraryNamespaces.contains(id))
		idLocation.throwError("Can't resolve #include " + id.toString().quoted('`'));

	includeLibraries.add({ lineNumber, id });
}

void Preprocessor::parseDefinition(TextBlock& b)
{
	auto p = b.createParser();

	auto id = NamespacedIdentifier(p.parseIdentifier());

	Item::Ptr newItem;

	if (p.matchIf(JitTokens::openParen))
	{
		Array<Identifier> args;

		while (!p.isEOF() && p.currentType != JitTokens::closeParen)
		{
			args.add(p.parseIdentifier());
			p.matchIf(JitTokens::comma);
		}

		p.match(JitTokens::closeParen);
		
		newItem = new Macro(args);
	}
	else
	{
		newItem = new Definition();
	}

	newItem->id = id;
	newItem->lineNumber = b.getLineRange().getStart();
	newItem->charNumber = b.getCharNumber();

	if (p.location.location)
	{
		newItem->body = b.subString(p.location.location);
        
		entries.add(newItem);
	}
}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
// Macro substitution precedes DSL parsing. Accept graph punctuation without adding it to JitTokens.
struct GraphMacroVocabulary : public hise::BaseToken
{
	static constexpr bool hasRangeOperator = true;
	inline static constexpr Entry operators[] = {
		{ "|=>", 3 }, { "$", 1 }, { "@", 1 }, { "..", 2 }, { "=>", 2 }, { "<=>", 3 }, { "?", 1 }, { "*", 1 }, { "/", 1 },
		{ "%", 1 }, { "!", 1 }, { "&", 1 }, { "^", 1 }, { "~", 1 }
	};
};

struct GraphMacroCursor : public hise::TokenIterator<GraphMacroVocabulary, ParserHelpers::CodeLocation>
{
	using TokenIterator::TokenIterator;

	StringArray parsePreprocessorParameterList()
	{
		StringArray args;
		match(JitTokens::openParen);
		while (!isEOF() && currentType != JitTokens::closeParen)
		{
			auto start = location.location;
			skipToBoundary({ JitTokens::comma, JitTokens::closeParen });
			args.add(String(start, location.location));
			if (!matchIf(JitTokens::comma)) break;
		}
		match(JitTokens::closeParen);
		return args;
	}
};
#endif

bool Preprocessor::evaluate(TextBlock& b)
{
    if(!conditionMode && b.is(PreprocessorTokens::error_))
    {
        auto p = b.createParser();
        auto errorMessage = p.currentValue.toString();
        p.location.throwError(errorMessage);
    }
    
	if (!hasDefinitions())
		return true;

	if (conditionMode && b.is(PreprocessorTokens::code_)) return true;

	auto substitute = [&](auto p)
	{
		// Do not replace the definition ID with itself.
		if (b.is(PreprocessorTokens::define_)) p.skip();
		while (!p.isEOF())
		{
			if (p.currentType != JitTokens::identifier)
			{
				p.skip();
				continue;
			}
			auto macroStart = p.location.location;
			auto id = p.parseIdentifier();
			auto macroEnd = macroStart + id.toString().length();
			for (auto e : entries)
			{
				if (e->id.getIdentifier() != id) continue;
				String after;
				if (auto def = as<Definition>(e)) after = def->body;
				if (auto m = as<Macro>(e))
				{
					auto parameters = p.parsePreprocessorParameterList();
					macroEnd = p.location.location;
					auto r = Result::ok();
					after = m->evaluate(parameters, r);
					p.location.test(r);
				}
				return b.replace(macroStart, macroEnd, after);
			}
		}
		return true;
	};
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (!b.graphIndices.isEmpty()) return substitute(GraphMacroCursor(b.parserSource()));
#endif
	return substitute(b.createParser());
}

bool Preprocessor::parseCondition(TextBlock& b)
{
	auto cond = b.toString().trim();
	auto r = Result::ok();

	// fuck yeah, Javascript to the rescue...
	juce::JavascriptEngine e;
	auto result = e.evaluate(cond, &r);

	return (bool)result;
}

void Preprocessor::validateLibraryNamespaceInCode(TextBlock& b)
{
	auto p = b.createParser();

	while (!p.isEOF())
	{
		if (p.matchesWithoutSkip(JitTokens::identifier))
		{
			auto errorLoc = p.location;
			auto possibleLibraryNamespace = p.parseIdentifier();

			if (p.matchIf(JitTokens::double_colon))
			{
				if (availableLibraryNamespaces.contains(possibleLibraryNamespace))
				{
					auto found = false;

					for (auto l : getIncludedLibraries())
					{
						if (l.second == possibleLibraryNamespace)
						{
							found = true;
							break;
						}
					}

					if (!found)
						errorLoc.throwError("Requires `#include <" + possibleLibraryNamespace + ">`");
				}
			}
		}

		p.skip();
	}
}

void Preprocessor::findRuntimeMethodCalls(TextBlock& b)
{
	auto p = b.createParser();

	while (!p.isEOF())
	{
		if (p.matchesWithoutSkip(JitTokens::identifier))
		{
			const auto classId = p.parseIdentifier();
			if (p.matchIf(JitTokens::dot) && p.matchesWithoutSkip(JitTokens::identifier))
			{
				const auto method = p.parseIdentifier();
				// Only the compiler can resolve signatures. Keep each candidate once.
				for (const auto& f : availableRuntimeMethods)
					if (f.classId == classId && f.methodName == method &&
					    std::find(usedRuntimeMethods.begin(), usedRuntimeMethods.end(), f) == usedRuntimeMethods.end())
						usedRuntimeMethods.push_back(f);
			}
		}
		else
			p.skip();
	}
}

bool Preprocessor::isConditionToken(const TextBlock& b)
{
	return b.is(PreprocessorTokens::else_) || b.is(PreprocessorTokens::elif_);
}

Preprocessor::TextBlockList Preprocessor::parseTextBlocks()
{
	TextBlockList blocks;

	auto end = code.getCharPointer() + code.length();
	auto start = code.getCharPointer();

	if (code.startsWith(PreprocessorTokens::on_))
		start += 3;
	else if (code.startsWith(PreprocessorTokens::strict_))
		start += 7;
	else if (code.startsWith(PreprocessorTokens::warn_))
		start += 5;
	else if (code.startsWith(PreprocessorTokens::unsafe_))
		start += 7;

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	TextBlock* suite = nullptr;
#endif
	
	uint8 firstNewLineChar = '\n';
	auto lineNumber = 0;

	

	while (start != end)
	{
		while (start != end)
		{
			if (CharacterFunctions::isWhitespace(*start))
			{
				if (*start == firstNewLineChar)
					lineNumber++;

				start++;
			}
			else
				break;
		}

		auto blockStart = lineNumber;

		ScopedPointer<TextBlock> nb = new TextBlock(code.getCharPointer(), start);

		auto& currentBlock = *nb;

		bool isPreprocessor = *start == '#';
		uint8 breakCharacter = isPreprocessor ? '\n' : '#';

		while (start < end)
		{
			if (*start == '/')
			{
				auto n = *(start + 1);
				if (n == '*')
				{
					auto endOfComment = CharacterFunctions::find(start, CharPointer_ASCII("*/"));
					
					if (endOfComment.isEmpty())
						currentBlock.throwError("Unterminated comment");

					while (start != endOfComment)
					{
						if (*start == firstNewLineChar)
							lineNumber++;

						start++;
					}

					start++;
				}
				else if (n == '/')
				{
					while (start != end)
					{
						if (*start == firstNewLineChar)
						{
							lineNumber++;
							break;
						}

						start++;
					}

					// The comment scanner already reached the directive's terminating newline.
					if (isPreprocessor && start != end)
					{
						++start;
						break;
					}
				}
			}
            else if (*start == '\"' || *start == '\'')
            {
                auto quoteChar = *start;
                
                start++;
                
                while(start != end)
                {
                    if (*start == firstNewLineChar)
                    {
                        lineNumber++;
                    }
                    
                    // skip any escaped character (\\, \", \n, ...) so that
                    // an escaped backslash before the closing quote doesn't
                    // swallow the quote (e.g. "\\")
                    if(*start == '\\' && (start + 1) != end)
                    {
                        start++;
                        start++;
                        continue;
                    }
                    
                    if (*start == quoteChar)
                        break;
                    
                    start++;
                }
            }
            
			if (start >= end)
				break;

			start++;

			if (*start == firstNewLineChar)
				lineNumber++;

			if (isPreprocessor && *start == '\\')
			{
				start++;

				while (start != end && CharacterFunctions::isWhitespace(*start))
					start++;
			}

			if (*start == breakCharacter)
			{
				if (isPreprocessor) // go to next line
					start++;

				break;
			}
		}

		while (start != end)
		{
			if (CharacterFunctions::isWhitespace(*start))
			{
				if (*start == firstNewLineChar)
					lineNumber++;

				start++;
			}

			else
				break;
		}

		currentBlock.setLineRange(blockStart, lineNumber);

		currentBlock.flush(start);
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		using namespace PreprocessorTokens;
		if (currentBlock.is(test_))
		{
			if (suite) currentBlock.throwError("Nested #test");
			suite = &currentBlock;
		}
		else if (currentBlock.is(endTest_))
		{
			if (!suite) currentBlock.throwError("Unexpected #endtest");
			suite = nullptr;
		}
		else if (suite && !compileLibrarySuites)
		{
			// Hide even from token-only consumers such as projectNodeIds and linkLibraryTypes.
			suite->originalLength += currentBlock.originalLength;
			continue;
		}
#endif
		blocks.add(nb.release());
	}

	

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (suite) suite->throwError("Missing #endtest");
#endif
	return blocks;
}

ExternalPreprocessorDefinition::List Preprocessor::getScopeDefinitions() const
{
	ExternalPreprocessorDefinition::List result;
	addNewDefinitions(result, true);
	return result;
}

void Preprocessor::addNewDefinitions(ExternalPreprocessorDefinition::List& a, bool external) const
{
	for (auto e : entries)
	{
		if (e->externalDef != external)
			continue;

		auto t = (dynamic_cast<Macro*>(e) != nullptr) ? ExternalPreprocessorDefinition::Type::Macro :
														ExternalPreprocessorDefinition::Type::Definition;

		ExternalPreprocessorDefinition newDef(t);

		newDef.description = e->description;

		if(t == ExternalPreprocessorDefinition::Type::Macro)
			newDef.macroParameters.addArray(dynamic_cast<Macro*>(e)->arguments);

		newDef.value = e->body;
		newDef.name = e->id.toString();
		newDef.location.charIndex = e->charNumber;
		newDef.location.uri = currentFileName;
		a.add(newDef);
	}
}

juce::String Preprocessor::toString(const TextBlockList& blocks) const
{
	String s;

	if (auto first = blocks.getFirst())
	{
		auto startLine = first->getLineRange().getStart();

		for (int i = 0; i < startLine; i++)
			s << '\n';
	}

	for (auto b : blocks)
	{
		if (!b->isPreprocessorDirective())
			s << b->toString();
		else
		{
			b->replaceWithEmptyLines();
			auto l = b->toString().substring(1);
			s << l;
		}
	}

	return s;
}

juce::Array<Preprocessor::AutocompleteData> Preprocessor::getAutocompleteData() const
{
	Array<AutocompleteData> l;

	for (auto i : entries)
	{
		if (auto ad = i->getAutocompleteData())
			l.add(ad);
	}

	return l;
}

void Preprocessor::addDefinitionsFromScope(const ExternalPreprocessorDefinition::List& l)
{
	// don't add anything at the evaluation stage
	if (conditionMode)
		return;

	for (const auto& e : l)
	{
		if (e.t == ExternalPreprocessorDefinition::Type::Macro)
		{
			
			Array<Identifier> ids;

			auto name = e.name.upToFirstOccurrenceOf("(", false, false);
			auto args = e.name.fromFirstOccurrenceOf("(", false, false).upToLastOccurrenceOf(")", false, false);

			if(e.macroParameters.isEmpty())
			{
				for (auto s : StringArray::fromTokens(args, ",", ""))
				ids.add(s.trim());
			}
			else
			{
				ids.addArray(e.macroParameters);
			}
			

			Item::Ptr newItem = new Macro(ids);
			newItem->body = e.value;
			newItem->id = NamespacedIdentifier(name);
			newItem->lineNumber = -1;
			newItem->description = e.description;

			entries.add(newItem);
		}
		else if (e.t == ExternalPreprocessorDefinition::Type::Empty)
		{
			Item::Ptr newItem = new Item();
			newItem->body == "";
			newItem->id = NamespacedIdentifier(e.name);
			newItem->lineNumber = -1;
			newItem->description = "Resolves to nothing (most likely for C++ compatibility)";
			entries.add(newItem);
		}
		else
		{
			Item::Ptr newItem = new Definition();
			newItem->body << e.value;
			newItem->id = NamespacedIdentifier(e.name);
			newItem->lineNumber = -1;
			newItem->description = e.description;
			entries.add(newItem);
		}
	}

	for (auto e : entries)
		e->externalDef = true;
}

void Preprocessor::setAvailableRuntimeMethods(const SnexCallableObjectBase::RuntimeCallableList& list)
{
	availableRuntimeMethods = list;
}

SnexCallableObjectBase::RuntimeCallableList Preprocessor::getUsedRuntimeMethods() const
{
	return usedRuntimeMethods;
}

juce::SparseSet<int> Preprocessor::getDeactivatedLines()
{
	try
	{
		conditionMode = true;
		process();
		jassert(conditionMode);
	}
	catch (ParserHelpers::Error& e)
	{
		DBG(e.toString());
		ignoreUnused(e);
	}

	return deactivatedLines;
}

String Preprocessor::processWithResult(ExternalPreprocessorDefinition::List& definitions, bool allowLibraryBlocks)
{
	for (int i = 0; i < definitions.size(); i++)
	{
		if (currentFileName.isNotEmpty() && definitions[i].location.uri == currentFileName)
			definitions.remove(i--);
	}

	r = Result::ok();
	addDefinitionsFromScope(definitions);

	

	try
	{
		auto c = process();
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		for (const auto& block : blocksFound)
		{
			if (!block.library || allowLibraryBlocks) continue;
			r = Result::fail(String(block.header) + ":Unresolved #lib block");
			return {};
		}
#endif
		addNewDefinitions(definitions);
		return c;
	}
	catch (ParserHelpers::Error& e)
	{
		const int delta = (int)CharacterFunctions::lengthUpTo(e.location.program, e.location.location);

		r = Result::fail(String(delta) + ":" + e.errorMessage);
		return {};
	}
}

String Preprocessor::Macro::evaluate(StringArray& parameters, Result& r)
{
	if (parameters.size() != arguments.size())
	{
		r = Result::fail("macro parameter amount mismatch");
		return {};
	}

	String processed = body.trim();

	for (int i = 0; i < arguments.size(); i++)
	{
		ParserHelpers::TokenIterator t(processed);

		String p;

		while (!t.isEOF())
		{
			auto prev = t.location.location;

			if (t.currentType == JitTokens::identifier)
			{
				auto id = Identifier(t.currentValue.toString());

				if (arguments[i] == id)
				{
					t.skip();
					auto now = t.location.location;
					auto old = String(prev, now);

					p << old.replace(id, parameters[i].trim());
					continue;
				}

			}

			t.skip();
			auto now = t.location.location;
			p << String(prev, now);
		}

		processed = p;
	}

	return processed;
}

}
}
