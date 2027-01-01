#include "ValidatedOpenAPI.h"

namespace hise
{
struct ValidatedSchemaTests : public UnitTest
{
	ValidatedSchemaTests() : UnitTest("JSON Schema tests") {}
	using V = ValidatedJSON;
	using K = V::MetadataItem::Key;
	using E = V::Error::ErrorType;
	using Schema = V::Schema;

	void runTest() override
	{
		/** Setup: Independent legacy and strict views of native metadata.
		 *  Scenario: Supply numbers, booleans, null, missing and additional properties.
		 *  Expected: Legacy coercions stay local, defaults do not fill absent strict fields.
		 */
		beginTest("Legacy and strict metadata");
		V legacy({ { K::id, "settings" }, { K::type, "JSON" } });
		legacy.addProperty({ { K::id, "count" }, { K::type, "int" }, { K::minimum, 0 }, { K::maximum, 4 } });
		legacy.addProperty({ { K::id, "gain" }, { K::type, "double" }, { K::optional, true }, { K::defaultValue, 0.5 } });
		legacy.addProperty({ { K::id, "mute" }, { K::type, "bool" }, { K::optional, true } });
		V strict(nullptr);
		expect(Schema::fromMetadata(strict, legacy).wasOk());
		legacy = JSON::fromString(R"({"count":true})");
		expect(legacy.wasOk());
		strict = legacy.getVarValue();
		expect(strict.getError().error == E::TypeMismatch);
		expect(legacy.wasOk());
		legacy = JSON::fromString(R"({"count":1,"other":true})");
		expect(legacy.getError().error == E::UnregisteredProperty);
		strict = JSON::fromString(R"({"count":4.0,"mute":true,"other":null})");
		expect(strict.wasOk() && strict["mute"].getVarValue().isBool());
		expect(!strict.getVarValue().hasProperty("gain") && strict["gain"].getVarValue().isVoid());
		strict = JSON::fromString(R"({"count":0,"gain":1})");
		expect(strict.wasOk());
		for (auto bad : { "{\"count\":-1}", "{\"count\":5}", "{\"count\":1.25}", "{\"count\":1,\"mute\":0}",
		                  "{\"count\":1,\"gain\":null}" })
		{
			strict = JSON::fromString(bad);
			expect(!strict.wasOk(), bad);
		}
		strict = JSON::fromString("{}");
		expect(strict.getError().error == E::MissingProperty);

		/** Setup: A closed record array with constrained values and an optional enum.
		 *  Scenario: Import, export, mutate the descriptor and reimport a detached copy.
		 *  Expected: Indexed errors and validation survive round trips without aliasing state.
		 */
		beginTest("Nested schemas and detached descriptors");
		auto model = JSON::fromString(R"({"type":"object","required":["notes"],"additionalProperties":false,
			"properties":{"notes":{"type":"array","maxItems":3,"items":{"type":"object",
			"required":["velocity"],"additionalProperties":false,"properties":{
			"velocity":{"type":"integer","minimum":1,"maximum":127},
			"mode":{"type":"string","enum":["soft","loud,bright"],"description":"Tone","default":"soft"}}}}}})");
		V notes(nullptr), copy(nullptr);
		auto status = Schema::importSchema(notes, "play_notes", model);
		expect(status.wasOk(), status.getErrorMessage());
		if (status.failed()) return;
		var description;
		expect(Schema::exportSchema(description, notes).wasOk());
		expect(Schema::importSchema(copy, "play_notes", description).wasOk());
		const auto& mode = description["properties"]["notes"]["items"]["properties"]["mode"];
		expectEquals(mode["description"].toString(), String("Tone"));
		expectEquals(mode["default"].toString(), String("soft"));
		mode.getDynamicObject()->setProperty("enum", var(StringArray { "other" }));
		for (auto* schema : { &notes, &copy })
		{
			V::ScopedEvaluator scope(*schema);
			*schema = JSON::fromString(R"({"notes":[]})");
			expect(schema->wasOk());
			*schema = JSON::fromString(R"({"notes":[{"velocity":1,"mode":"loud,bright"},{"velocity":127}]})");
			expect(schema->wasOk());
			*schema = JSON::fromString(R"({"notes":[{"velocity":1},{"velocity":2},{"velocity":150}]})");
			auto error = schema->getError();
			expect(error.error == E::InvalidValue && error.errorMessage.contains("127"));
			expect(error.getErrorMessage().startsWith("play_notes.notes[2].velocity:"), error.getErrorMessage());
			for (auto bad : { R"({"notes":[{}]})", R"({"notes":[{"velocity":1,"mode":"other"}]})",
			                  R"({"notes":[{"velocity":1,"extra":0}]})", R"({"notes":[],"more":1})",
			                  R"({"notes":[{},{},{},{}]})" })
			{
				*schema = JSON::fromString(bad);
				expect(!schema->wasOk(), bad);
			}
		}
		expect(notes.getError().error == E::Uninitialised);

