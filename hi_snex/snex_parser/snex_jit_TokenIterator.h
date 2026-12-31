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

#pragma once

namespace snex {
namespace jit {
using namespace juce;

#ifndef SNEX_PREPARSE_LINE_NUMBERS
#define SNEX_PREPARSE_LINE_NUMBERS SNEX_PARSE_LINE_NUMBERS
#endif

#if JUCE_DEBUG
#define THROW_PARSING_ERROR(message, dummyReturnValue) location.throwError(message); return dummyReturnValue;
#else
#define THROW_PARSING_ERROR(message, dummyReturnValue) location.throwError(message); ignoreUnused(dummyReturnValue);
#endif

struct ParserHelpers
{
	using TokenType = const char*;

	static String getTokenName(TokenType t) { return t[0] == '$' ? String(t + 1) : ("'" + String(t) + "'"); }

	struct CodeLocation
	{
		
		CodeLocation(const juce::String::CharPointerType& code,
			         const juce::String::CharPointerType& wholeProgram) noexcept        :
		  program(wholeProgram),
		  location(code)
		{};

		CodeLocation(const CodeLocation& other) noexcept : program(other.program), location(other.location) {}

		void throwError(const juce::String& message) const
		{
			Error e(*this);

			e.errorMessage = message;
			throw e;
		}

		Point<int> getXYPosition() const
		{
			return { getLine(), getColNumber() };
		}

		void test(const Result& r) const
		{
			if (!r.wasOk())
				throwError(r.getErrorMessage());
		}

		int getLine() const
		{
#if SNEX_PARSE_LINE_NUMBERS
#if SNEX_PREPARSE_LINE_NUMBERS
			return lineNumber;
#else
			return calculateLineNumber();
#endif
#else
			return 0;
#endif
		}

		void calculateLineIfEnabled(bool isEnabled) const
		{
			if (isEnabled)
				calculatePosition(false, true);
		}

		void calculatePosIfEnabled(bool isEnabled) const
		{
			if (isEnabled)
				calculatePosition(true, true);
		}

		void calculatePosition(bool calculateColToo, bool forceUpdate=false) const
		{
#if SNEX_PARSE_LINE_NUMBERS && SNEX_PREPARSE_LINE_NUMBERS
			if (getXYPosition().isOrigin() || forceUpdate)
			{
				lineNumber = calculateLineNumber();

				if (calculateColToo)
					colNumber = calculateColNumber();
			}
#endif
		}

		int getColNumber() const
		{
#if SNEX_PARSE_LINE_NUMBERS
#if SNEX_PREPARSE_LINE_NUMBERS
			return colNumber;
#else
			return calculateColNumber();
#endif
#else
			return 0;
#endif
		}

		int calculateLineNumber() const
		{
			hise::UriErrorLogger::SimpleProfiler scan("source line scan");
			// LF is a single code unit and cannot occur inside another UTF character.
			return 1 + static_cast<int>(std::count(program.getAddress(), location.getAddress(), '\n'));
		}

		int calculateColNumber() const
		{
			hise::UriErrorLogger::SimpleProfiler scan("source column scan");
			int col = 0;

			auto start = program;
			auto end = location;

			while (start != end)
			{
				if (*(end) == '\n')
				{
					break;
				}

				col++;
				--end;
			}

			return col - 1;
		}

		String::CharPointerType program;
		String::CharPointerType location;

#if SNEX_PREPARSE_LINE_NUMBERS
		mutable int lineNumber = 0;
		mutable int colNumber = 0;
#endif
	};

	struct Error
	{
		enum class Format
		{
			LineNumbers,
			CodeExample
		};

		Error(const CodeLocation& location_) :
			location(location_)
		{
			
		};

		String toString(Format f = Format::LineNumbers) const
		{
			String s;

			if (f == Format::LineNumbers)
			{
				// Diagnostics still get coordinates when normal compilation skips line tracking.
				s << "Line " << location.calculateLineNumber();
				s << "(" << location.calculateColNumber() << ")";
				s << ": ";
				s << errorMessage;
			}
			else
			{
				auto x = jmax(location.program, location.location - 4);
				auto end = x;
				int pos = 0;

				while (!end.isEmpty() && pos++ < 8)
					end++;

				while (pos < 8)
				{
					--x;
					pos++;
				}

				auto xPos = (int)(location.location - x);

				for (int i = 0; i < xPos; i++)
					s << ' ';

				s << "V\n";
				s << String(x, end) << ": ";
				s << errorMessage << "\n";
			}
            
			return s;
		}

		String errorMessage;

		CodeLocation location;
	};
	

	struct Vocabulary : public JitTokens
	{
		static double readFloat(const String& spelling, bool single)
		{
			return VariableStorage(single ? Types::ID::Float : Types::ID::Double, spelling).toDouble();
		}
	};

	using Cursor = hise::TokenIterator<Vocabulary, CodeLocation>;

	struct TokenIterator : public Cursor
	{
		using Cursor::Cursor;
		enum AssignSideEffectType
		{
			Nothing = 0,
			PostIncrement,
			PostDecrement,
			PreIncrement,
			PreDecrement
		};

