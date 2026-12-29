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

namespace hise
{
using namespace juce;

// Each spelling has a unique inline address, including across module translation units.
#define HISE_DECLARE_TOKEN(name, text) inline static constexpr char name[] = text;
#define HISE_TOKEN_ENTRY(name, text) { name, sizeof(text) - 1 },
#define HISE_TOKEN_VOCABULARY(Keywords, Operators) \
	Keywords(HISE_DECLARE_TOKEN) \
	Operators(HISE_DECLARE_TOKEN) \
	inline static constexpr Entry keywords[] = { Keywords(HISE_TOKEN_ENTRY) {} }; \
	inline static constexpr Entry operators[] = { Operators(HISE_TOKEN_ENTRY) {} };

#define HISE_COMMON_OPERATORS(X) \
	X(semicolon, ";") X(dot, ".") X(comma, ",") X(colon, ":") X(doubleColon, "::") \
	X(openParen, "(") X(closeParen, ")") X(openBrace, "{") X(closeBrace, "}") \
	X(openBracket, "[") X(closeBracket, "]") X(lessThan, "<") X(greaterThan, ">") \
	X(assign_, "=") X(plus, "+") X(minus, "-") X(arrow, "->") X(pipe, "|")

struct BaseToken
{
	struct Entry
	{
		const char* text;
		int size;
	};

	HISE_COMMON_OPERATORS(HISE_DECLARE_TOKEN)
	HISE_DECLARE_TOKEN(identifier, "$identifier")
	HISE_DECLARE_TOKEN(literal, "$literal")
	HISE_DECLARE_TOKEN(eof, "$eof")
	HISE_DECLARE_TOKEN(invalid, "$invalid")
	inline static constexpr Entry common[] = { HISE_COMMON_OPERATORS(HISE_TOKEN_ENTRY) };
	inline static constexpr Entry keywords[] = { {} };
	inline static constexpr Entry operators[] = { {} };

	static constexpr bool hasRangeOperator = false;

	static double readFloat(const String& spelling, bool single)
	{
		return single ? spelling.getFloatValue() : spelling.getDoubleValue();
	}
};
#undef HISE_COMMON_OPERATORS

/** Pointers refer to the caller's source. Resolve document coordinates only for diagnostics. */
struct TokenLocation
{
	using Pointer = String::CharPointerType;
	TokenLocation(Pointer start, Pointer source) : program(source), location(start) {}

	UriLocation createUriLocation(const UriLocation& origin) const
	{
		UriLocation result;
		result.uri = origin.uri;
		result.processorId = origin.processorId;
		result.charIndex = jmax(0, origin.charIndex) + (int)CharacterFunctions::lengthUpTo(program, location);
		return result;
	}

	struct Error
	{
		int charIndex;
		String errorMessage;
	};

	[[noreturn]] void throwError(const String& message) const
	{
		throw Error{createUriLocation({}).charIndex, message};
	}
	Pointer program, location;
};

/** Recursive descent cursor. A vocabulary contributes only its extra keywords and operators. */
template <class Vocabulary, class CodeLocation = TokenLocation>
struct TokenIterator
{
	using TokenType = const char*;
	using Pointer = String::CharPointerType;

	TokenIterator(const String& source) :
		location(source.getCharPointer(), source.getCharPointer()), program(source),
		p(program.getCharPointer()), endPointer(p + program.length())
	{
		skip();
	}

	virtual ~TokenIterator() = default;

protected:
	// SNEX's fragment parser handles first-token errors in its own constructor.
	TokenIterator(Pointer code, Pointer wholeProgram, int size) :
		location(code, wholeProgram), p(code), endPointer(code + size) {}

public:
	static String getTokenName(TokenType t) { return t[0] == '$' ? String(t + 1) : ("'" + String(t) + "'"); }

	void seek(TokenIterator& other)
	{
		if (other.location.program != location.program)
			location.throwError("Can't skip different locations");

		if (location.location == other.location.location)
			return;

		hise::UriErrorLogger::SimpleProfiler seekTimer("token replay");
		while (location.location != other.location.location && !isEOF())
			skip();
	}

