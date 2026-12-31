// Included by Helpers.cpp inside snex::docs. Bind only after all positional fields exist.

// A wrapped paragraph in a builtin comment replaces adjacent C++ string literals. Keep
// Markdown blocks, explicit breaks, details and code intact. Never reflow fluent text.
static void foldBuiltinParagraph(String& text)
{
	if (!text.containsChar('\n') || text.contains("\n\n") || text.contains("  \n")
	    || text.contains("\\\n") || text.contains("```")) return;

	auto lines = juce::StringArray::fromLines(text);
	for (const auto& line : lines)
	{
		if (String(" \t#>*-|+~").containsChar(line[0])) return;
		auto digits = line.initialSectionContainingOnly("0123456789");
		if (digits.isNotEmpty() && (line.startsWith(digits + ". ") || line.startsWith(digits + ") "))) return;
	}
	text = lines.joinIntoString(" ");
}

static void foldBuiltinHelp(hise::javadoc::Binding& help)
{
	foldBuiltinParagraph(help.description);
	foldBuiltinParagraph(help.returns);
	for (auto& m : help.members) foldBuiltinParagraph(m.description);
	for (auto& note : help.notes) foldBuiltinParagraph(note.body);
}
template <typename D> juce::Result Declaration<D>::finish(Item& item, hise::javadoc::Binding help,
                                                         const hise::javadoc::Resource& source,
                                                         const Item& owner) const
{
	using juce::Result;
	using Help = hise::javadoc::Binding;
	if (parseResult.failed()) return parseResult;
	help.merge(explicitHelp);
	if (help.internal || owner.isInternal()) item.apiVisibility = ApiVisibility::Internal;
	constexpr bool isClass = std::is_same_v<D, Class>;
	auto path = owner.id.toString() + (&owner == &item ? String() : "." + name);
	for (auto link : help.links)
	{
		auto local = link.startsWith(owner.id.toString() + ".") ? link.substring(owner.id.toString().length() + 1) : link;
		if (link != owner.id.toString() && !Helpers::find(owner, local) && !source.containsTarget(link))
			return Result::fail(path + ": unresolved @see " + link);
	}
	for (const auto& m : help.members)
	{
		Item* target = nullptr;
		bool ambiguous = false;
		auto match = [&](Item* field)
		{
			if (field->id.toString() != m.id || m.id.startsWithChar('$')) return;
			if (target) ambiguous = true;
			target = field;
		};
		for (auto field : item.children)
		{
			if (field->id.toString() == "$templateParameters" && m.kind == "param")
			{
				for (auto parameter : field->children) match(parameter);
			}
			else if (m.kind == (isClass ? "member" : "param") && !field->matchesType(Item::DataType::Function))
				match(field);
		}
		if (!target || ambiguous)
			return Result::fail(path + (ambiguous ? ": ambiguous @" : ": unknown @") + m.kind + " " + m.id);
		auto text = Help::paragraphs(m.description, m.details);
		if (target->availability.isNotEmpty()) text << " " << target->availability;
		target->parse({ Key::description, text });
	}
	if (help.returns.isNotEmpty())
	{
		bool found = false;
		for (auto field : item.children)
			if (field->id.toString() == "$returnType")
			{
				field->parse({ Key::description, help.returns });
				found = true;
			}
		if (!found) return Result::fail(path + ": unexpected @returns");
	}
	auto text = Help::paragraphs(help.description, help.details);
	if (auto condition = Helpers::find(item, "$availability"))
		text << "\n\n" << condition->defaultValue.toString();
	if (!help.links.isEmpty()) text << "\n\nSee also: " << help.links.joinIntoString(", ");
	if (!help.tags.isEmpty()) text << "\n\nTags: " << help.tags.joinIntoString(", ");
	item.parse({ Key::description, text });
	item.example = help.exampleCode();
	int position = 0;
	for (const auto& note : help.notes)
	{
		auto kind = note.kind == "hint" ? Item::DataType::Hint : Item::DataType::Warning;
		auto* child = item.addAdmonition({ { Key::type, Item::getTypeString({ kind }) },
		                                    { Key::description, note.body } });
		if (!child) return Result::fail(path + ": invalid admonition");
		if (note.title.isNotEmpty()) child->id = juce::Identifier(note.title);
		item.admonitions.move(item.admonitions.size() - 1, position++);
	}
	return Result::ok();
}

juce::Result Class::bindMetadata(Item::Ptr& output, const hise::javadoc::Resource& source,
                                 DocumentationContext context) const
{
	using juce::Result;
	using Help = hise::javadoc::Binding;
	if (source.status().failed()) return source.status();
	auto item = buildMetadata(context);
	Help help;
	auto* type = source.find("class", name);
	auto* scope = source.find("namespace", name);
	if (type && scope) return Result::fail("Ambiguous class/namespace " + name);
	help.apply(type ? type : scope);
	for (auto child : item->children)
	{
		if (child->id.toString() == "$constants")
		{
			for (auto constant : child->children)
				if (auto* doc = source.find("field", name + "." + constant->id.toString()))
					if (doc->isInternal()) constant->apiVisibility = ApiVisibility::Internal;
		}
		else if (!child->id.toString().startsWithChar('$') && !child->matchesType(Item::DataType::Function))
		{
			auto id = child->id.toString();
			if (auto* doc = source.find("field", name + "." + id))
			{
				help.setMember("member", id, doc->getDescription(), doc->getDetails());
				if (doc->isInternal()) child->apiVisibility = ApiVisibility::Internal;
			}
		}
	}
	foldBuiltinHelp(help);
	if (auto r = finish(*item, help, source, *item); r.failed()) return r;

	std::set<String> matched;
	int index = item->children.size() - (int)methods.size();
	for (const auto& method : methods)
	{
		auto target = item->children[index++];
		auto id = name + "." + target->id.toString();
		juce::StringArray arguments, templates;
		Helpers::visitTypes(*target, [&](const String& spelling, bool isTemplate)
		{
			(isTemplate ? templates : arguments).add(spelling);
		});
		auto signature = id;
		if (!templates.isEmpty()) signature << "<" << templates.joinIntoString(",") << ">";
		signature << "(" << arguments.joinIntoString(",") << ")";
		const hise::javadoc::Documentation* exact = nullptr;
		if (auto r = source.resolveMethod(signature, exact); r.failed()) return r;
		if (exact && !matched.insert(source.signatureKey(signature)).second)
			return Result::fail("Ambiguous registration for " + signature);
		Help methodHelp;
		methodHelp.apply(source.find("method", id));
		methodHelp.apply(exact);
		foldBuiltinHelp(methodHelp);
		if (auto r = method.finish(*target, methodHelp, source, *item); r.failed()) return r;
	}
	if (item->isInternal())
	{
		for (auto child : item->children)
		{
			child->apiVisibility = ApiVisibility::Internal;
			if (child->id.toString() == "$constants" || child->id.toString() == "$aliases")
				for (auto symbol : child->children) symbol->apiVisibility = ApiVisibility::Internal;
		}
	}
	output = item;
	return Result::ok();
}

Item::Ptr Class::toMetadata(DocumentationContext context) const
{
	Item::Ptr output;
	if (auto r = bindMetadata(output, javadoc::getResource(), context); r.failed())
	{
		juce::Logger::writeToLog(r.getErrorMessage());
		return buildMetadata(context);
	}
	return output;
}
