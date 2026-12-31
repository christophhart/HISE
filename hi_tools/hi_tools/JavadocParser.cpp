namespace hise
{
namespace javadoc
{
ValidatedJSON createSchema()
{
	using K = ValidatedJSON::MetadataItem::Key;
	ValidatedJSON schema({ { K::id, Keys::root }, { K::type, "JSON" } });
	auto field = [](ValidatedJSON& parent, const char* name, const char* type, bool optional = true)
	{
		return parent.addProperty({ { K::id, name }, { K::type, type }, { K::optional, optional } });
	};
	auto records = [&](const char* name, const char* element)
	{
		auto list = field(schema, name, "Array[JSON]");
		return field(list, element, "JSON", false);
	};

	field(schema, Keys::description, "String");
	field(schema, Keys::details, "String");
	field(schema, Keys::returns, "String");
	field(schema, Keys::apiVisibility, "enum:public,internal");
	field(schema, Keys::see, "Array[String]");
	field(schema, Keys::tags, "Array[String]");
	auto member = records(Keys::members, Keys::member);
	field(member, Keys::kind, "enum:param,member,property,output,callback", false);
	field(member, Keys::id, "String", false);
	field(member, Keys::description, "String");
	field(member, Keys::details, "String");
	auto note = records(Keys::admonitions, Keys::admonition);
	field(note, Keys::kind, "enum:hint,warning", false);
	field(note, Keys::title, "String");
	field(note, Keys::body, "String", false);
	auto example = records(Keys::examples, Keys::example);
	field(example, Keys::code, "String", false);
	field(example, Keys::language, "String");
	return schema;
}

static StringArray readStrings(const var& values)
{
	StringArray result;
	if (auto* list = values.getArray())
		for (const auto& v : *list)
			result.add(v.toString());
	return result;
}

StringArray Documentation::getTags() const { return readStrings(tree[Keys::tags]); }
StringArray Documentation::getSeeAlso() const { return readStrings(tree[Keys::see]); }

static Documentation::Member readMember(const ValueTree& node)
{
	return { node[Keys::kind].toString(), node[Keys::id].toString(),
	         node[Keys::description].toString(), node[Keys::details].toString() };
}

Array<Documentation::Member> Documentation::getMembers() const
{
	Array<Member> result;
	for (auto node : tree.getChildWithName(Keys::members))
		result.add(readMember(node));
	return result;
}

bool Documentation::findMember(const String& kind, const String& id, Member& result) const
{
	for (auto node : tree.getChildWithName(Keys::members))
	{
		if (node[Keys::kind].toString() == kind && node[Keys::id].toString() == id)
		{
			result = readMember(node);
			return true;
		}
	}
	return false;
}

Array<Documentation::Admonition> Documentation::getAdmonitions() const
{
	Array<Admonition> result;
	for (auto node : tree.getChildWithName(Keys::admonitions))
		result.add(Admonition { node[Keys::kind].toString(), node[Keys::title].toString(),
		                        node[Keys::body].toString() });
	return result;
}

Array<Documentation::Example> Documentation::getExamples() const
{
	Array<Example> result;
	for (auto node : tree.getChildWithName(Keys::examples))
		result.add(Example { node[Keys::code].toString(), node[Keys::language].toString() });
	return result;
}

struct CommentReader
{
	using Span = JavadocParser::Span;
	using Annotation = JavadocParser::Annotation;

	struct Line
	{
		String text;
		int offset, number, column;

		void skip(int count)
		{
			text = text.substring(count);
			offset += count;
			column += count;
		}

		int indent() const { return text.length() - text.trimStart().length(); }
		bool isTag() const { return text.trimStart().startsWithChar('@'); }
	};

	explicit CommentReader(const JavadocParser::LocationMap& map) : original(map) {}

	Span span(const Line& line, int start, int length) const
	{
		auto locate = [&](int pos)
		{
			if (original)
				return original(line.offset + pos);

			UriLocation location;
			location.charIndex = line.offset + pos;
			location.line = line.number;
			location.col = line.column + pos;
			return location;
		};
		return { locate(start), locate(start + length) };
	}

	void warn(const Span& where, const String& message)
	{
		auto error = UriError::warn(message);
		static_cast<UriLocation&>(error) = where.start;
		error.sourceType = UriError::Diagnostics;
		report.findings.add(JavadocParser::Finding { error, where });
	}

	// Count the original line endings before removing the comment margin.
	void split(const String& comment, bool structured)
	{
		const auto block = comment.trimStart().startsWith("/*");
		auto p = comment.getCharPointer();
		int offset = 0;
		while (!p.isEmpty())
		{
			auto start = p;
			int base = offset;
			while (!p.isEmpty() && *p != '\r' && *p != '\n')
			{
				++p;
				++offset;
			}
			lines.add(Line { String(start, p), base, lines.size() + 1, 1 });
			if (*p == '\r')
			{
				++p;
				++offset;
			}
			if (*p == '\n')
			{
				++p;
				++offset;
			}
		}

		int first = 0;
		while (first < lines.size() && lines.getReference(first).text.trim().isEmpty())
			++first;
		if (first == lines.size())
			return;

		if (block)
		{
			for (int i = lines.size(); --i >= first;)
			{
				auto& text = lines.getReference(i).text;
				if (text.trim().isEmpty())
					continue;
				if (text.trimEnd().endsWith("*/"))
					text = text.trimEnd().dropLastCharacters(2).trimEnd();
				break;
			}
		}

		// In an unstarred block a leading '*' may be a Markdown bullet or a code operator.
		bool starred = block;
		for (int i = first + 1; starred && i < lines.size(); ++i)
		{
			auto text = lines.getReference(i).text.trimStart();
			if (text.isNotEmpty() && !text.startsWithChar('*'))
				starred = false;
		}

		int margin = -1;
		for (int i = first; i < lines.size(); ++i)
		{
			auto& line = lines.getReference(i);
			auto trimmed = line.text.trimStart();
			if (block && i == first)
			{
				line.skip(line.indent() + (structured ? 3 : 2));
				line.skip(line.indent());
				continue;
			}
			if (!block && trimmed.startsWith("//"))
				line.skip(line.indent() + 2);
			else if (starred && trimmed.startsWithChar('*') && !trimmed.startsWith("**")
			         && (trimmed.length() == 1 || trimmed[1] == '@' || CharacterFunctions::isWhitespace(trimmed[1])))
				line.skip(line.indent() + 1);

			if (line.text.trim().isNotEmpty())
				margin = margin < 0 ? line.indent() : jmin(margin, line.indent());
		}
		for (int i = first + (block ? 1 : 0); margin > 0 && i < lines.size(); ++i)
		{
			auto& line = lines.getReference(i);
			line.skip(jmin(margin, line.indent()));
		}
	}

	void append(const Identifier& key, const var& value)
	{
		if (!root->hasProperty(key))
			root->setProperty(key, var(Array<var>()));
		root->getProperty(key).getArray()->add(value);
	}

	void prose(const String& text, bool detailsOnly, const Span& where)
	{
		if (scope == nullptr || text.isEmpty())
			return;

		auto put = [&](const Identifier& key, const String& body)
		{
			if (scope->hasProperty(key))
				warn(where, "Duplicate " + key.toString());
			else
				scope->setProperty(key, body);
		};
		const int splitAt = text.indexOf("\n\n");
		if (detailsOnly)
			put(Keys::details, text);
		else if (splitAt < 0)
			put(Keys::description, text);
		else
		{
			put(Keys::description, text.substring(0, splitAt));
			put(Keys::details, text.substring(splitAt + 2).trimCharactersAtStart("\n"));
		}
	}

	void member(Annotation& a, Line& rest)
	{
		// A malformed or duplicate member must not redirect later prose to the previous member.
		scope = nullptr;
		const int colon = rest.text.indexOfChar(':');
		a.name = (colon < 0 ? rest.text : rest.text.substring(0, colon)).trim();
		a.nameSpan = a.name.isEmpty() ? a.tagSpan : span(rest, 0, a.name.length());
		if (colon < 0 || a.name.isEmpty() || a.name.containsAnyOf("{}"))
		{
			warn(a.nameSpan, "Expected @" + a.tag + " name: text");
			return;
		}
		if (auto* members = root->getProperty(Keys::members).getArray())
		{
			for (const auto& m : *members)
			{
				if (m[Keys::kind].toString() == a.tag && m[Keys::id].toString() == a.name)
				{
					warn(a.nameSpan, "Duplicate @" + a.tag + " " + a.name);
					return;
				}
			}
		}
		scope = new DynamicObject();
		scope->setProperty(Keys::kind, a.tag);
		scope->setProperty(Keys::id, a.name);
		append(Keys::members, var(scope));
		rest.skip(colon + 1);
	}

	void example(const Annotation& a, String opening)
	{
		while (opening.isEmpty() && cursor < lines.size() && !lines.getReference(cursor).isTag())
			opening = lines.getReference(cursor++).text.trim();

		DynamicObject::Ptr record = new DynamicObject();
		if (opening.startsWith("```"))
		{
			auto language = opening.substring(3).trim();
			StringArray code;
			while (cursor < lines.size() && lines.getReference(cursor).text.trim() != "```")
				code.add(lines.getReference(cursor++).text);
			if (cursor == lines.size())
			{
				warn(a.tagSpan, "Unterminated @example fence");
				return;
			}
			++cursor;
			if (language.containsAnyOf("` \t"))
			{
				warn(a.tagSpan, "Invalid @example fence language");
				return;
			}
			if (language.isNotEmpty())
				record->setProperty(Keys::language, language);
			record->setProperty(Keys::code, code.joinIntoString("\n"));
		}
		else if (opening.length() >= 2 && opening.startsWithChar('`')
		         && opening.indexOfChar(1, '`') == opening.length() - 1)
			record->setProperty(Keys::code, opening.substring(1).dropLastCharacters(1));
		else
		{
			warn(a.tagSpan, "Expected a backtick-delimited or fenced @example");
			return;
		}
		append(Keys::examples, var(record.get()));
	}

	void declaration(Annotation& a, const Line& rest, const String& text)
	{
		const auto& tag = a.tag;
		if (tag == "warning" || tag == "hint")
		{
			DynamicObject::Ptr note = new DynamicObject();
			note->setProperty(Keys::kind, tag);
			auto body = text;
			const auto first = text.upToFirstOccurrenceOf("\n", false, false);
			for (int i = 1; i + 1 < first.length(); ++i)
			{
				if (first[i] == ':' && first[i - 1] != ':' && CharacterFunctions::isWhitespace(first[i + 1]))
				{
					note->setProperty(Keys::title, first.substring(0, i).trim());
					body = text.substring(i + 1).trimStart();
					break;
				}
			}
			note->setProperty(Keys::body, body);
			append(Keys::admonitions, var(note.get()));
		}
		else if (tag == Keys::returns)
		{
			if (root->hasProperty(Keys::returns))
				warn(a.tagSpan, "Duplicate @returns");
			else
				root->setProperty(Keys::returns, text);
		}
		else if (tag == Keys::see)
		{
			a.name = rest.text.trim();
			a.nameSpan = a.name.isEmpty() ? a.tagSpan : span(rest, 0, a.name.length());
			if (a.name.isEmpty())
				warn(a.tagSpan, "Missing @see target");
			else
				append(Keys::see, a.name);
		}
		else if (tag == Keys::tags)
		{
			for (const auto& term : StringArray::fromTokens(text, ",", ""))
				if (term.trim().isNotEmpty())
					append(Keys::tags, term.trim());
		}
		else
			warn(a.tagSpan, "Unknown documentation tag @" + tag);
	}

	String continuation(String first, bool structured)
	{
		StringArray body;
		body.add(first.trimStart());
		while (cursor < lines.size() && !(structured && lines.getReference(cursor).isTag()))
		{
			const auto& text = lines.getReference(cursor++).text;
			body.add(text.trim().isEmpty() ? String() : text);
		}
		return body.joinIntoString("\n").trimCharactersAtStart("\n").trimEnd();
	}

	void parseTag()
	{
		auto rest = lines.getReference(cursor++);
		rest.skip(rest.indent());
		const auto token = rest.text.initialSectionNotContaining(" \t");
		Annotation a;
		a.tag = token.substring(1);
		a.tagSpan = span(rest, 0, token.length());
		rest.skip(token.length());
		rest.skip(rest.indent());
		const auto& tag = a.tag;
		if (tag == "param" || tag == "member" || tag == "property" || tag == "output" || tag == "callback")
		{
			member(a, rest);
			prose(continuation(rest.text, true), false, a.tagSpan);
		}
		else if (tag == "brief" || tag == "description" || tag == "details")
			prose(continuation(rest.text, true), tag != "brief", a.tagSpan);
		else
		{
			scope = root.get();
			if (tag == "internal")
			{
				if (root->hasProperty(Keys::apiVisibility))
					warn(a.tagSpan, "Duplicate @internal");
				root->setProperty(Keys::apiVisibility, "internal");
				if (rest.text.isNotEmpty())
					warn(a.tagSpan, "@internal takes no arguments");
			}
			else if (tag == "example")
				example(a, rest.text.trimEnd());
			else if (tag == Keys::see)
			{
				while (rest.text.isEmpty() && cursor < lines.size() && !lines.getReference(cursor).isTag())
				{
					rest = lines.getReference(cursor++);
					rest.skip(rest.indent());
				}
				declaration(a, rest, rest.text);
			}
			else
				declaration(a, rest, continuation(rest.text, true));
		}
		report.annotations.add(a);
	}

	JavadocParser::Report parse(const String& comment)
	{
		const bool structured = comment.trimStart().startsWith("/**");
		split(comment, structured);
		report.data = var(root.get());
		while (cursor < lines.size())
		{
			if (structured && lines.getReference(cursor).isTag())
				parseTag();
			else
			{
				const auto& line = lines.getReference(cursor);
				auto text = continuation({}, structured);
				if (structured && text.isNotEmpty())
					prose(text, false, span(line, 0, line.text.length()));
				else if (text.isNotEmpty())
					root->setProperty(Keys::description, text);
			}
		}
		return report;
	}

	const JavadocParser::LocationMap& original;
	JavadocParser::Report report;
	DynamicObject::Ptr root = new DynamicObject();
	DynamicObject* scope = root.get();
	Array<Line> lines;
	int cursor = 0;
};
}

JavadocParser::Report JavadocParser::parse(const String& comment, const LocationMap& original)
{
	return javadoc::CommentReader(original).parse(comment);
}
}
