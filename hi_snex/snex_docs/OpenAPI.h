#pragma once
#include "../../hi_tools/hi_tools/ValidatedOpenAPI.h"

namespace snex::docs
{
struct OpenAPI : hise::ValidatedJSON::OpenAPI
{
	juce::var fieldSchema(const Item& field) const override
	{
		auto type = field.typeString.trimCharactersAtEnd("&");
		if (type.startsWith("const "))
			type = type.substring(6);

		// Leave symbolic types unconstrained rather than inventing a JSON type or a dangling $ref.
		auto schema = object({ { "x-snex-type", field.typeString } });
		auto* properties = schema.getDynamicObject();
		if (field.availability.isNotEmpty())
			properties->setProperty("x-snex-availability", field.availability);
		if (type.startsWith("static ")) type = type.substring(7);
		if (type == "int" || type == "double" || type == "float")
		{
			properties->setProperty("type", type == "int" ? "integer" : "number");
			properties->setProperty("format", type == "int" ? juce::String("int32") : type);
		}
		return schema;
	}

	juce::Identifier schemaId(const Item& type) const override
	{
		// OpenAPI component keys cannot contain colons. Keep the native name in tags and paths.
		return juce::Identifier(type.id.toString().replace("::", "."));
	}

	juce::String overloadSuffix(const Item& method) const override
	{
		// Stable across registration order, prose edits, defaults and argument renames.
		juce::String key;
		if (auto group = Helpers::find(method, "$templateParameters"))
			for (auto p : group->children) key << "<" << p->typeString << ">";
		for (auto field : method.children)
			if (!field->id.toString().startsWithChar('$')) key << "(" << field->typeString << ")";
		return "-" + juce::String::toHexString(key.hashCode64());
	}

	static void templates(const Item& owner, juce::DynamicObject& target, juce::String& text)
	{
		auto group = Helpers::find(owner, "$templateParameters");
		if (group == nullptr) return;
		juce::Array<juce::var> parameters;
		text << "\n\n**Template parameters**\n";
		for (auto p : group->children)
		{
			text << "\n- " << Helpers::parameterHelp(*p);
			auto parameter = object({ { "name", p->id.toString() }, { "type", p->typeString },
				{ "description", p->description } });
			if (p->typeString == "typename...") parameter.getDynamicObject()->setProperty("variadic", true);
			if (p->optional)
				parameter.getDynamicObject()->setProperty("default", p->defaultValue);
			parameters.add(parameter);
		}
		target.setProperty("x-snex-template-parameters", parameters);
	}

	void describeClass(const Item& type, juce::DynamicObject& schema) const override
	{
		auto text = type.description;
		if (type.id != schemaId(type)) schema.setProperty("x-snex-name", type.id.toString());
		if (auto lib = Helpers::find(type, "$include"))
		{
			schema.setProperty("x-snex-include", lib->defaultValue);
			text << "\n\n`#include <" << lib->defaultValue.toString() << ">`";
		}
		for (auto directive : { "$constants", "$aliases" })
		{
			if (auto group = Helpers::find(type, directive))
			{
				auto symbols = object();
				for (auto field : group->children)
				{
					auto entry = fieldSchema(*field);
					entry.getDynamicObject()->setProperty("description", field->description);
					if (!field->defaultValue.isVoid())
						entry.getDynamicObject()->setProperty("value", field->defaultValue);
					addUnique(symbols, field->id, entry);
				}
				schema.setProperty("x-snex-" + juce::String(directive).substring(1), symbols);
			}
		}
		templates(type, schema, text);
		if (type.example.isNotEmpty())
		{
			text << "\n\n```cpp\n" << type.example << "\n```";
			schema.setProperty("x-snex-example", type.example);
		}
		schema.setProperty("description", text);
	}

	void describeMethod(const Item& method, juce::DynamicObject& op) const override
	{
		auto text = method.description;
		templates(method, op, text);
		op.setProperty("description", text);
		if (auto condition = Helpers::find(method, "$availability"))
			op.setProperty("x-snex-availability", condition->defaultValue);
		auto signature = Helpers::methodSignature(method);
		op.setProperty("summary", signature);
		op.setProperty("x-snex-signature", signature);
		if (method.example.isNotEmpty())
		{
			auto sample = object({ { "lang", "cpp" }, { "label", "SNEX" }, { "source", method.example } });
			op.setProperty("x-codeSamples", juce::Array<juce::var> { sample });
		}
	}
};
} // namespace snex::docs