	bool seekAndReturnTrue(TokenIterator* parentToSeek)
	{
		if (parentToSeek == this)
			return true;

		if (parentToSeek != nullptr)
			parentToSeek->seek(*this);

		return true;
	}

	void skip()
	{
		// A failed scan must not leave the previous delimiter as the current token.
		currentType = BaseToken::invalid;
		skipWhitespaceAndComments();
		skipWithoutWhitespace();
	}

	void match(TokenType expected)
	{
		if (currentType != expected)
			location.throwError("Found " + getTokenName(currentType) + " when expecting " + getTokenName(expected));

		skip();
	}

	void skipWithoutWhitespace()
	{
		currentType = BaseToken::invalid;
		location.location = p;
		currentType = matchNextToken();
	}

	bool isEOF() const { return currentType == Vocabulary::eof; }

	/** Source character offset, not UTF-8 bytes. Only count the distance since the last query. */
	int getOffset() const
	{
		if (offsetSource != location.program || location.location < lastPosition)
		{
			offsetSource = lastPosition = location.program;
			lastOffset = 0;
		}

		lastOffset += (int)CharacterFunctions::lengthUpTo(lastPosition, location.location);
		lastPosition = location.location;
		return lastOffset;
	}

	enum class BracePolicy { Consume, Keep };
	enum class AnglePolicy { Operators, Templates };

	/** Stop before a requested token outside nested expressions. The caller owns the boundary.
	    Angle brackets are operators unless the caller is parsing template syntax. */
	template <class Error = TokenLocation::Error>
	void skipToBoundary(std::initializer_list<TokenType> boundaries, AnglePolicy angles = AnglePolicy::Operators)
	{
		int parens = 0, brackets = 0, braces = 0, templates = 0;
		while (!isEOF())
		{
			const bool outerBrace = currentType == Vocabulary::closeBrace && braces == 0;
			if (outerBrace || (parens == 0 && brackets == 0 && braces == 0 && templates == 0))
				for (auto boundary : boundaries)
					if (currentType == boundary) return;

			if (currentType == Vocabulary::openParen) ++parens;
			else if (currentType == Vocabulary::closeParen) parens = jmax(0, parens - 1);
			else if (currentType == Vocabulary::openBracket) ++brackets;
			else if (currentType == Vocabulary::closeBracket) brackets = jmax(0, brackets - 1);
			else if (currentType == Vocabulary::openBrace) ++braces;
			else if (currentType == Vocabulary::closeBrace) braces = jmax(0, braces - 1);
			else if (angles == AnglePolicy::Templates)
			{
				if (currentType == Vocabulary::lessThan) ++templates;
				else if (currentType == Vocabulary::greaterThan) templates = jmax(0, templates - 1);
			}
			skipRecovering<Error>();
		}
	}

	/** Consume ';'. A nested parser should keep the enclosing '}' for its scope parser. */
	template <class Error = TokenLocation::Error>
	void skipToStatementBoundary(int* initializerEnd = nullptr, BracePolicy brace = BracePolicy::Consume)
	{
		skipToBoundary<Error>({ Vocabulary::semicolon, Vocabulary::closeBrace });
		if (initializerEnd != nullptr) *initializerEnd = getOffset();
		if (currentType == Vocabulary::semicolon || (currentType == Vocabulary::closeBrace && brace == BracePolicy::Consume))
			skipRecovering<Error>();
	}

	/** Return the argument text without the comma. Consume the comma but leave ')' for the caller. */
	template <class Error = TokenLocation::Error>
	String skipToParameterBoundary(AnglePolicy angles = AnglePolicy::Operators)
	{
		const auto start = location.location;
		skipToBoundary<Error>({ Vocabulary::comma, Vocabulary::closeParen, Vocabulary::semicolon,
		                        Vocabulary::closeBrace }, angles);
		const auto end = location.location;
		if (currentType == Vocabulary::comma) skipRecovering<Error>();
		return String(start, end);
	}