		/** Setup: Imported primitive arrays and invalid schema variants.
		 *  Scenario: Attempt unsupported or malformed constraints and non-JSON values.
		 *  Expected: Registration is atomic, reports paths, and no invalid values escape.
		 */
		beginTest("Schema and JSON boundaries");
		V list(nullptr);
		expect(Schema::importSchema(list, "list", JSON::fromString(
			R"({"type":"array","minItems":1,"items":{"type":"number","minimum":0}})")).wasOk());
		for (auto bad : { R"({"type":"string","pattern":".*"})", R"({"type":"array","minItems":-1})",
		                  R"({"type":"integer","minimum":true})", R"({"type":"object","required":["missing"]})",
		                  R"({"type":"array","items":{"type":"string","enum":["x","x"]}})",
		                  R"({"type":"boolean","additionalProperties":false})" })
			expect(Schema::importSchema(list, "bad", JSON::fromString(bad)).failed(), bad);
		auto bad = JSON::fromString(R"({"type":"object","properties":{"gain":{"type":"number","multipleOf":2}}})");
		expect(Schema::importSchema(list, "bad", bad).getErrorMessage().contains("bad.properties.gain.multipleOf"));
		list = var(Array<var>());
		expect(!list.wasOk());
		list = var(Array<var> { 0, 0.25 });
		expect(list.wasOk() && list[1].wasOk());
		for (const auto& value : { var::undefined(), var(std::numeric_limits<double>::infinity()),
		                           var(std::numeric_limits<double>::quiet_NaN()), var(new VariantBuffer(2)) })
		{
			expect(!Schema::checkJSON(value).wasOk());
			list = var(Array<var> { value });
			expect(!list.wasOk());
			auto extra = JSON::fromString(R"({"count":1})");
			extra.getDynamicObject()->setProperty("extra", value);
			strict = extra;
			expect(!strict.wasOk());
		}

		/** Setup: Wide integer bounds, nested arrays, function values and native defaults.
		 *  Scenario: Test precision, first-error paths, strict data checks and descriptor edits.
		 *  Expected: Exact checks, no live objects in JSON and no aliases to metadata defaults.
		 */
		beginTest("Exact values and nested array diagnostics");
		V wide(nullptr);
		expect(Schema::importSchema(wide, "wide", JSON::fromString(
			R"({"type":"integer","maximum":9007199254740992.0})")).wasOk());
		wide = var((int64)9007199254740992LL);
		expect(wide.wasOk());
		wide = var((int64)9007199254740993LL);
		expect(!wide.wasOk() && wide.getVarValue().isVoid());
		V matrix(nullptr);
		expect(Schema::importSchema(matrix, "matrix", JSON::fromString(
			R"({"type":"array","items":{"type":"array","items":{"type":"boolean"}}})")).wasOk());
		matrix = JSON::fromString("[[true],[false,1]]");
		expect(matrix.getError().getErrorMessage().startsWith("matrix[1][1]:"));
		JavascriptEngine js;
		expect(js.execute("var listener = function() {};").wasOk());
		expect(!Schema::checkJSON(js.getRootObjectProperties()["listener"]).wasOk());
		expect(!Schema::checkJSON(js.getRootObjectProperties()["typeof"]).wasOk());
		V labels({ { K::id, "labels" }, { K::type, "Array[String]" }, { K::defaultValue, StringArray { "a" } } });
		var exported;
		expect(Schema::exportSchema(exported, labels).wasOk());
		exported["default"].getArray()->set(0, "b");
		expectEquals(labels.getVarValue()[0].toString(), String("a"));
		V unsupported({ { K::id, "signal" }, { K::type, "Signal" } });
		expect(Schema::exportSchema(exported, unsupported).failed());
		expectEquals(exported["type"].toString(), String("array"));

		/** Setup: A native method with an array of closed records.
		 *  Scenario: Generate a documentation-only OpenAPI operation from the same fields.
		 *  Expected: Recursive constraints survive; formats remain specific to OpenAPI.
		 */
		beginTest("OpenAPI recursive field conversion");
		V api({ { K::id, "api" }, { K::type, "JSON" } });
		auto owner = api.addProperty({ { K::id, "Synth" }, { K::type, "JSON" } });
		auto fn = owner.addProperty({ { K::id, "play" }, { K::type, "function" } });
		fn.setReturnType({ { K::type, "bool" } });
		auto args = fn.addArgs({ { K::id, "notes" }, { K::type, "Array[JSON]" }, { K::minItems, 1 } });
		auto row = args.addProperty({ { K::id, "note" }, { K::type, "JSON" }, { K::additionalProperties, false } });
		row.addProperty({ { K::id, "velocity" }, { K::type, "int" }, { K::maximum, 127 } });
		var plain;
		expect(Schema::exportSchema(plain, args).wasOk());
		expect(!plain["items"]["properties"]["velocity"].hasProperty("format"));
		auto doc = V::OpenAPI().createDocument(api, "Test", "1");
		const auto& op = doc["paths"]["/Synth/play"]["post"];
		const auto& body = op["requestBody"]["content"]["application/json"]["schema"];
		const auto& records = body["properties"]["notes"];
		const auto& item = records["items"];
		expectEquals((int)records["minItems"], 1);
		expect(item["additionalProperties"].isBool() && !(bool)item["additionalProperties"]);
		expectEquals(item["required"][0].toString(), String("velocity"));
		expectEquals(item["properties"]["velocity"]["format"].toString(), String("int32"));
		expectEquals((int)item["properties"]["velocity"]["maximum"], 127);
		const auto& response = op["responses"]["200"]["content"]["application/json"]["schema"];
		expectEquals(response["type"].toString(), String("boolean"));
		expect(!body["properties"].hasProperty("returnType"));
	}
};

static ValidatedSchemaTests validatedSchemaTests;
}
