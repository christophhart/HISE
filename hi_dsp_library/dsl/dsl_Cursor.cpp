namespace scriptnode
{
namespace dsl
{
// Scan the original mixed-language buffer, not the preprocessed text. A half-typed string,
// property or directive must not throw, and a macro expansion must never shift an edit range.
Compiler::Cursor Compiler::cursorAt(const String& source, int index)
{
	Cursor result;
	if (!source.containsChar('#')) return result;
	auto p = source.getCharPointer();
	int offset = 0, arrows = 0;
	String domain;
	auto advance = [&]() { ++p; ++offset; };
	auto word = [](juce_wchar c) { return CharacterFunctions::isLetterOrDigit(c) || c == '_'; };
	String last, previous, third, argumentOwner;
	auto spelling = [&]() { return previous == "." ? third + "." + last : last; };
	StringArray path;
	bool importing = false;
	std::vector<String> brackets;
	bool active = false, library = false;
	result.word = { index, index };
	while (offset <= index && !p.isEmpty())
	{
		const auto start = p;
		const int begin = offset;
		const auto c = *p;
		if (CharacterFunctions::isWhitespace(c)) { advance(); continue; }
		if (c == '#' || (c == '/' && p[1] == '/'))
		{
			if (c == '#')
			{
				advance();
				while (word(*p)) advance();
				const String directive(start, p);
				if (directive == "#include" && !active)
				{
					while (*p == ' ' || *p == '\t') advance();
					if (*p == '<')
					{
						advance();
						const int id = offset;
						while (word(*p)) advance();
						if (index >= id && index <= offset)
						{
							result.kind = Cursor::Expression;
							result.angleInclude = true;
							result.word = { id, offset };
							return result;
						}
					}
				}
				String expected;
				if (active)
					expected = library ? "#endlib" : result.parameters ? "#endparameters" : "#endgraph";
				else
					expected = directive.startsWith("#l") ? "#lib" : directive.startsWith("#p") ? "#parameters" : "#graph";
				if (index <= offset && expected.startsWith(directive))
				{
					result.kind = Cursor::Directive;
					result.word = { begin, offset };
					result.key = expected;
					return result;
				}
				if (directive == "#graph" || directive == "#endgraph" ||
				    directive == "#lib" || directive == "#endlib" ||
				    directive == "#parameters" || directive == "#endparameters")
				{
					result.library = library = directive == "#lib";
					while (*p == ' ' || *p == '\t') advance();
					if (*p == '<') advance();
					const auto id = p;
					while (word(*p)) advance();
					result.blockId = String(id, p);
					result.blockStart = offset;
					path.clear();
					importing = false;
					result.version = {};
					result.parameters = directive == "#parameters";
					active = directive == "#graph" || library || result.parameters;
					result.braceDepth = 0;
					brackets.clear();
					last = previous = third = argumentOwner = {};
				}
			}
			while (!p.isEmpty() && *p != '\n') advance();
			if (c == '#' && active && result.blockStart >= begin) result.blockStart = offset;
			if (index <= offset)
			{
				result.kind = active ? Cursor::Suppressed : Cursor::Outside;
				return result;
			}
			continue;
		}
		if ((c == '/' && p[1] == '*') || c == '"' || c == '\'')
		{
			const bool block = c == '/';
			advance();
			if (block) advance();
			bool closed = false;
			while (!p.isEmpty())
			{
				if (block ? (*p == '*' && p[1] == '/') : *p == c)
				{
					if (block) advance();
					advance();
					closed = true;
					break;
				}
				if (!block && *p == '\n') break;
				if (!block && *p == '\\' && p[1] != 0) advance();
				advance();
			}
			if (index < offset || (!closed && index == offset))
			{
				result.kind = active ? Cursor::Suppressed : Cursor::Outside;
				return result;
			}
			continue;
		}
		if (!active) { advance(); continue; }
		if (word(c))
		{
			while (word(*p)) advance();
			if (index <= offset) { result.word = { begin, offset }; break; }
		}
		else
		{
			if (offset == index) break;
			if (c == ':' && (previous == "import" || last == "import") && p[1] != ':')
			{
				advance();
				const int pin = offset;
				int dots = 0;
				while (CharacterFunctions::isDigit(*p) || (*p == '.' && ++dots <= 2)) advance();
				result.version = source.substring(pin, offset);
				if (index <= offset)
				{
					result.kind = Cursor::Expression;
					result.importing = true;
					result.pin = true;
					result.owner = last == "import" ? String() : last;
					result.word = { pin, offset };
					return result;
				}
				continue;
			}
			if (c == ':' && p[1] == ':') advance();
			if (c == '{' || c == '}' || c == ';') arrows = 0;
			if (c == '-' && p[1] == '>')
			{
				if (arrows || previous == "$" || previous == "{" || last == ">")
					if (arrows++ == 0) domain = last;
				advance();
			}
			if (c == '{') ++result.braceDepth;
			if (c == '}' && result.braceDepth > 0) --result.braceDepth;
			// Preserve the spelling for both name<value> and name<value>[...].
			// Only the completion provider knows whether this is a graph wrapper.
			if (c == '<') argumentOwner = spelling();
			if (c == '[') brackets.push_back(last == ">" ? argumentOwner : spelling());
			if (c == ']' && !brackets.empty()) brackets.pop_back();
			advance();
		}
		const String token(start, p);
		if (token == "." || token == "::")
		{
			if (last == "import" && result.version.isNotEmpty()) path.add({});
			else if (last.isNotEmpty() && word(last[0])) path.add(last);
		}
		else if (last != "." && last != "::") path.clear();
		if (token == "import") importing = true;
		else if (token == ";" || token == "as" || token == "{")
		{
			importing = false;
			result.version = {};
		}
		third = previous;
		previous = last;
		last = String(start, p);
	}
	if (!active) return result;
	if (last == "$" || (last == "->" && arrows && (third == "$" || arrows > 1 || third == "{")))
	{
		result.kind = arrows == 0 ? Cursor::UnitLiteral : arrows == 1 ? Cursor::Conversion : Cursor::FormulaOutput;
		result.owner = domain;
		if (last == "$") result.word.setStart(result.word.getStart() - 1);
	}
	else if (last == "const") result.kind = Cursor::ConstantType;
	else if (last == "@")
	{
		// An ID in a declaration or annotation introduces a new name, not a placement.
		result.kind = previous == "define" || !brackets.empty() ? Cursor::Suppressed : Cursor::Instance;
		if (result.word.getStart() > 0 && source[result.word.getStart() - 1] == '@')
			result.word.setStart(result.word.getStart() - 1);
	}
	else if (last == "." && (previous.isEmpty() || previous == "[" || previous == "," || previous == ";" || previous == "{"))
	{
		result.kind = Cursor::PropertyClass;
		if (result.word.getStart() > 0 && source[result.word.getStart() - 1] == '.')
			result.word.setStart(result.word.getStart() - 1);
	}
	else if (last == "." || last == "::")
	{
		result.kind = third == "@" ? Cursor::Member : Cursor::Factory;
		result.owner = previous;
		result.qualifiers = path;
		result.importPath = importing;
	}
	else if (!brackets.empty())
	{
		result.owner = brackets.back();
		result.kind = result.parameters || !result.owner.containsChar('.') ? Cursor::Field : Cursor::Property;
		if (last == ":") { result.kind = Cursor::Value; result.key = previous; }
	}
	else
	{
		result.kind = Cursor::Expression;
		if (last == "<") result.owner = argumentOwner;
		result.importing = last == "import";
		result.statementStart = last.isEmpty() || last == ";" || last == "{";
	}
	return result;
}
} // namespace dsl
} // namespace scriptnode
