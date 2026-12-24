#pragma once

namespace snex::docs
{
using Item = hise::ValidatedJSON::MetadataItem;
enum class DocumentationContext { Catalogue, Autocomplete };

/** A value definition. Materialise a fresh tree for each consumer, never a global registry. */
struct Field
{
	juce::String type, name, description;
	juce::var defaultValue; // Zero is a valid default.
	juce::String availability; // Conditional members are optional but have no default.
};

struct Helpers
{
	/** Collect the documented API without creating a compiler or instantiating any template. */
	static Item::Ptr createApiMetadata();
	static hise::ValidatedJSON createApi();
	static void appendField(Item& parent, const Field& field);
	static const Item* find(const Item& parent, const juce::Identifier& id);
	static juce::String parameterHelp(const Item& parameter);
	static void appendTemplateHelp(juce::String& text, const Item& group);
	static juce::String classHelp(const Item& type);
	static void appendAdmonitions(juce::String& text, const Item& owner, bool includeExamples);
	static juce::String methodSignature(const Item& method);
	static juce::String normaliseExample(const juce::String& code);
};

/** Value data shared by the two typed builders. The title is optional and need not be unique. */
struct Admonition
{
	Item::DataType kind;
	juce::String title, description, example, badExample, backend;
	bool catalogueOnly = false;
};

template <Item::DataType Kind> struct AdmonitionBuilder : Admonition
{
	explicit AdmonitionBuilder(const juce::String& heading = {}) : Admonition { Kind, heading } {}

	AdmonitionBuilder withDescription(const juce::String& text) const
	{
		auto copy = *this;
		copy.description = text.trim();
		return copy;
	}

	AdmonitionBuilder withExample(const juce::String& code) const
	{
		auto copy = *this;
		copy.example = Helpers::normaliseExample(code);
		return copy;
	}

	AdmonitionBuilder withBadExample(const juce::String& code) const
	{
		auto copy = *this;
		copy.badExample = Helpers::normaliseExample(code);
		return copy;
	}
};

using Warning = AdmonitionBuilder<Item::DataType::Warning>;
using Hint = AdmonitionBuilder<Item::DataType::Hint>;

/** Shared fluent operations preserve the concrete builder type and declaration order. */
template <typename Derived> struct Declaration
{
	Derived withDescription(const juce::String& text) const;
	Derived withExample(const juce::String& code) const;
	Derived withWarning(const juce::String& text) const;
	Derived withWarning(const Warning& warning) const;
	Derived withHint(const juce::String& text) const;
	Derived withHint(const Hint& hint) const;
	Derived withTypeTemplateParameter(const juce::String& id, const juce::String& help) const;
	Derived withVariadicTypeTemplateParameter(const juce::String& id, const juce::String& help) const;
	Derived withIntTemplateParameter(const juce::String& id, const juce::String& help) const;
	Derived withIntTemplateParameter(const juce::String& id, const juce::String& help, int defaultValue) const;

protected:
	explicit Declaration(const juce::String& id) : name(id) {}
	void appendMetadata(Item& parent, DocumentationContext context) const;
	juce::String name, description, example;
	std::vector<Admonition> admonitions;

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
	Item::Ptr toMetadata(DocumentationContext context = DocumentationContext::Catalogue) const;

	template <hise::VectorMath::Operation O> Method withVectorMath() const
	{
		using VM = hise::VectorMath;
		using B = VM::Backend;
		constexpr auto selected = VM::resolveBackend<O>();
		auto copy = *this;
		if constexpr (VM::isImplemented<O, B::XSIMD>())
			copy.addBackend("xsimd", "XSIMD", selected == B::XSIMD);
		if constexpr (VM::isImplemented<O, B::VendorLibrary>())
		{
			copy.addBackend("ipp", "Intel IPP", selected == B::VendorLibrary && usesIPP);
			copy.addBackend("accelerate", "Apple Accelerate", selected == B::VendorLibrary && !usesIPP);
		}
		if constexpr (VM::isImplemented<O, B::Juce>())
			copy.addBackend("juce", "JUCE FloatVectorOperations", selected == B::Juce);
		return copy;
	}

private:
#if HISE_VECTOR_MATH_IPP
	static constexpr bool usesIPP = true;
#else
	static constexpr bool usesIPP = false;
#endif
	void addBackend(const juce::String& id, const juce::String& library, bool selected);
	juce::String availability;
	Field result;
	std::vector<Field> arguments;
};

struct Class : Declaration<Class>
{
	explicit Class(const juce::String& id) : Declaration(id) {}
	Class withInclude(const juce::String& library) const;
	Class withMember(const juce::String& type, const juce::String& id, const juce::String& help,
	                 const juce::String& availability = {}) const;
	Class withConstant(const juce::String& type, const juce::String& id, const juce::String& help,
	                   juce::var value = {}) const;
	Class withAlias(const juce::String& type, const juce::String& id, const juce::String& help) const;
	Class withMethod(const Method& method) const &;
	Class withMethod(const Method& method) &&;
	Item::Ptr toMetadata(DocumentationContext context = DocumentationContext::Catalogue) const;

private:
	juce::String libraryId;
	std::vector<Field> members, constants, aliases;
	std::vector<Method> methods;
};
} // namespace snex::docs
