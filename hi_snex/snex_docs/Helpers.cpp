namespace snex::docs
{
using juce::String;
using Key = Item::Key;

template <typename D> D Declaration<D>::withDescription(const String& text) const
{
	auto copy = static_cast<const D&>(*this);
	copy.description = text.trim();
	return copy;
}

template <typename D> D Declaration<D>::withExample(const String& code) const
{
	auto copy = static_cast<const D&>(*this);
	copy.example = code.trim();
	return copy;
}

template <typename D> D Declaration<D>::withTypeTemplateParameter(const String& id, const String& help) const
{
	auto copy = static_cast<const D&>(*this);
	copy.parameters.push_back({ "typename", id, help });
	return copy;
}

template <typename D> D Declaration<D>::withVariadicTypeTemplateParameter(const String& id, const String& help) const
{
	auto copy = static_cast<const D&>(*this);
	copy.parameters.push_back({ "typename...", id, help });
	return copy;
}

template <typename D> D Declaration<D>::withIntTemplateParameter(const String& id, const String& help) const
{
	auto copy = static_cast<const D&>(*this);
	copy.parameters.push_back({ "int", id, help });
	return copy;
}

template <typename D> D Declaration<D>::withIntTemplateParameter(const String& id, const String& help, int value) const
{
	auto copy = withIntTemplateParameter(id, help);
	copy.parameters.back().defaultValue = value;
	return copy;
}

template <typename D> void Declaration<D>::appendParameters(Item& parent) const
{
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
	return copy;
}

Method Method::withArgument(const String& type, const String& id, const String& help, juce::var defaultValue) const
{
	auto copy = *this;
	copy.arguments.push_back({ type, id, help, defaultValue });
	return copy;
}

Method Method::withAvailability(const String& condition) const
{
	auto copy = *this;
	copy.availability = condition.trim();
	return copy;
}

Item::Ptr Method::toMetadata() const
{
	auto text = description;
	if (availability.isNotEmpty()) text << "\n\n" << availability;
	auto item = hise::ValidatedJSON::create({ { Key::id, name }, { Key::type, "function" },
		{ Key::description, text }, { Key::example, example } });
	if (result.type.isNotEmpty())
		Helpers::appendField(*item, result);
	for (const auto& arg : arguments)
		Helpers::appendField(*item, arg);
	// Keep the return value first and all positional arguments contiguous.
	appendParameters(*item);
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

Class Class::withMember(const String& type, const String& id, const String& help) const
{
	auto copy = *this;
	copy.members.push_back({ type, id, help });
	return copy;
}

Class Class::withMethod(const Method& method) const
{
	auto copy = *this;
	copy.methods.push_back(method);
	return copy;
}

Item::Ptr Class::toMetadata() const
{
	auto item = hise::ValidatedJSON::create({ { Key::id, name }, { Key::type, "JSON" },
		{ Key::description, description }, { Key::example, example } });
	appendParameters(*item);
	if (libraryId.isNotEmpty())
		item->addProperty({ { Key::id, "$include" }, { Key::defaultValue, libraryId } });
	for (const auto& member : members)
		Helpers::appendField(*item, member);
	for (const auto& method : methods)
		item->children.add(method.toMetadata());
	return item;
}

void Helpers::appendField(Item& parent, const Field& field)
{
	parent.addProperty({ { Key::id, field.name }, { Key::type, field.type }, { Key::description, field.description },
		{ Key::optional, !field.defaultValue.isVoid() }, { Key::defaultValue, field.defaultValue } });
}

const Item* Helpers::find(const Item& parent, const juce::Identifier& id)
{
	for (auto child : parent.children)
		if (child->id == id) return child;
	return nullptr;
}

String Helpers::parameterHelp(const Item& parameter)
{
	auto text = parameter.getQuotedId() + ": " + parameter.description;
	if (parameter.typeString == "typename...") text << " (variadic)";
	if (parameter.optional) text << " (default: `" << parameter.defaultValue.toString() << "`)";
	return text;
}

String Helpers::classHelp(const Item& type)
{
	auto text = type.description;
	if (auto lib = find(type, "$include"))
		text << "\n\n`#include <" << lib->defaultValue.toString() << ">`";
	if (auto group = find(type, "$templateParameters"))
		for (auto p : group->children)
			text << "\n- " << parameterHelp(*p);
	if (type.example.isNotEmpty())
		text << "\n```cpp\n" << type.example << "\n```";
	return text;
}

Item::Ptr Helpers::createApiMetadata()
{
	auto root = hise::ValidatedJSON::create({ { Key::id, "SNEX" }, { Key::type, "JSON" } });
	root->children.add(ModValue::create().toMetadata());
	root->children.add(PolyData::create().toMetadata());
	return root;
}

hise::ValidatedJSON Helpers::createApi()
{
	return hise::ValidatedJSON(createApiMetadata());
}
} // namespace snex::docs
