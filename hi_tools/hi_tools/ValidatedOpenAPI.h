#pragma once

namespace hise
{
/** Project a class catalogue onto documentation-only OpenAPI operations. No metadata evaluation.
    Include this header in the consuming tool only. Override the hooks for native types and examples.
*/
struct ValidatedJSON::OpenAPI
{
	using Item = MetadataItem;

	virtual ~OpenAPI() = default;

	var createDocument(const ValidatedJSON& api, const String& title, const String& version) const
	{
		auto info = object({ { "title", title }, { "version", version },
			{ "description", "Reference only. Paths describe native methods, not callable HTTP endpoints." } });
		Array<var> tags;
		auto schemas = object();
		auto paths = object();
		StringArray operationIds;

		for (auto type : api.data->children)
		{
			const auto name = type->id.toString();
			auto schema = object({ { "type", "object" }, { "description", type->description } });
			describeClass(*type, *schema.getDynamicObject());
			addAdmonitions(*type, schema);
			tags.add(object({ { "name", name }, { "description", schema["description"] } }));
			Properties members;
			StringArray methodNames, overloaded;
			for (auto child : type->children)
				if (child->matchesType(Item::DataType::Function) && !methodNames.addIfNotAlreadyThere(child->id.toString()))
					overloaded.addIfNotAlreadyThere(child->id.toString());

			for (auto child : type->children)
			{
				const auto id = child->id.toString();
				if (child->matchesType(Item::DataType::Function))
				{
					const auto key = overloaded.contains(id) ? id + overloadSuffix(*child) : id;
					auto op = operation(name, *child, key);
					if (!operationIds.addIfNotAlreadyThere(op["operationId"].toString()))
						throw Result::fail("Duplicate operation: " + name + "::" + id);
					addUnique(paths, Identifier("/" + name + "/" + key), object({ { "post", op } }));
				}
				else if (!id.startsWithChar('$'))
					members.add(*child, fieldSchema(*child));
			}
			members.applyTo(schema);
			addUnique(schemas, schemaId(*type), schema);
		}

		return object({ { "openapi", "3.0.3" }, { "info", info }, { "tags", tags }, { "paths", paths },
			{ "components", object({ { "schemas", schemas } }) } });
	}

protected:
	static var object(std::initializer_list<std::pair<Identifier, var>> entries = {})
	{
		var result(new DynamicObject());
		for (const auto& entry : entries)
			result.getDynamicObject()->setProperty(entry.first, entry.second);
		return result;
	}

	virtual var fieldSchema(const Item& field) const
	{
		if (field.matchesType(Item::DataType::Integer))
			return object({ { "type", "integer" }, { "format", "int32" } });
		if (field.matchesType(Item::DataType::Double))
			return object({ { "type", "number" }, { "format", "double" } });
		if (field.matchesType(Item::DataType::String))
			return object({ { "type", "string" } });
		return object();
	}

	virtual Identifier schemaId(const Item& type) const { return type.id; }
	virtual String overloadSuffix(const Item&) const { return {}; }
	virtual void describeClass(const Item&, DynamicObject&) const {}
	virtual void describeMethod(const Item&, DynamicObject&) const {}

private:
	static void addAdmonitions(const Item& owner, var& target)
	{
		if (owner.admonitions.isEmpty()) return;
		Array<var> entries;
		for (auto item : owner.admonitions)
		{
			auto entry = object({ { "type", item->typeString }, { "description", item->description } });
			auto* fields = entry.getDynamicObject();
			if (item->id.isValid()) fields->setProperty("title", item->id.toString());
			if (item->example.isNotEmpty()) fields->setProperty("example", item->example);
			if (item->backend.isNotEmpty()) fields->setProperty("backend", item->backend);
			if (item->badExample.isNotEmpty()) fields->setProperty("badExample", item->badExample);
			entries.add(entry);
		}
		target.getDynamicObject()->setProperty("x-admonitions", entries);
	}

protected:
	static void addUnique(var& target, const Identifier& name, const var& value)
	{
		auto* obj = target.getDynamicObject();
		if (!name.isValid() || obj->hasProperty(name))
			throw Result::fail("Missing or duplicate OpenAPI key: " + name.toString());
		obj->setProperty(name, value);
	}

private:
	struct Properties
	{
		var fields = object();
		StringArray required;

		void add(const Item& field, var schema)
		{
			addAdmonitions(field, schema);
			schema.getDynamicObject()->setProperty("description", field.description);
			if (field.optional && !field.defaultValue.isVoid())
				schema.getDynamicObject()->setProperty("default", field.defaultValue);
			addUnique(fields, field.id, schema);
			if (!field.optional)
				required.add(field.id.toString());
		}

		bool isEmpty() const { return fields.getDynamicObject()->getProperties().size() == 0; }

		void applyTo(var& schema) const
		{
			if (!isEmpty())
				schema.getDynamicObject()->setProperty("properties", fields);
			if (!required.isEmpty())
				schema.getDynamicObject()->setProperty("required", required);
		}
	};

	static var content(const var& schema)
	{
		return object({ { "application/json", object({ { "schema", schema } }) } });
	}

	var operation(const String& owner, const Item& method, const String& key) const
	{
		const auto name = method.id.toString();
		auto op = object({ { "tags", StringArray { owner } }, { "operationId", owner + "_" + key },
			{ "summary", name }, { "description", method.description } });
		Properties args;
		var responses;
		for (auto field : method.children)
		{
			if (field->id == Identifier("$returnType"))
			{
				auto result = object({ { "description", field->description }, { "content", content(fieldSchema(*field)) } });
				addAdmonitions(*field, result);
				responses = object({ { "200", result } });
			}
			else if (!field->id.toString().startsWithChar('$'))
				args.add(*field, fieldSchema(*field));
		}
		if (!args.isEmpty())
		{
			auto schema = object({ { "type", "object" } });
			args.applyTo(schema);
			auto body = object({ { "required", !args.required.isEmpty() }, { "content", content(schema) } });
			op.getDynamicObject()->setProperty("requestBody", body);
		}
		if (responses.isVoid())
			responses = object({ { "204", object({ { "description", "No return value." } }) } });
		op.getDynamicObject()->setProperty("responses", responses);
		describeMethod(method, *op.getDynamicObject());
		addAdmonitions(method, op);
		return op;
	}
};
} // namespace hise