		TokenIterator(String::CharPointerType code, String::CharPointerType wholeProgram, int size) :
			Cursor(code, wholeProgram, size)
		{
			try
			{
				skip();
			}
			catch (Error& )
			{

			}
		}

		TypeInfo currentTypeInfo;
		TokenType currentAssignmentType;

		AssignSideEffectType currentSideEffect = Nothing;

		void parseSideEffect()
		{
			if (currentSideEffect != Nothing)
				location.throwError("Can't use more than one side effect");

			if (matchIf(JitTokens::plusplus))
				currentSideEffect = PreIncrement;
			if (matchIf(JitTokens::minusminus))
				currentSideEffect = PreDecrement;
			else
				currentSideEffect = Nothing;
		}


		StringArray parsePreprocessorParameterList()
		{
			match(JitTokens::openParen);

			StringArray parameters;

			while (!isEOF() && currentType != JitTokens::closeParen)
			{
				auto newP = parsePreprocessorParameter();
				parameters.add(newP);
				matchIf(JitTokens::comma);
			}

			match(JitTokens::closeParen);

			return parameters;
		}

		String parsePreprocessorParameter()
		{
			juce::String s;

			int numOpen = 0;

			while (!isEOF())
			{
				auto breakAtEnd = false;

				if (currentType == JitTokens::openParen)
					numOpen++;
				if (currentType == JitTokens::closeParen)
				{
					numOpen--;

					if (numOpen == -1)
						return s;

					if (numOpen == 0)
						breakAtEnd = true;
				}
				if (currentType == JitTokens::comma)
				{
					if (numOpen == 0)
						return s;
				}
				
				auto prev = location.location;
				skip();
				auto now = location.location;

				s << juce::String(prev, now);

				if (breakAtEnd)
					return s;
			}

			return s;
		}

		bool matchIfAssignmentType()
		{
			TokenType assignType;

			if (matchIf(JitTokens::minusEquals))		assignType = JitTokens::minus;
			else if (matchIf(JitTokens::divideEquals))  assignType = JitTokens::divide;
			else if (matchIf(JitTokens::timesEquals))	assignType = JitTokens::times;
			else if (matchIf(JitTokens::plusEquals))	assignType = JitTokens::plus;
			else if (matchIf(JitTokens::moduloEquals))	assignType = JitTokens::modulo;
			else if (matchIf(JitTokens::assign_))		assignType = JitTokens::assign_;
			else										assignType = JitTokens::void_;

			
			currentAssignmentType = assignType;

			return assignType != JitTokens::void_;
		}

		Identifier parseOperatorId()
		{
			if (matchIf(JitTokens::assign_))
			{
				return FunctionClass::getSpecialSymbol({}, FunctionClass::AssignOverload);
			}
			if (matchIf(JitTokens::openBracket))
			{
				match(JitTokens::closeBracket);
				return FunctionClass::getSpecialSymbol({}, FunctionClass::Subscript);
			}
			if (matchIf(JitTokens::plusplus))
			{
				return FunctionClass::getSpecialSymbol({}, FunctionClass::IncOverload);
			}
			if (matchIf(JitTokens::minusminus))
			{
				return FunctionClass::getSpecialSymbol({}, FunctionClass::DecOverload);
			}

			location.throwError("Unsupported operator overload");

            RETURN_DEBUG_ONLY({});
		}

		Identifier parseIdentifier()
		{
			if(matchIf(JitTokens::operator_))
			{
				return parseOperatorId();
			}

			Identifier i;
			if (currentType == JitTokens::identifier)
				i = currentValue.toString();

			match(JitTokens::identifier);

			return i;
		}


		TemplateParameter::VariadicType parseVariadicDots()
		{
			if (matchIf(JitTokens::dot))
			{
				match(JitTokens::dot);
				match(JitTokens::dot);
				return TemplateParameter::VariadicType::Variadic;
			}

			return TemplateParameter::VariadicType::Single;
		}



		VariableStorage parseVariableStorageLiteral()
		{
			bool isMinus = matchIf(JitTokens::minus);

			const auto type = Types::Helpers::getTypeFromStringValue(currentString);
			const auto literalValue = currentValue;

			if (matchIf(JitTokens::true_))
				return VariableStorage(1);

			if (matchIf(JitTokens::false_))
				return VariableStorage(0);

			match(JitTokens::literal);

			if (type == Types::ID::Integer)
				return VariableStorage((int)literalValue * (!isMinus ? 1 : -1));
			else if (type == Types::ID::Float)
				return VariableStorage((float)literalValue * (!isMinus ? 1.0f : -1.0f));
			else if (type == Types::ID::Double)
				return VariableStorage((double)literalValue * (!isMinus ? 1.0 : -1.0));
			else
				return {};
		}



		static String getSideEffectDescription(AssignSideEffectType s)
		{

			switch (s)
			{
			case Nothing:		return "Nothing";
			case PostIncrement:	return "Post Increment";
			case PostDecrement: return "Post Decrement";
			case PreIncrement:	return "Pre Increment";
			case PreDecrement:	return "Pre Decrement";
			default:
				break;
			}
		}

	};
};

} // end namespace jit
} // end namespace snex