	/** The opener was already consumed. Consume its matching closer and return only the inner text. */
	template <class Error = TokenLocation::Error>
	String skipToCloseChar(TokenType openToken, TokenType closeToken)
	{
		const auto start = location.location;
		int depth = 1;
		while (!isEOF())
		{
			if (currentType == openToken) ++depth;
			else if (currentType == closeToken && --depth == 0)
			{
				const auto end = location.location;
				skipRecovering<Error>();
				return String(start, end);
			}
			skipRecovering<Error>();
		}
		return String(start, location.location);
	}

	std::pair<CodeLocation, TokenType> matchAndReturnLocationAndToken(TokenType expected)
	{
		return { matchAndReturnLocation(expected), expected };
	}

	CodeLocation matchAndReturnLocation(TokenType expected)
	{
		auto prev = location;
		match(expected);
		return prev;
	}

	bool matchesWithoutSkip(TokenType expected) const { return currentType == expected; }

	bool matchIf(TokenType expected) { if (currentType == expected) { skip(); return true; } return false; }
	bool matchesAny(TokenType t1, TokenType t2) const { return currentType == t1 || currentType == t2; }
	bool matchesAny(TokenType t1, TokenType t2, TokenType t3) const { return matchesAny(t1, t2) || currentType == t3; }

	CodeLocation location;

private:
	mutable Pointer offsetSource = location.program;
	mutable Pointer lastPosition = location.program;
	mutable int lastOffset = 0;

	// Suppress only lexer errors during synchronization. An unknown character does not advance p;
	// malformed literals and unterminated comments may already have advanced it to a boundary or EOF.
	template <class Error> void skipRecovering()
	{
		for (;;)
		{
			if (currentType == BaseToken::invalid && p == location.location && !p.isEmpty()) ++p;
			try
			{
				skip();
				return;
			}
			catch (const Error&) {}
		}
	}

public:
	TokenType currentType = Vocabulary::eof;
	var currentValue;

	String program;

	String currentString;

	int offset = 0;

	String::CharPointerType p;

	String::CharPointerType endPointer;
	int length = -1;

	static bool isIdentifierStart(const juce_wchar c) noexcept { return CharacterFunctions::isLetter(c) || c == '_'; }
	static bool isIdentifierBody(const juce_wchar c) noexcept { return CharacterFunctions::isLetterOrDigit(c) || c == '_'; }
	void throwTokenMismatch(const char* expected)
	{
		String s;

		s << "Parsing error: Expected: " << expected;
		s << "Actual: " << currentType;

		location.throwError(s);
	}

	TokenType matchNextToken()
	{
		if (length > 0 && p > endPointer) return Vocabulary::eof;

		if (isIdentifierStart(*p))
		{
			String::CharPointerType end(p);
			while (isIdentifierBody(*++end)) {}

			const size_t len = (size_t)(end - p);
			for (auto token : Vocabulary::keywords)
				if (token.size == (int)len && matchToken(token.text, len))
					return token.text;

			currentValue = String(p, end);
			p = end;
			currentString.clear();
			return Vocabulary::identifier;
		}

		if (p.isDigit())
		{
			if (parseHexLiteral() || parseFloatLiteral() || parseOctalLiteral() || parseDecimalLiteral())
				return Vocabulary::literal;

			location.throwError("Syntax error in numeric constant");
		}

		if (parseStringLiteral(*p) || (*p == '.' && parseFloatLiteral()))
			return Vocabulary::literal;

		BaseToken::Entry best{};
		auto consider = [&](const auto& entries)
		{
			for (auto token : entries)
				if (token.size > best.size && *p == (juce_wchar)token.text[0]
					&& p.compareUpTo(CharPointer_ASCII(token.text), token.size) == 0)
					best = token;
		};

		consider(BaseToken::common);
		consider(Vocabulary::operators);

		if (best.size != 0)
		{
			p += best.size;
			return best.text;
		}

		if (!p.isEmpty())
			location.throwError("Unexpected character '" + String::charToString(*p) + "' in source");

		return Vocabulary::eof;
	}

	bool matchToken(TokenType name, const size_t len) noexcept
	{
		if (p.compareUpTo(CharPointer_ASCII(name), (int)len) != 0) return false;
		p += (int)len;  return true;
	}

