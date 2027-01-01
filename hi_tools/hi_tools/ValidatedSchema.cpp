namespace hise
{
namespace schema_detail
{
using Type = ValidatedJSON::MetadataItem::DataType;

static bool number(const var& v)
{
	return v.isInt() || v.isInt64() || (v.isDouble() && std::isfinite((double)v));
}

static bool less(const var& a, const var& b)
{
	if (!a.isDouble() && !b.isDouble()) return (int64)a < (int64)b;
	if (a.isDouble() && b.isDouble()) return (double)a < (double)b;

	// Do not round a 64-bit integer to the adjacent double at a schema boundary.
	const bool integerFirst = !a.isDouble();
	const int64 integer = integerFirst ? (int64)a : (int64)b;
	const double real = integerFirst ? (double)b : (double)a;
	const double limit = std::ldexp(1.0, 63);
	if (real >= limit) return integerFirst;
	if (real < -limit) return !integerFirst;
	const auto truncated = (int64)real;
	if (integer != truncated) return integerFirst ? integer < truncated : truncated < integer;
	return integerFirst ? (double)truncated < real : real < (double)truncated;
}

static void require(bool condition, const String& path, const String& message)
{
	if (!condition) throw Result::fail(path + ": " + message);
}

static String typeName(Type type)
{
	switch (type)
	{
	case Type::Boolean: return "boolean";
	case Type::Integer: return "integer";
	case Type::Double: return "number";
	case Type::String:
	case Type::Enum: return "string";
	case Type::Array: return "array";
	case Type::Nested: return "object";
	default: return {};
	}
}
}

bool ValidatedJSON::Schema::isFunction(const var& value)
{
	// JUCE script functions are DynamicObjects, unlike native var methods.
	static const auto typeOf = JavascriptEngine().getRootObjectProperties()["typeof"].getNativeFunction();
	return typeOf && typeOf({ var(), &value, 1 }).toString() == "function";
}

ValidatedJSON::Error ValidatedJSON::Schema::checkJSON(const var& value, const String& path, int depth)
{
	if (depth > 64)
		return Error().withErrorType(Error::ErrorType::InvalidValue).withParent(path)
			.withErrorMessage("JSON nesting exceeds 64 levels");
	if (value.isVoid() || value.isString() || value.isBool() || schema_detail::number(value))
		return Error::ok();
	if (auto* list = value.getArray())
	{
		for (int i = 0; i < list->size(); ++i)
		{
			auto error = checkJSON(list->getReference(i), path + "[" + String(i) + "]", depth + 1);
			if (!error.wasOk()) return error;
		}
		return Error::ok();
	}
	if (value.getDynamicObject() && !isFunction(value))
	{
		for (const auto& pair : value.getDynamicObject()->getProperties())
		{
			auto error = checkJSON(pair.value, path + "." + pair.name.toString(), depth + 1);
			if (!error.wasOk()) return error;
		}
		return Error::ok();
	}
	return Error().withErrorType(Error::ErrorType::InvalidValue).withParent(path)
		.withErrorMessage("Not a JSON value");
}

ValidatedJSON::Error ValidatedJSON::Schema::checkBounds(const Item& field, const var& value)
{
	using namespace schema_detail;
	const bool list = value.isArray();
	const auto& lower = list ? field.minItems : field.minimum;
	const auto& upper = list ? field.maxItems : field.maximum;
	if (lower.isVoid() && upper.isVoid()) return Error::ok();
	const var actual = list ? var(value.size()) : value;
	if (!lower.isVoid() && less(actual, lower))
		return Error().withErrorType(Error::ErrorType::InvalidValue).withParent(field.id.toString())
			.withErrorMessage(String(list ? "minItems: " : "minimum: ") + lower.toString());
	if (!upper.isVoid() && less(upper, actual))
		return Error().withErrorType(Error::ErrorType::InvalidValue).withParent(field.id.toString())
			.withErrorMessage(String(list ? "maxItems: " : "maximum: ") + upper.toString());
	return Error::ok();
}

ValidatedJSON::MetadataItem::Ptr ValidatedJSON::Schema::read(const var& schema, const Identifier& id,
                                                            const String& path)
{
	using namespace schema_detail;
	using K = Item::Key;
	auto* object = schema.getDynamicObject();
	require(object != nullptr, path, "Expected a schema object");
	const auto& fields = object->getProperties();
	const auto type = schema["type"].toString();
	String native;
	if (type == "object") native = "JSON";
	else if (type == "integer") native = "int";
	else if (type == "number") native = "double";
	else if (type == "boolean") native = "bool";
	else if (type == "string") native = "String";
	else if (type == "array") native = "Array[JSON]";
	require(schema["type"].isString() && native.isNotEmpty(), path + ".type", "Missing or unsupported type");
	Item::Ptr item = new Item({ { K::id, id.toString() }, { K::type, native } });
	item->strict = true;
	for (const auto& pair : fields)
	{
		const auto key = pair.name.toString();
		const auto location = path + "." + key;
		const auto& v = pair.value;
		if (key == "type") continue;
		if (key == "description")
		{
			require(v.isString(), location, "Expected a string");
			item->description = v.toString();
		}
		else if (key == "default")
		{
			item->hasDefault = true;
			item->defaultValue = v.clone();
		}
		else if (type == "object" && (key == "properties" || key == "required")) continue;
		else if (type == "object" && key == "additionalProperties")
		{
			require(v.isBool(), location, "Only boolean additionalProperties is supported");
			item->additionalProperties = v;
		}
		else if (type == "array" && key == "items") continue;
		else if (type == "array" && (key == "minItems" || key == "maxItems"))
		{
			require(number(v) && (double)v >= 0 && std::trunc((double)v) == (double)v,
			        location, "Expected a non-negative integer");
			(key == "minItems" ? item->minItems : item->maxItems) = v;
		}
		else if ((type == "integer" || type == "number") && (key == "minimum" || key == "maximum"))
		{
			require(number(v), location, "Expected a finite number");
			(key == "minimum" ? item->minimum : item->maximum) = v;
		}
		else if (type == "string" && key == "enum")
		{
			require(v.isArray() && v.size() > 0, location, "Expected a non-empty array of strings");
			for (int i = 0; i < v.size(); ++i)
				require(v[i].isString() && item->options.addIfNotAlreadyThere(v[i].toString()),
				        location + "[" + String(i) + "]", "Expected a unique string");
			item->allowedTypes = { Type::Enum };
			item->typeString = "enum:" + item->options.joinIntoString(",");
		}
		else throw Result::fail(location + ": Unsupported keyword for " + type);
	}
	if (!item->minimum.isVoid() && !item->maximum.isVoid())
		require(!less(item->maximum, item->minimum), path + ".maximum", "Less than minimum");
	if (!item->minItems.isVoid() && !item->maxItems.isVoid())
		require(!less(item->maxItems, item->minItems), path + ".maxItems", "Less than minItems");
	if (type == "array")
	{
		auto element = read(schema["items"], "item", path + ".items");
		item->children.add(element.get());
		item->allowedElementTypes = element->allowedTypes;
		item->elementTypeString = element->typeString;
		item->typeString = "Array[" + element->typeString + "]";
	}
	if (type == "object")
	{
		auto* properties = schema["properties"].getDynamicObject();
		require(!fields.contains("properties") || properties, path + ".properties", "Expected an object");
		StringArray names;
		if (fields.contains("required"))
		{
			const auto& list = schema["required"];
			require(list.isArray(), path + ".required", "Expected a list of property names");
			for (int i = 0; i < list.size(); ++i)
			{
				auto name = list[i].toString();
				require(list[i].isString() && name.isNotEmpty() && properties && properties->hasProperty(name)
				        && names.addIfNotAlreadyThere(name), path + ".required[" + String(i) + "]",
				        "Expected a unique declared property name");
			}
		}
		if (properties)
			for (const auto& pair : properties->getProperties())
			{
				auto child = read(pair.value, pair.name, path + ".properties." + pair.name.toString());
				child->optional = !names.contains(pair.name.toString());
				item->children.add(child.get());
			}
	}
	return item;
}

var ValidatedJSON::Schema::write(const Item& field, const String& path, bool openAPI)
{
	using namespace schema_detail;
	var result(new DynamicObject());
	auto* out = result.getDynamicObject();
	const auto kind = field.allowedTypes.size() == 1 ? field.allowedTypes.front() : Type::Unknown;
	const auto type = typeName(kind);
	if (openAPI && type.isEmpty()) return result; // Native symbolic types have their own exporter hooks.
	require(type.isNotEmpty(), path, "No single JSON type for " + field.typeString);
	out->setProperty("type", type);
	if (openAPI && kind == Type::Integer && !field.strict) out->setProperty("format", "int32");
	if (openAPI && kind == Type::Double) out->setProperty("format", "double");
	if (field.description.isNotEmpty()) out->setProperty("description", field.description);
	if (field.hasDefault || !field.defaultValue.isVoid())
	{
		auto error = checkJSON(field.defaultValue, path + ".default");
		if (!error.wasOk()) throw Result::fail(error.getErrorMessage());
		out->setProperty("default", field.defaultValue.clone());
	}
	auto add = [&](const Identifier& key, const var& value)
	{
		if (!value.isVoid()) out->setProperty(key, value);
	};
	add("minimum", field.minimum);
	add("maximum", field.maximum);
	add("minItems", field.minItems);
	add("maxItems", field.maxItems);
	add("additionalProperties", field.additionalProperties);
	if (kind == Type::Enum) out->setProperty("enum", var(field.options));
	if (kind == Type::Nested)
	{
		var properties(new DynamicObject());
		StringArray required;
		for (const auto* child : field.children)
		{
			auto childPath = path + ".properties." + child->id.toString();
			require(child->id.isValid() && !properties.hasProperty(child->id), childPath, "Missing or duplicate ID");
			properties.getDynamicObject()->setProperty(child->id, write(*child, childPath, openAPI));
			if (!child->optional) required.add(child->id.toString());
		}
		out->setProperty("properties", properties);
		if (!required.isEmpty()) out->setProperty("required", var(required));
	}
	else if (kind == Type::Array)
	{
		const auto itemPath = path + ".items";
		require(field.allowedElementTypes.size() == 1, itemPath, "Expected a single item type");
		if (field.children.size() == 1)
		{
			require(field.children[0]->allowedTypes == field.allowedElementTypes, itemPath, "Conflicting item type");
			out->setProperty("items", write(*field.children[0], itemPath, openAPI));
		}
		else
		{
			require(field.children.isEmpty() && !field.matchesElementType(Type::Nested), itemPath,
			        "Expected one item schema for Array[JSON]");
			Item element({ { Item::Key::type, field.elementTypeString } });
			out->setProperty("items", write(element, itemPath, openAPI));
		}
	}
	else require(field.children.isEmpty(), path, "Scalar field cannot have children");
	return result;
}

Result ValidatedJSON::Schema::importSchema(ValidatedJSON& destination, const Identifier& name, const var& schema)
{
	if (!name.isValid()) return Result::fail("Missing schema name");
	auto error = checkJSON(schema, name.toString());
	if (!error.wasOk()) return Result::fail(error.getErrorMessage());
	try
	{
		destination = ValidatedJSON(read(schema, name, name.toString()));
		return Result::ok();
	}
	catch (const Result& failure) { return failure; }
}

Result ValidatedJSON::Schema::exportSchema(var& destination, const ValidatedJSON& source)
{
	if (!source.data) return Result::fail("Missing metadata");
	try
	{
		const auto id = source.data->id;
		auto schema = write(*source.data, id.toString(), false);
		ValidatedJSON check(nullptr);
		auto status = importSchema(check, id, schema);
		if (status.wasOk()) destination = schema;
		return status;
	}
	catch (const Result& failure) { return failure; }
}

Result ValidatedJSON::Schema::fromMetadata(ValidatedJSON& destination, const ValidatedJSON& source)
{
	if (!source.data) return Result::fail("Missing metadata");
	try
	{
		const auto id = source.data->id;
		return importSchema(destination, id, write(*source.data, id.toString(), false));
	}
	catch (const Result& failure) { return failure; }
}
}
