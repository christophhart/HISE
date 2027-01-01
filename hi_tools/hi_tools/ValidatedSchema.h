#pragma once

namespace hise
{
/** The JSON-only subset of ValidatedJSON. No HTTP envelope or transport-specific types.
    Import once per independent worker. Copies of a validator still alias its evaluation state.
    Import and export leave the destination untouched on failure. */
struct ValidatedJSON::Schema
{
	using Item = MetadataItem;

	static Result importSchema(ValidatedJSON& destination, const Identifier& name, const var& schema);
	static Result fromMetadata(ValidatedJSON& destination, const ValidatedJSON& source);
	static Result exportSchema(var& destination, const ValidatedJSON& source);

	/** Checks detached values, including unconstrained fields. Void represents JSON null. */
	static Error checkJSON(const var& value, const String& path = "$", int depth = 0);

private:
	friend struct ValidatedJSON::MetadataItem;
	friend struct ValidatedJSON::OpenAPI;
	static bool isFunction(const var& value);
	static Error checkBounds(const Item& field, const var& value);
	static Item::Ptr read(const var& schema, const Identifier& id, const String& path);
	static var write(const Item& field, const String& path, bool openAPI);
};
}