	void throwIf(TokenType name)
	{
		if (currentType == name)
			throwTokenMismatch(name);
	}



	void skipWhitespaceAndComments()
	{
		leadingCommentStart = nullptr;
		for (;;)
		{
			p = p.findEndOfWhitespace();

			if (*p == '/')
			{
				// Only Javadoc is public. An intervening ordinary comment cancels pending help.
				lastComment.clear();
				leadingCommentStart = nullptr;
				const juce_wchar c2 = p[1];

				if (c2 == '/')
				{
					p = CharacterFunctions::find(p, (juce_wchar) '\n');
					continue;
				}

				if (c2 == '*')
				{
					auto start = p;
					location.location = p;
					p = CharacterFunctions::find(p + 2, CharPointer_ASCII("*/"));
					if (p.isEmpty()) location.throwError("Unterminated '/*' comment");

					if (p != start + 2 && start[2] == '*')
					{
						leadingCommentStart = start;
						lastComment = String(start, p);
					}

					p += 2; continue;
				}
			}

			break;
		}
	}

	bool parseStringLiteral(juce_wchar quoteType)
	{
		if (quoteType != '"' && quoteType != '\'')
			return false;

		Result r(JSON::parseQuotedString(p, currentValue));
		if (r.failed()) location.throwError(r.getErrorMessage());
		return true;
	}

	Identifier parseIdentifier()
	{
		Identifier id;
		if (currentType == Vocabulary::identifier)
			id = currentValue.toString();
		match(Vocabulary::identifier);
		return id;
	}

	bool parseHexLiteral()
	{
		if (*p != '0' || (p[1] != 'x' && p[1] != 'X')) return false;

		String::CharPointerType t(++p);
		int64 v = CharacterFunctions::getHexDigitValue(*++t);
		if (v < 0) return false;

		for (;;)
		{
			const int digit = CharacterFunctions::getHexDigitValue(*++t);
			if (digit < 0) break;
			v = v * 16 + digit;
		}

		currentValue = v; p = t;
		currentString = String(v);
		return true;
	}

	bool parseFloatLiteral()
	{
		int numDigits = 0;
		String::CharPointerType t(p);
		while (t.isDigit()) { ++t; ++numDigits; }

		// In range-aware vocabularies, leave both dots of 0..1 for the operator scanner.
		const bool hasPoint = *t == '.' && !(Vocabulary::hasRangeOperator && t[1] == '.');

		if (hasPoint)
			while ((++t).isDigit())  ++numDigits;

		if (numDigits == 0)
			return false;

		juce_wchar c = *t;
		const bool hasExponent = (c == 'e' || c == 'E');

		if (hasExponent)
		{
			c = *++t;
			if (c == '+' || c == '-')  ++t;
			if (!t.isDigit()) return false;
			while ((++t).isDigit()) {}
		}

		if (!(hasExponent || hasPoint)) return false;

		// Keep the spelling verbatim. String(number) is display text, not a source literal.
		const bool single = *t == 'f';
		if (single)
			++t;

		currentString = String(p, t);
		currentValue = Vocabulary::readFloat(currentString, single);

		p = t;
		return true;
	}

	bool parseOctalLiteral()
	{
		String::CharPointerType t(p);
		int64 v = *t - '0';
		if (v != 0) return false;  // first digit of octal must be 0

		for (;;)
		{
			const int digit = (int)(*++t - '0');
			if (isPositiveAndBelow(digit, 8))        v = v * 8 + digit;
			else if (isPositiveAndBelow(digit, 10))  location.throwError("Decimal digit in octal constant");
			else break;
		}

		currentValue = v;  p = t;
		currentString = String(v);
		return true;
	}

	// Unlike lastComment, only valid for the token immediately following the comment.
	Pointer leadingCommentStart { nullptr };
	String lastComment;

	bool parseDecimalLiteral()
	{
		int64 v = 0;

		for (;; ++p)
		{
			const int digit = (int)(*p - '0');
			if (isPositiveAndBelow(digit, 10))  v = v * 10 + digit;
			else break;
		}

		currentValue = v;
		currentString = juce::String(v);
		return true;
	}
};

} // namespace hise
