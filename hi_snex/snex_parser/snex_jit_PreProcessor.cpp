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
USE_ASMJIT_NAMESPACE;

using String = juce::String;

struct Preprocessor::TextBlock
{
	TextBlock(String::CharPointerType program_, String::CharPointerType start_);;

	bool isPreprocessorDirective() const;

	void processError(ParserHelpers::Error& e)
	{
		if (e.location.program != program)
		{
			auto delta = (int)(e.location.location - e.location.program);

			e.location.location = originalLocation + (isPreprocessorDirective() ? String(blockType).length() : 0) + delta;
			e.location.program = program;
		}
	}

	ParserHelpers::TokenIterator createParser();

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
		return originalLocation - program;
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

		auto thisCode = toString();

		auto start = thisCode.begin();
		auto end = thisCode.end();

		String s;

		int numPreprocessorChars = isPreprocessorDirective() ? sizeof(blockType) : 0;

		s.preallocateBytes(thisCode.length() + numPreprocessorChars);

		for (int i = 0; i < numPreprocessorChars; i++)
			s << ' ';

		while (start != end)
		{
			if (*start != '\n')
				s << ' ';
			else
				s << '\n';

			start++;
		}

		setProcessedCode(s);
		cleaned = true;
	}

	String subString(String::CharPointerType location) const;

	String::CharPointerType getEnd() const;

	void throwError(const String& e);

	void setProcessedCode(const String& newCode)
	{
		processedCode = newCode;
		start = processedCode.getCharPointer();
		length = processedCode.length();
	}

	bool replace(String::CharPointerType startRep, String::CharPointerType endRep, const String& newText)
	{
		jassert(startRep - start < (int)length);

		String newCode;

		auto ptr = start;
		auto end = getEnd();

		while (ptr != startRep)
			newCode << *ptr++;

		newCode << newText.trim();

		ptr = endRep;

		while (ptr != end)
		{
			newCode << *ptr++;
		}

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
	setProcessedCode(toString());

	ParserHelpers::TokenIterator it(processedCode);
	return it;
}

void Preprocessor::TextBlock::parseBlockStart()
{
	if (*start == '#')
	{
#define MATCH_TOKEN(x) if (parseIfToken(x)) blockType = x;
		MATCH_TOKEN(PreprocessorTokens::define_);
		MATCH_TOKEN(PreprocessorTokens::include_);
		MATCH_TOKEN(PreprocessorTokens::elif_);
		MATCH_TOKEN(PreprocessorTokens::if_);
		MATCH_TOKEN(PreprocessorTokens::else_);
		MATCH_TOKEN(PreprocessorTokens::endif_);
		MATCH_TOKEN(PreprocessorTokens::undef_);
        MATCH_TOKEN(PreprocessorTokens::error_);
#undef MATCH_TOKEN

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
	length = location - start;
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
		jassert((location - start) < (int)length);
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

String Preprocessor::process()
{
	auto blocks = parseTextBlocks();

	

	Array<bool> conditions;
	Array<bool> branchTaken;

	for (int i = 0; i < blocks.size(); i++)
	{
		auto& b = *blocks[i];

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
;					conditions.removeLast();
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
			auto done = evaluate(b);

			while (!done)
				done = evaluate(b);

			if (b.is(PreprocessorTokens::include_))
				parseInclude(b);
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

	if (!conditionMode && !conditions.isEmpty()) 
	{
		ParserHelpers::CodeLocation l(code.getCharPointer() + code.length(), code.getCharPointer());
		ParserHelpers::Error e(l);
		e.errorMessage = "missing #endif";
		throw e;
	}

	return toString(blocks);
}

void Preprocessor::parseInclude(TextBlock& b)
{
	auto p = b.createParser();

	auto lineNumber = b.getLineRange().getStart()+1;

	p.match(JitTokens::lessThan);
	auto idLocation = p.location;
	auto id = p.parseIdentifier();
	p.match(JitTokens::greaterThan);
	p.match(JitTokens::eof);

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

	auto p = b.createParser();

	if (conditionMode && b.is(PreprocessorTokens::code_))
		return true;

    // Do not replace the definition ID with itself
    if(b.is(PreprocessorTokens::define_))
        p.skip();
    
	while (!p.isEOF())
	{
		if (p.currentType == JitTokens::identifier)
		{
			auto macroStart = p.location.location;

			auto id = p.parseIdentifier();

			auto macroEnd = macroStart + id.toString().length();

			for (auto e : entries)
			{
				if (e->id.getIdentifier() == id)
				{
					String after;

					if (auto def = as<Definition>(e))
					{
						after = def->body;
					}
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
		}
		else
		{
			p.skip();
		}
	}

	return true;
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
			NamespacedIdentifier parent(p.parseIdentifier());

			if (p.matchIf(JitTokens::dot))
			{
				if (p.matchesWithoutSkip(JitTokens::identifier))
				{
					auto methodName = parent.getChildId(p.parseIdentifier());

					auto idx = availableRuntimeIds.indexOf(methodName);

					if (isPositiveAndBelow(idx, availableRuntimeMethods.size()))
					{
						auto used = availableRuntimeMethods[idx];

						auto found = false;

						for (auto f : usedRuntimeMethods)
						{
							if (f.first == used.first)
							{
								found = true;
								break;
							}
						}

						if(!found)
							usedRuntimeMethods.push_back(used);
					}
				}
			}
		}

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

	auto currentLine = start;
	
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
		blocks.add(nb.release());
	}

	

	return blocks;
}

void Preprocessor::addNewDefinitions(ExternalPreprocessorDefinition::List& a)
{
	for (auto e : entries)
	{
		if (e->externalDef)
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

juce::String Preprocessor::toString(const Preprocessor::TextBlockList& blocks)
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

	for (const auto& a : availableRuntimeMethods)
		availableRuntimeIds.add(NamespacedIdentifier::fromString(a.first));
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

String Preprocessor::processWithResult(ExternalPreprocessorDefinition::List& definitions)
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
		addNewDefinitions(definitions);
		return c;
	}
	catch (ParserHelpers::Error& e)
	{
		auto delta = e.location.location - e.location.program;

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
