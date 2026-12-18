#pragma once

namespace snex::docs
{
using Item = hise::ValidatedJSON::MetadataItem;
struct Helpers;

/** A value definition. Materialise a fresh tree for each consumer, never a global registry. */
struct Field
{
	juce::String type, name, description;
	juce::var defaultValue; // Void means required. Zero is a valid default.
};

/** Shared fluent operations preserve the concrete builder type and declaration order. */
template <typename Derived> struct Declaration
{
	Derived withDescription(const juce::String& text) const;
	Derived withExample(const juce::String& code) const;
	Derived withTypeTemplateParameter(const juce::String& id, const juce::String& help) const;
	Derived withVariadicTypeTemplateParameter(const juce::String& id, const juce::String& help) const;
	Derived withIntTemplateParameter(const juce::String& id, const juce::String& help) const;
	Derived withIntTemplateParameter(const juce::String& id, const juce::String& help, int defaultValue) const;

protected:
	explicit Declaration(const juce::String& id) : name(id) {}
	void appendParameters(Item& parent) const;
	juce::String name, description, example;

private:
	std::vector<Field> parameters;
};

struct Method : Declaration<Method>
{
	explicit Method(const juce::String& id) : Declaration(id) {}
	Method withReturnType(const juce::String& type, const juce::String& help) const;
	Method withArgument(const juce::String& type, const juce::String& id, const juce::String& help,
	                    juce::var defaultValue = {}) const;
	Method withAvailability(const juce::String& condition) const;
	Item::Ptr toMetadata() const;

private:
	juce::String availability;
	Field result;
	std::vector<Field> arguments;
};

struct Class : Declaration<Class>
{
	explicit Class(const juce::String& id) : Declaration(id) {}
	Class withInclude(const juce::String& library) const;
	Class withMember(const juce::String& type, const juce::String& id, const juce::String& help) const;
	Class withMethod(const Method& method) const;
	Item::Ptr toMetadata() const;

private:
	juce::String libraryId;
	std::vector<Field> members;
	std::vector<Method> methods;
};

struct Helpers
{
	/** Collect the documented API without creating a compiler or instantiating any template. */
	static Item::Ptr createApiMetadata();
	static hise::ValidatedJSON createApi();
	static void appendField(Item& parent, const Field& field);
	static const Item* find(const Item& parent, const juce::Identifier& id);
	static juce::String parameterHelp(const Item& parameter);
	static juce::String classHelp(const Item& type);
};
} // namespace snex::docs
