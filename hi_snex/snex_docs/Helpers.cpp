namespace snex::docs
{
using juce::String;
using Key = Item::Key;

template <typename D> D Declaration<D>::withJavadoc(const String& comment) const
{
	auto copy = static_cast<const D&>(*this);
	hise::javadoc::Binding parsed;
	if (auto r = parsed.apply(comment); r.failed())
	{
		copy.parseResult = r;
		return copy;
	}
	// Keep typed hints, nested examples and backend-specific filtering on the original path.
	for (const auto& note : parsed.notes)
		copy.admonitions.push_back({ note.kind == "hint" ? Item::DataType::Hint : Item::DataType::Warning,
		                              note.title, note.body });
	parsed.notes.clear();
	copy.explicitHelp.merge(parsed);
	return copy;
}

template <typename D> D Declaration<D>::withDescription(const String& text) const
{
	auto copy = static_cast<const D&>(*this);
	copy.explicitHelp.description = text.trim();
	return copy;
}

String Helpers::normaliseExample(const String& code)
{
	// Measure before trimming the first line. Never strip code from a less indented line.
	juce::StringArray result;
	int indent = 0;
	for (const auto& line : juce::StringArray::fromLines(code.trimEnd()))
	{
		if (!line.containsNonWhitespaceChars())
		{
			if (!result.isEmpty()) result.add(String());
			continue;
		}

		const int leading = line.length() - line.trimStart().length();
		if (result.isEmpty()) indent = leading;
		result.add(line.substring(juce::jmin(indent, leading)));
	}
	return result.joinIntoString("\n");
}

template <typename D> D Declaration<D>::withExample(const String& code) const
{
	auto copy = static_cast<const D&>(*this);
	copy.explicitHelp.examples.add({ Helpers::normaliseExample(code), "cpp" });
	return copy;
}

template <typename D> D Declaration<D>::withTypeTemplateParameter(const String& id, const String& help) const
{
	auto copy = static_cast<const D&>(*this);
	copy.parameters.push_back({ "typename", id, help });
	copy.explicitHelp.setMember("param", id, help);
	return copy;
}

template <typename D> D Declaration<D>::withVariadicTypeTemplateParameter(const String& id, const String& help) const
{
	auto copy = static_cast<const D&>(*this);
	copy.parameters.push_back({ "typename...", id, help });
	copy.explicitHelp.setMember("param", id, help);
	return copy;
}

template <typename D> D Declaration<D>::withIntTemplateParameter(const String& id, const String& help) const
{
	auto copy = static_cast<const D&>(*this);
	copy.parameters.push_back({ "int", id, help });
	copy.explicitHelp.setMember("param", id, help);
	return copy;
}

template <typename D> D Declaration<D>::withIntTemplateParameter(const String& id, const String& help, int value) const
{
	auto copy = withIntTemplateParameter(id, help);
	copy.parameters.back().defaultValue = value;
	return copy;
}

template <typename D> D Declaration<D>::withWarning(const String& text) const
{
	return withWarning(Warning().withDescription(text));
}

template <typename D> D Declaration<D>::withWarning(const Warning& warning) const
{
	auto copy = static_cast<const D&>(*this);
	copy.admonitions.push_back(warning);
	return copy;
}

template <typename D> D Declaration<D>::withHint(const String& text) const
{
	return withHint(Hint().withDescription(text));
}

template <typename D> D Declaration<D>::withHint(const Hint& hint) const
{
	auto copy = static_cast<const D&>(*this);
	copy.admonitions.push_back(hint);
	return copy;
}

template <typename D> void Declaration<D>::appendMetadata(Item& parent, DocumentationContext context) const
{
	for (const auto& note : admonitions)
	{
		if (context == DocumentationContext::Autocomplete && note.catalogueOnly) continue;
		auto* item = parent.addAdmonition({ { Key::type, Item::getTypeString({ note.kind }) },
			{ Key::backend, note.backend },
			{ Key::description, note.description }, { Key::example, note.example }, { Key::badExample, note.badExample } });
		if (item != nullptr && note.title.isNotEmpty()) item->id = juce::Identifier(note.title);
	}
	if (parameters.empty()) return;
	auto* group = parent.addProperty({ { Key::id, "$templateParameters" }, { Key::type, "JSON" } });
	for (const auto& p : parameters)
		Helpers::appendField(*group, p);
}

template struct Declaration<Class>;
template struct Declaration<Method>;

Method Method::withReturnType(const String& type, const String& help) const
{
	auto copy = *this;
	copy.result = { type, "$returnType", help };
	if (help.isNotEmpty()) copy.explicitHelp.returns = help;
	return copy;
}

Method Method::withArgument(const String& type, const String& id, const String& help, juce::var defaultValue) const
{
	auto copy = *this;
	copy.arguments.push_back({ type, id, help, defaultValue });
	copy.explicitHelp.setMember("param", id, help);
	return copy;
}

Method Method::withAvailability(const String& condition) const
{
	auto copy = *this;
	copy.availability = condition.trim();
	return copy;
}

void Method::addBackend(const String& id, const String& library, bool selected)
{
	auto hint = Hint("SIMD").withDescription("Optimized implementation using " + library + ".");
	hint.backend = id;
	hint.catalogueOnly = !selected;
	admonitions.push_back(hint);
}

Item::Ptr Method::toMetadata(DocumentationContext context) const
{
	// Standalone methods have no owner for automatic lookup, but still accept explicit prose.
	auto item = buildMetadata(context);
	if (auto r = finish(*item, {}, javadoc::getResource(), *item); r.failed())
	{
		juce::Logger::writeToLog(r.getErrorMessage());
		return buildMetadata(context);
	}
	return item;
}

Item::Ptr Method::buildMetadata(DocumentationContext context) const
{
	auto text = explicitHelp.description;
	if (availability.isNotEmpty()) text << "\n\n" << availability;
	auto item = hise::ValidatedJSON::create({ { Key::id, name }, { Key::type, "function" },
		{ Key::description, text }, { Key::example, explicitHelp.exampleCode() } });
	if (result.type.isNotEmpty())
		Helpers::appendField(*item, result);
	for (const auto& arg : arguments)
		Helpers::appendField(*item, arg);
	// Keep the return value first and all positional arguments contiguous.
	appendMetadata(*item, context);
	if (availability.isNotEmpty())
		item->addProperty({ { Key::id, "$availability" }, { Key::defaultValue, availability } });
	return item;
}

Class Class::withInclude(const String& library) const
{
	auto copy = *this;
	copy.libraryId = library.trim();
	return copy;
}

Class Class::withMember(const String& type, const String& id, const String& help,
                        const String& availability, ApiVisibility visibility) const
{
	auto copy = *this;
	copy.members.push_back({ type, id, help, {}, availability.trim(), visibility });
	copy.explicitHelp.setMember("member", id, help);
	return copy;
}

Class Class::withConstant(const String& type, const String& id, const String& help,
                          juce::var value, ApiVisibility visibility) const
{
	auto copy = *this;
	copy.constants.push_back({ type, id, help, value, {}, visibility });
	return copy;
}

Class Class::withAlias(const String& type, const String& id, const String& help) const
{
	auto copy = *this;
	copy.aliases.push_back({ type, id, help });
	return copy;
}

Class Class::withMethod(const Method& method) const &
{
	return Class(*this).withMethod(method);
}

Class Class::withMethod(const Method& method) &&
{
	// Reuse temporary builders instead of copying every preceding overload in a long chain.
	methods.push_back(method);
	return std::move(*this);
}

Item::Ptr Class::buildMetadata(DocumentationContext context) const
{
	auto item = hise::ValidatedJSON::create({ { Key::id, name }, { Key::type, "JSON" },
		{ Key::description, explicitHelp.description }, { Key::example, explicitHelp.exampleCode() } });
	appendMetadata(*item, context);
	if (libraryId.isNotEmpty())
		item->addProperty({ { Key::id, "$include" }, { Key::defaultValue, libraryId } });
	// Constants and aliases describe names in scope, not fields on an instance.
	auto addSymbols = [&](const char* directive, const std::vector<Field>& symbols)
	{
		if (symbols.empty()) return;
		auto* group = item->addProperty({ { Key::id, directive }, { Key::type, "JSON" } });
		for (const auto& symbol : symbols)
			if (auto* entry = group->addProperty({ { Key::id, symbol.name }, { Key::type, symbol.type },
				{ Key::description, symbol.description }, { Key::defaultValue, symbol.defaultValue } }))
				entry->apiVisibility = symbol.visibility;
	};
	addSymbols("$constants", constants);
	addSymbols("$aliases", aliases);
	for (const auto& member : members)
		Helpers::appendField(*item, member);
	for (const auto& method : methods)
		item->children.add(method.buildMetadata(context));
	return item;
}

#include "JavadocBinder.cpp"

void Helpers::appendField(Item& parent, const Field& field)
{
	auto text = field.description;
	const bool conditional = field.availability.isNotEmpty();
	if (conditional) text << " " << field.availability;
	// Primitive fields cannot contain directive children. Keep availability out of the evaluation tree.
	if (auto* entry = parent.addProperty({ { Key::id, field.name }, { Key::type, field.type }, { Key::description, text },
		{ Key::optional, conditional || !field.defaultValue.isVoid() }, { Key::defaultValue, field.defaultValue },
		{ Key::availability, field.availability } }))
		entry->apiVisibility = field.visibility;
}

const Item* Helpers::find(const Item& parent, const juce::Identifier& id)
{
	for (auto child : parent.children)
		if (child->id == id) return child;
	return nullptr;
}

bool Helpers::hasDocumentationTarget(const String& name)
{
	return javadoc::getResource().containsTarget(name);
}

void Helpers::appendTemplateHelp(String& text, const Item& group)
{
	text << "\n\n**Template parameters**\n";
	for (auto p : group.children)
		text << "\n- " << parameterHelp(*p);
}

String Helpers::parameterHelp(const Item& parameter)
{
	auto text = parameter.getQuotedId() + ": " + parameter.description;
	if (parameter.typeString == "typename...") text << " (variadic)";
	if (parameter.optional) text << " (default: `" << parameter.defaultValue.toString() << "`)";
	return text;
}

void Helpers::appendAdmonitions(String& text, const Item& owner, bool includeExamples)
{
	for (auto note : owner.admonitions)
	{
		String body = note->matchesType(Item::DataType::Warning) ? "**Warning" : "**Hint";
		if (note->backend.isNotEmpty()) body = "**Info";
		if (note->id.isValid()) body << ": " << note->id.toString();
		body << "**: " << note->description;
		if (includeExamples && note->badExample.isNotEmpty())
			body << "\n\n**Avoid:**\n```cpp\n" << note->badExample << "\n```";
		if (includeExamples && note->example.isNotEmpty())
			body << "\n\n**Example:**\n```cpp\n" << note->example << "\n```";
		text << "\n\n> " << body.replace("\n", "\n> ");
	}
}

String Helpers::classHelp(const Item& type)
{
	auto text = type.description;
	if (auto lib = find(type, "$include"))
		text << "\n\n`#include <" << lib->defaultValue.toString() << ">`";
	if (auto group = find(type, "$templateParameters"))
		for (auto p : group->children)
			text << "\n- " << parameterHelp(*p);
	appendAdmonitions(text, type, true);
	if (type.example.isNotEmpty())
		text << "\n\n```cpp\n" << type.example << "\n```";
	return text;
}

String Helpers::methodSignature(const Item& method)
{
	String prefix, result = "void";
	juce::StringArray args;
	auto declaration = [](const Item& field)
	{
		auto text = field.typeString + " " + field.id.toString();
		if (field.optional) text << " = " << field.defaultValue.toString();
		return text;
	};
	if (auto group = find(method, "$templateParameters"))
	{
		juce::StringArray params;
		for (auto p : group->children) params.add(declaration(*p));
		prefix << "template <" << params.joinIntoString(", ") << "> ";
	}
	for (auto field : method.children)
	{
		if (field->id == juce::Identifier("$returnType"))
			result = field->typeString;
		else if (!field->id.toString().startsWithChar('$'))
			args.add(declaration(*field));
	}
	return prefix + result + " " + method.id.toString() + "(" + args.joinIntoString(", ") + ")";
}

Item::Ptr Helpers::createApiMetadata()
{
	auto root = hise::ValidatedJSON::create({ { Key::id, "SNEX" }, { Key::type, "JSON" } });
	root->children.add(Globals::create().toMetadata());
	root->children.add(ChannelPtr::create().toMetadata());
	root->children.add(DataReadLock::create().toMetadata());
	root->children.add(ExternalData::create().toMetadata());
	root->children.add(ExternalFunction::create().toMetadata());
	root->children.add(ExternalFunctionMap::create().toMetadata());
	root->children.add(FFTInfo::create().toMetadata());
	root->children.add(FrameProcessor::create().toMetadata());
	root->children.add(HiseEvent::create().toMetadata());
	root->children.add(Math::create().toMetadata());
	root->children.add(ModValue::create().toMetadata());
	root->children.add(MonoSample::create().toMetadata());
	root->children.add(OscProcessData::create().toMetadata());
	root->children.add(PolyData::create().toMetadata());
	root->children.add(PrepareSpecs::create().toMetadata());
	root->children.add(ProcessData::create().toMetadata());
	root->children.add(ProcessDataDyn::create().toMetadata());
	root->children.add(RuntimeTargetConnection::create().toMetadata());
	root->children.add(RuntimeTargetFixed::create().toMetadata());
	root->children.add(StereoSample::create().toMetadata());
	root->children.add(index::clamped::create().toMetadata());
	root->children.add(index::wrapped::create().toMetadata());
	root->children.add(index::looped::create().toMetadata());
	root->children.add(index::unsafe::create().toMetadata());
	root->children.add(index::normalised::create().toMetadata());
	root->children.add(index::unscaled::create().toMetadata());
	root->children.add(index::lerp::create().toMetadata());
	root->children.add(index::hermite::create().toMetadata());
	root->children.add(ranges::create().toMetadata());
	root->children.add(ranges::Identity::create().toMetadata());
	root->children.add(span::create().toMetadata());
	root->children.add(dyn::create().toMetadata());
	root->children.add(heap::create().toMetadata());
	root->children.add(sfloat::create().toMetadata());
	root->children.add(sdouble::create().toMetadata());
	::snex::ExternalData::forEachType([&](auto kind)
	{
		root->children.add(DataPolicy::create(false, kind).toMetadata());
		root->children.add(DataPolicy::create(true, kind).toMetadata());
	});
	addParameterContainerDocs(*root);
	addWrapperDocs(*root);
	addSampleAnalysisDocs(*root);
#if SNEX_HAS_NODE_DOCUMENTATION
	if (auto node = nodes::reverb(DocumentationContext::Catalogue)) root->children.add(node);
#endif
	return root;
}

void Helpers::retainPublicApi(Item& root)
{
	for (int i = root.children.size(); --i >= 0;)
	{
		auto child = root.children[i];
		if (child->isInternal())
			root.children.remove(i);
		else
			retainPublicApi(*child);
	}
}

hise::ValidatedJSON Helpers::createApi()
{
	auto root = createApiMetadata();
	retainPublicApi(*root);
	return hise::ValidatedJSON(root);
}
} // namespace snex::docs
