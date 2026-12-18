#if HISE_INCLUDE_SNEX_API_DOCS
#include "../snex_docs/OpenAPI.h"
#endif

namespace snex {
namespace jit {

class DiagnosticsParserTest : public FilterableUnitTest
{
public:
	DiagnosticsParserTest() : FilterableUnitTest("snex_diagnostics", "snex_integration") {}

	void testDiagnosticChecks()
	{
		// ======================================================================= SETUP LAMBDAS

		auto printObject = [](Diagnostics::CallItem::Ptr ci, UriLocationTree::Ptr) -> UriError
		{
			return UriError::info(ci->object.toDebugString()).withErrorType(UriError::Info);
		};

		auto printArgs0 = [](Diagnostics::CallItem::Ptr ci, UriLocationTree::Ptr) -> UriError
		{
			if (isPositiveAndBelow(0, ci->args.size()))
				return UriError::info(ci->args[0].toDebugString()).withErrorType(UriError::Info);

			return UriError::fail("function doesn't have a argument 0");
		};

		auto printArgs1 = [](Diagnostics::CallItem::Ptr ci, UriLocationTree::Ptr) -> UriError
		{
			if (isPositiveAndBelow(1, ci->args.size()))
				return UriError::info(ci->args[1].toDebugString());

			return UriError::fail("function doesn't have a argument 1");
		};

		auto make = [&](const String& source, const Array<Diagnostics::CheckFunction>& checks, bool compile=true)
		{
			Diagnostics::Source s;
			s.code = source;
			s.baseLocation.processorId = "test";
			s.baseLocation.uri = "embedded.h";
			s.numChannels = 2;

			if(compile)
			{
				GlobalScope m;
				m.setUriClasses(nullptr, nullptr, s.baseLocation);
				Compiler c(m);
				auto libs = SnexObjectDatabase::parseIncludes(c, 2, s.code, false);
				SnexObjectDatabase::registerObjects(c, 2, libs);
				auto obj = c.compileJitObject(s.code);
				expectEquals(c.getCompileResult().getErrorMessage(), String(), "Compilation failed");
			}

			auto rep = Diagnostics::createReport(s);
			Diagnostics::annotateFunctionCalls(rep);
			Diagnostics::performDiagnostics(rep, checks);
			return rep->errors;
		};

		auto getSafetyReport = [](const String& source, const SnexCallableObjectBase::RuntimeCallableList& list)
		{
			Diagnostics::Source s;
			s.code = source;
			s.baseLocation.processorId = "test";
			s.baseLocation.uri = "embedded.h";
			s.numChannels = 2;

			auto rep = Diagnostics::createReport(s);
			Diagnostics::annotateFunctionCalls(rep);
			Diagnostics::checkRealtimeSafety(rep, list);
			return rep->errors;
		};

		auto expectOK = [this](const Array<UriError>& list, const String& error)
		{
			expect(list.isEmpty(), "not empty");
			expectEquals(list.getFirst().errorMessage, String(), error);
		};

		auto expect1 = [this](const Array<UriError>& list, const String& expectedMessage, const String& error)
		{
			expectEquals(list.size(), 1, "not a single diagnostic");
			expect(list[0].errorType == UriError::Info, "not a Info item");
			expectEquals(list[0].errorMessage, expectedMessage, error);
		};

		auto expect1Fail = [this](const Array<UriError>& list, const String& expectedMessage, const String& error)
		{
			expectEquals(list.size(), 1, "not a single diagnostic");
			expect(list[0].errorType == UriError::Error, "not a Error item");
			expectEquals(list[0].errorMessage, expectedMessage, error);
		};

		auto expect1Warning = [this](const Array<UriError>& list, const String& expectedMessage, const String& error)
		{
			expectEquals(list.size(), 1, "not a single diagnostic");
			expect(list[0].errorType == UriError::Warning, "not a Warning item");
			expectEquals(list[0].errorMessage, expectedMessage, error);
		};

		auto expect2 = [this](const Array<UriError>& list, const String& e1, const String& e2, const String& error)
		{
			expectEquals(list.size(), 2, "not two diagnostics");
			expect(list[0].errorType == UriError::Info, "first error not a Info item");
			expect(list[1].errorType == UriError::Info, "second error not a Info item");
			expectEquals(list[0].errorMessage, e1, error);
			expectEquals(list[1].errorMessage, e2, error);
		};

		// ================================================================================= TEST CODE

		using DP = Diagnostics::Checks::Ptr;

		if (shouldRunTest("testing diagnostics"))
		{
			{
				auto list = make("PrepareSpecs ps; int main(){ return ps.test(); }", { printObject }, false);
				expect1(list, "id:ps|type:PrepareSpecs|func:test", "single object");
			}

			{
				auto list = make("span<PrepareSpecs, 3> data; int main() { return data[0].test(); }", { printObject }, false);
				expect1(list, "id:data[0]|type:PrepareSpecs|func:test", "object in span");
			}

			{
				auto list = make("#include <core>\ncore::peak obj; void main() { span<float, 2> data = { 1.0f }; obj.processFrame(data); }",
					{ printObject, printArgs0 });

				expect2(list, "id:obj|type:core::peak|func:processFrame",
					"id:data|type:span<float, 2>",
					"core::peak::processFrame resolution");
			}

			{
				auto list = make("ProcessData<2> pd; void main() { pd.process(125); }", { printObject, printArgs0 }, false);
				expect2(list, "id:pd|type:ProcessData<2>|func:process",
					"id:125|type:int",
					"templated data && immediate args");
			}

			{
				auto list = make("int x = 90; float testFunction(int value) { return 0.0f; } int main(){ return (int)testFunction(x); }", { printObject, printArgs0 });

				expect2(list, "func:testFunction",
					"id:x|type:int",
					"auto expression & free function");
			}

			{
				auto s = Diagnostics::Checks::Scope::Inner;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("sfloat::get", { "sfloat::reset", "sfloat::unknown" }, s));
				auto list = make("sfloat data; int main(){ data.reset(); data.get(); return 0; }", { mt->createCheck() });
				expect1Warning(list, "sfloat::get - missing function call(s) for data: sfloat::unknown", "noice");
			}

			{
				auto s = Diagnostics::Checks::Scope::Root;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("sfloat::get", { "sfloat::reset" }, s));
				auto list = make("sfloat data; void a(){ data.reset(); data.get(); }", { mt->createCheck() });
				expectOK(list, "method touched across two functions");
			}

			{
				auto s = Diagnostics::Checks::Scope::Function;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("sfloat::get", { "sfloat::reset" }, s));
				auto list = make("sfloat data; void a(){ data.get(); data.reset(); }", { mt->createCheck() });
				expect1Warning(list, "sfloat::get - missing function call(s) for data: sfloat::reset", "inverse order fires warning&");
			}

			{
				auto s = Diagnostics::Checks::Scope::Root;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("sfloat::get", { "sfloat::reset" }, s));
				auto list = make("sfloat data; void a(){ data.reset(); } void b(){ data.get(); }", { mt->createCheck() });
				expectOK(list, "method touched across two functions");
			}

			{
				auto s = Diagnostics::Checks::Scope::Root;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("sfloat::reset", { "sfloat::get" }, s));
				auto list = make("sfloat data; void a(){ data.reset(); } void b(){ data.get(); }", { mt->createCheck() });
				expectOK(list, "method touched across two functions inverted");
			}

			{
				auto s = Diagnostics::Checks::Scope::Root;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("core::peak::processFrame", { "core::peak::prepare" }, s));
				auto list = make("#include <core>\n"
					"core::peak obj; span<float, 2> d = { 1.0f }; PrepareSpecs ps;"
					"void b(){ obj.prepare(ps); }"
					"void a(){ obj.processFrame(d); } ",
					{ mt->createCheck() });

				expectOK(list, "method touched across two functions");
			}

			{
				auto s = Diagnostics::Checks::Scope::Root;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("core::peak::processFrame", { "core::peak::prepare" }, s));
				auto list = make("#include <core>\n"
					"core::peak obj; span<float, 2> d = { 1.0f }; PrepareSpecs ps;"
					"void a(){ obj.processFrame(d); }"
					"void b(){ obj.prepare(ps); } ",
					{ mt->createCheck() });

				expectOK(list, "prepare detected in another function call");
			}

			{
				auto s = Diagnostics::Checks::Scope::Function;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("sfloat::get", { "sfloat::reset" }, s));
				auto list = make("sfloat data; void a(){ data.reset(); } void b(){ data.get(); }", { mt->createCheck() });
				expect1Warning(list, "sfloat::get - missing function call(s) for data: sfloat::reset", "function scope works");
			}


			{
				auto s = Diagnostics::Checks::Scope::Inner;
				DP mt(new Diagnostics::Checks::MethodTouchedCheck("sfloat::get", { "sfloat::reset" }, s));
				auto list = make("sfloat data; sfloat data2; void test(){ data.reset(); data2.get(); }", { mt->createCheck() });
				expect1Warning(list, "sfloat::get - missing function call(s) for data2: sfloat::reset", "check for individual objects");
			}

			{
				auto s = Diagnostics::Checks::Scope::Inner;
				DP mt(new Diagnostics::Checks::UsedByOtherFunctionCall("ExternalData::referBlockTo", "DataReadLock::DataReadLock", 0, s));
				auto list = make("ExternalData ed; block bl; void test() { auto sl = DataReadLock(ed); ed.referBlockTo(bl, 0); }", { mt->createCheck() });
				expectOK(list, "DataReadLock constructor touched");
			}

			{
				auto s = Diagnostics::Checks::Scope::Inner;
				DP mt(new Diagnostics::Checks::UsedByOtherFunctionCall("ExternalData::referBlockTo", "DataReadLock::DataReadLock", 0, s));
				auto list = make("ExternalData ed; block bl; void test() { ed.referBlockTo(bl, 0); auto sl = DataReadLock(ed); }", { mt->createCheck() });
				expect1Warning(list, "ExternalData::referBlockTo - missing function call(s) for ed: DataReadLock::DataReadLock", "reversed order fires");
			}

			{
				auto s = Diagnostics::Checks::Scope::Inner;
				DP mt(new Diagnostics::Checks::UsedByOtherFunctionCall("ExternalData::referBlockTo", "DataReadLock::DataReadLock", 0, s));
				auto list = make("ExternalData ed; block bl; void test() { { auto sl = DataReadLock(ed); } ed.referBlockTo(bl, 0); }", { mt->createCheck() });
				expect1Warning(list, "ExternalData::referBlockTo - missing function call(s) for ed: DataReadLock::DataReadLock", "inner scope still fires");
			}

			{

				SnexCallableObjectBase::RuntimeCallableList runtimeList;

				SnexCallableObjectBase::RuntimeCallable rb;
				rb.classId = "Unsafe";
				rb.methodName = "call";
				rb.realtimeSafe = false;

				runtimeList.push_back(rb);

				SnexCallableObjectBase::RuntimeCallable rb2;
				rb2.classId = "Safe";
				rb2.methodName = "call";
				rb2.realtimeSafe = true;

				runtimeList.push_back(rb2);

				auto list = getSafetyReport("int x = 90; void reset() { Unsafe.call(); } void handleHiseEvent() { Safe.call(); }", runtimeList);

				expectEquals(list.size(), 1, "must contain a warning");
				expectEquals(list.getFirst().errorMessage, String("unsafe call any Unsafe.call()"));

				auto cs = list.getFirst().callstack;
				if (!cs.empty())
				{
					expectEquals(cs[0].first, String("reset"), "unsafe call name");
					expectEquals(cs[0].second.charIndex, 12, "begining of `void reset()`");
				}

			}
		}
	}

	void runTest() override
	{
		testDiagnosticChecks();

		hise::UriLocation base;
		base.processorId = "diagnostics-test";
		base.uri = "test.snex";

#if HISE_INCLUDE_DIAGNOSTIC_TOOLS
		if (shouldRunTest("Single-line completion context"))
		{
			/** Setup: Single lines with a cursor marker and no editor document.
			 *  Scenario: Extract partial words and qualified receivers at different cursor positions.
			 *  Expected: Replacement covers the whole identifier but leaves the receiver intact.
			 */
			auto check = [&](String line, String receiver, String word)
			{
				const int column = line.indexOfChar('|');
				line = line.removeCharacters("|");
				const auto c = mcl::CompletionContext::parse(line, column);
				expectEquals(c.previousExpression, receiver);
				expectEquals(c.input, word);
				expectEquals(c.replacementRange.getStart(), line.length() - word.length());
				expectEquals(c.replacementRange.getEnd(), line.length());
			};

			check("|", "", "");
			check("float fr|eq_1", "", "freq_1");
			check("return dsp::Fi|", "dsp::", "Fi");
			check("a = obj.get<0>().va|", "obj.get<0>().", "va");
			check("arr[idx(2)].|", "arr[idx(2)].", "");
			expect(mcl::CompletionContext::parse("// Math.", 8).isComment);
		}

		if (shouldRunTest("Unqualified completion preserves overloads and shadowing"))
		{
			/** Setup: Two overloads and an inner declaration hiding their name.
			 *  Scenario: Resolve an unqualified prefix before and after the declaration.
			 *  Expected: Both overloads are visible until the local takes precedence.
			 */
			const String code = "int add(int a) { return a; } float add(float x) { return x; } "
			                    "void test() { int add = 1; ad";
			auto tree = Diagnostics::buildDiagnosticTree({ code, base, 2 });
			expect(tree != nullptr);
			if (tree != nullptr)
			{
				auto before = tree->closeLocation;
				before.charIndex = code.indexOf("int add =") - 1;
				expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, before, "ad").size(), 2);
				auto shadowed = Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "ad");
				expectEquals(shadowed.size(), 1);
				if (!shadowed.isEmpty())
					expect(!shadowed[0].isFunction);
			}
		}

		if (shouldRunTest("Native API documentation follows the SNEX signature"))
		{
			/** Setup: Infer signatures from wrappers with and without a return value.
			 *  Scenario: Supply valid documentation and then malformed schemas.
			 *  Expected: Only valid metadata changes names, and examples are opt-in.
			 */
			using k = FunctionData::DocItem::Key;
			using Fields = FunctionData::DocItem::InitList;
			Fields summary = { { k::description, "Read a value" }, { k::example, "mod.getChangedValue(v);" } };
			Fields result = { { k::id, "$returnType" }, { k::description, "Change flag" } };
			Fields value = { { k::id, "value" }, { k::description, "Output value" } };
			auto f = FunctionData::create("read", NativeModValueWrappers::getChangedValue, true);
			expect(f.setDocumentation(summary, { result, value }).wasOk());
			expect(f.getDocumentation().contains("`returns`: Change flag."));
			expect(!f.getDocumentation().contains("mod.getChangedValue"));
			expect(f.getDocumentation(true).contains("mod.getChangedValue(v);"));
			const auto signature = f.getSignature();
			expect(f.setDocumentation(summary, { value }).failed());
			expect(f.setDocumentation(summary, { value, result }).failed());
			expect(f.setDocumentation(summary, { result, result }).failed());
			expect(f.setDocumentation(summary, { result, { { k::id, "v" } } }).failed());
			expect(f.setDocumentation({}, { result, value }).failed());
			expectEquals(f.getSignature(), signature);
			auto setter = FunctionData::create("write", NativeModValueWrappers::setModValue, true);
			expect(setter.setDocumentation(summary, { result }).failed());
			expect(setter.setDocumentation(summary, { value }).wasOk());
			setter.addArgs("second", TypeInfo(Types::ID::Double));
			expect(setter.setDocumentation(summary, { value, value }).failed());
		}

		if (shouldRunTest("API documentation preserves default parameter bindings"))
		{
			/** Setup: A native method with a qualified default argument.
			 *  Scenario: Document it using shorthand, then try to rename its bound parameter.
			 *  Expected: Both syntaxes preserve symbol identity and the last valid documentation.
			 */
			using k = FunctionData::DocItem::Key;
			FunctionData f;
			f.id = NamespacedIdentifier("advance");
			f.returnType = Types::ID::Void;
			f.addArgs("count", Types::ID::Integer);
			f.setDefaultParameter("count", VariableStorage(1));
			const auto signature = f.getSignature();
			f.document("Advance the cursor", { { "count", "Number of elements" } }, "advance(2);");
			expectEquals(f.getSignature(), signature);
			expect(f.hasDefaultParameter(f.args[0]));
			expect(f.setDocumentation({ { k::description, "Change the binding" } },
				{ { { k::id, "amount" }, { k::description, "New name" } } }).failed());
			expectEquals(f.getSignature(), signature);
			expect(f.hasDefaultParameter(f.args[0]));
			expect(f.getDocumentation(true).contains("advance(2);"));
		}

#if HISE_INCLUDE_SNEX_API_DOCS
		if (shouldRunTest("Admonitions never participate in validation"))
		{
			/** Setup: An array with exactly one element schema and a required scalar member.
			 *  Scenario: Interleave duplicate titles and untitled hints, then try both incorrect insertion paths.
			 *  Expected: Only the scalar participates in evaluation. Invalid insertions modify neither list.
			 */
			using K = docs::Item::Key;
			auto list = hise::ValidatedJSON::create({ { K::id, "items" }, { K::type, "Array[JSON]" } });
			auto row = list->addProperty({ { K::id, "row" }, { K::type, "JSON" } });
			auto value = row->addProperty({ { K::id, "value" }, { K::type, "int" } });
			for (auto owner : { list.get(), value })
			{
				expect(owner->addAdmonition({ { K::type, "warning" }, { K::id, "A title" } }) != nullptr);
				expect(owner->addAdmonition({ { K::type, "hint" }, { K::description, "Check size" } }) != nullptr);
				expect(owner->addAdmonition({ { K::type, "warning" }, { K::id, "A title" } }) != nullptr);
				expect(owner->addAdmonition({ { K::type, "String" } }) == nullptr);
				expect(owner->addAdmonition({ { K::type, "hint|warning" } }) == nullptr);
				expectEquals(owner->admonitions.size(), 3);
			}
			for (auto invalid : { "warning", "hint", "int|hint", "Array[warning]" })
				expect(list->addProperty({ { K::type, invalid } }) == nullptr);
			expectEquals(list->children.size(), 1);
			expect(value->children.isEmpty());
			var object(new DynamicObject());
			object.getDynamicObject()->setProperty("value", 1);
			expect(list->evaluate(var(Array<var> { object })).wasOk());
			list->clearEvaluation();
			object.getDynamicObject()->setProperty("value", "wrong");
			expect(!list->evaluate(var(Array<var> { object })).wasOk());
		}

		if (shouldRunTest("Documentation examples preserve relative indentation"))
		{
			/** Setup: Multiline class, method and admonition snippets with declaration indentation.
			 *  Scenario: Materialise examples with blank lines, tabs, spaces and a shorter closing line.
			 *  Expected: Strip the first code line's margin without removing code or nested indentation.
			 */
			const String code = "\r\n  \r\n    void run()\r\n    {\r\n      call();\r\n    \r\n  }\r\n";
			const String expected = "void run()\n{\n  call();\n\n}";
			auto owner = docs::Class("Fixture").withExample(code)
				.withMethod(docs::Method("run").withExample(code)
					.withWarning(docs::Warning().withDescription("Compare").withExample(code).withBadExample(code)))
				.toMetadata();
			auto method = owner->children[0];
			expectEquals(owner->example, expected);
			expectEquals(method->example, expected);
			expectEquals(method->admonitions[0]->example, expected);
			expectEquals(method->admonitions[0]->badExample, expected);
			expectEquals(docs::Helpers::normaliseExample("\n\t\t{\n\t\t\tx;\n\t\t}"), String("{\n\tx;\n}"));
			expectEquals(docs::Helpers::normaliseExample(expected), expected);
			expect(docs::Helpers::normaliseExample(" \n\t").isEmpty());
		}

		if (shouldRunTest("Admonition examples and metadata order"))
		{
			/** Setup: A method with two hints surrounding a warning and two contrasting examples.
			 *  Scenario: Apply to a method with no arguments, render both help modes and export.
			 *  Expected: Notes retain order and optional titles. Only full help includes code blocks.
			 */
			auto method = docs::Method("run").withDescription("Run once.").withHint("First")
				.withWarning(docs::Warning("Before calling").withDescription("Check input")
					.withBadExample("bad();").withExample("good();"))
				.withHint(docs::Hint("Before calling").withDescription("Last"));
			FunctionData f;
			f.id = NamespacedIdentifier("run");
			f.returnType = TypeInfo(Types::ID::Void);
			expect(f.applyDocumentation(method.toMetadata()).wasOk());
			auto text = f.getDocumentation();
			expect(text.contains("> **Warning: Before calling**: Check input."));
			expect(!text.contains("bad();") && !text.contains("good();"));
			expect(f.getDocumentation(true).contains("> ```cpp\n> bad();\n> ```"));
			expect(f.getDocumentation(true).contains("> ```cpp\n> good();\n> ```"));
			auto root = docs::Class("Test").toMetadata();
			root->children.add(docs::Class("Fixture").withMethod(method).toMetadata());
			auto doc = docs::OpenAPI().createDocument(hise::ValidatedJSON(root), "Test", "1");
			auto op = doc["paths"]["/Fixture/run"]["post"];
			expect(op["requestBody"].isVoid());
			auto notes = op["x-admonitions"];
			expectEquals(notes.size(), 3);
			expect(notes[0]["title"].isVoid() && notes[0]["type"].toString() == "hint");
			expectEquals(notes[1]["badExample"].toString(), String("bad();"));
			expectEquals(notes[1]["example"].toString(), String("good();"));
			expectEquals(notes[2]["description"].toString(), String("Last."));
		}

		if (shouldRunTest("Template declarations and conditional API metadata"))
		{
			/** Setup: A namespaced type with a pack, integer and type methods and a conditional operation.
			 *  Scenario: Attach the definition to a direct template and export the same generic tree.
			 *  Expected: Directives appear in help but never count as positional arguments or members.
			 */
			auto get = docs::Method("get").withDescription("Select a processor.")
				.withIntTemplateParameter("Index", "Processor position.")
				.withReturnType("auto&", "Selected processor.");
			auto as = docs::Method("as").withDescription("Access the typed view.")
				.withTypeTemplateParameter("T", "Target type.").withReturnType("T&", "View.");
			auto owner = docs::Class("container::Fixture").withInclude("container")
				.withDescription("Test processor chain.").withExample("Fixture<int> example;")
				.withTypeTemplateParameter("ParameterClass", "Parameter layout.")
				.withVariadicTypeTemplateParameter("Processors", "Nodes in processing order.")
				.withMethod(get).withMethod(as)
				.withMethod(docs::Method("segment").withDescription("Select a segment.")
					.withAvailability("Only available for segmented data.")
					.withArgument("int", "index", "Segment number.")).toMetadata();
			const auto id = NamespacedIdentifier("container").getChildId("Fixture");
			TemplateObject direct({ id, {} });
			direct.argList.add(TemplateParameter(id.getChildId("ParameterClass"), TypeInfo()));
			direct.argList.add(TemplateParameter(id.getChildId("Processors"), TypeInfo(), TemplateParameter::Variadic));
			direct.setApiMetadata(owner);
			expect(direct.description.contains("#include <container>"));
			expect(direct.description.contains("(variadic)"));
			expect(direct.description.contains("```cpp\nFixture<int> example;\n```"));
			FunctionData f;
			f.id = id.getChildId("get");
			f.returnType = TypeInfo(Types::ID::Dynamic);
			f.templateParameters.add(TemplateParameter(f.id.getChildId("Index"), 0, false));
			expect(f.applyDocumentation(get.toMetadata()).wasOk());
			expect(f.args.isEmpty() && f.getDocumentation().contains("`Index`: Processor position."));
			auto wrong = docs::Method("get").withDescription("Wrong template kind.")
				.withTypeTemplateParameter("Index", "Wrong.").withReturnType("auto&", "Wrong.");
			expect(f.applyDocumentation(wrong.toMetadata()).failed());
			expect(f.getDocumentation().contains("Processor position."));
			FunctionData resolved;
			resolved.id = id.getChildId("as");
			resolved.returnType = TypeInfo(Types::ID::Float, false, true);
			resolved.templateParameters.add(TemplateParameter(TypeInfo(Types::ID::Float)));
			expect(resolved.applyDocumentation(as.toMetadata()).wasOk());
			expect(resolved.getDocumentation().contains("`T`: Target type."));

			auto root = docs::Class("Test").toMetadata();
			root->children.add(owner);
			auto doc = docs::OpenAPI().createDocument(hise::ValidatedJSON(root), "Test", "1");
			auto schema = doc["components"]["schemas"]["container.Fixture"];
			expect(schema["properties"].isVoid() && schema["x-snex-include"].toString() == "container");
			auto params = schema["x-snex-template-parameters"];
			expect(params.isArray() && params.size() == 2 && (bool)params[1]["variadic"]);
			auto paths = doc["paths"];
			auto op = paths["/container::Fixture/get"]["post"];
			expect(op["requestBody"].isVoid());
			expectEquals(op["summary"].toString(), String("template <int Index> auto& get()"));
			expectEquals(paths["/container::Fixture/as"]["post"]["summary"].toString(),
				String("template <typename T> T& as()"));
			auto segment = paths["/container::Fixture/segment"]["post"];
			expectEquals(segment["summary"].toString(), String("void segment(int index)"));
			expect(segment["x-snex-availability"].toString().contains("segmented"));
		}

		if (shouldRunTest("Native and exported overloads use input types"))
		{
			/** Setup: Register two same-arity overloads in the opposite order to the documentation.
			 *  Scenario: Bind both, omit a conditional method and export in both orders.
			 *  Expected: Each overload receives its own help and stable path. Duplicate inputs fail.
			 */
			const NamespacedIdentifier id("Fixture");
			StructType st(id);
			auto name = id.getChildId("scale");
			for (auto type : { Types::ID::Double, Types::ID::Float })
			{
				FunctionData f;
				f.id = name;
				f.returnType = type;
				f.addArgs("arg", type);
				st.addJitCompiledMemberFunction(f);
			}
			auto base = docs::Class("Fixture").withDescription("Sample class.").withExample("Fixture f;")
				.withMethod(docs::Method("extra").withDescription("Optional operation.")
					.withAvailability("Only available in extended mode."));
			auto scale = docs::Method("scale");
			auto single = scale.withDescription("Scale float.").withArgument("float", "value", "Input.")
				.withReturnType("float", "Output.");
			auto precise = scale.withDescription("Scale double.").withArgument("double", "value", "Input.")
				.withReturnType("double", "Output.");
			auto normal = base.withMethod(single).withMethod(precise);
			st.setApiMetadata(normal.toMetadata());
			expect(st.apiDescription.contains("```cpp\nFixture f;\n```"));
			FunctionClass::Ptr fc = st.getFunctionClass();
			Array<FunctionData> matches;
			fc->addMatchingFunctions(matches, name);
			expectEquals(matches.size(), 2);
			for (const auto& f : matches)
			{
				expectEquals(f.description, "Scale " + f.returnType.toString(false) + ".");
				expect(f.args[0].id.getIdentifier() == Identifier("value"));
			}
			auto paths = [](const docs::Class& type)
			{
				auto root = docs::Class("Test").toMetadata();
				root->children.add(type.toMetadata());
				auto doc = docs::OpenAPI().createDocument(hise::ValidatedJSON(root), "Test", "1");
				return doc["paths"];
			};
			auto first = paths(normal);
			auto reverse = paths(base.withMethod(precise).withMethod(single));
			auto& entries = first.getDynamicObject()->getProperties();
			expectEquals(entries.size(), 3);
			for (int i = 0; i < entries.size(); ++i)
			{
				auto key = entries.getName(i);
				expectEquals(first[key]["post"]["summary"].toString(), reverse[key]["post"]["summary"].toString());
				expectEquals(first[key]["post"]["operationId"].toString(), reverse[key]["post"]["operationId"].toString());
			}
			try
			{
				paths(normal.withMethod(single.withReturnType("int", "Wrong result.")));
				expect(false, "Duplicate signature accepted");
			}
			catch (const Result& r)
			{
				expect(r.getErrorMessage().contains("Fixture::scale"));
			}
		}

		if (shouldRunTest("Documented defaults preserve zero and required arguments"))
		{
			/** Setup: Model the wrapped index parameters and two native default argument patterns.
			 *  Scenario: Compare with the index registration, bind a default and export a test-only catalogue.
			 *  Expected: Typed defaults, correct required lists and unchanged native default bindings.
			 */
			auto owner = docs::Class("Fixture")
				.withIntTemplateParameter("UpperLimit", "Exclusive limit.")
				.withIntTemplateParameter("CheckOnAssign", "Check bounds on assignment.", 0)
				.withMethod(docs::Method("flushElements").withDescription("Advance the cursor.")
					.withArgument("int", "count", "Elements written.", 1))
				.withMethod(docs::Method("slice").withDescription("Select a range.")
					.withArgument("int", "size", "Range length.")
					.withArgument("int", "offset", "Start position.", 0)).toMetadata();
			auto params = owner->children[0];
			GlobalScope scope;
			Compiler compiler(scope);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			bool checked = false;
			for (const auto& t : compiler.getNamespaceHandler().getTemplateClassTypes())
			{
				if (t.id.id != NamespacedIdentifier("index").getChildId("wrapped")) continue;
				expectEquals(t.argList.size(), params->children.size());
				if (t.argList.size() != params->children.size()) break;
				for (int i = 0; i < t.argList.size(); ++i)
				{
					const auto& p = t.argList.getReference(i);
					auto field = params->children[i];
					expect(p.argumentId.getIdentifier() == field->id && p.constantDefined == field->optional);
					if (p.constantDefined)
						expect(field->defaultValue.isInt() && (int)field->defaultValue == p.constant);
				}
				checked = true;
			}
			expect(checked);

			FunctionData f;
			f.id = NamespacedIdentifier("flushElements");
			f.returnType = Types::ID::Void;
			f.addArgs("count", Types::ID::Integer);
			expect(f.applyDocumentation(owner->children[1]).failed());
			f.setDefaultParameter("count", VariableStorage(1));
			const auto signature = f.getSignature();
			expect(f.applyDocumentation(owner->children[1]).wasOk());
			expect(f.hasDefaultParameter(f.args[0]) && f.getDocumentation().contains("default: `1`"));
			expectEquals(f.getSignature(), signature);

			auto root = docs::Class("Test").toMetadata();
			root->children.add(owner);
			auto doc = docs::OpenAPI().createDocument(hise::ValidatedJSON(root), "Test", "1");
			auto tp = doc["components"]["schemas"]["Fixture"]["x-snex-template-parameters"];
			expect(tp.isArray() && tp.size() == 2);
			if (tp.isArray() && tp.size() == 2)
			{
				expect(tp[0]["default"].isVoid());
				expect(tp[1]["default"].isInt() && (int)tp[1]["default"] == 0);
			}
			auto flush = doc["paths"]["/Fixture/flushElements"]["post"];
			expectEquals(flush["x-snex-signature"].toString(), String("void flushElements(int count = 1)"));
			auto body = flush["requestBody"];
			expect(body["required"].isBool() && !(bool)body["required"]);
			auto schema = body["content"]["application/json"]["schema"];
			expect(schema["required"].isVoid() && (int)schema["properties"]["count"]["default"] == 1);
			body = doc["paths"]["/Fixture/slice"]["post"]["requestBody"];
			expect((bool)body["required"]);
			schema = body["content"]["application/json"]["schema"];
			auto required = schema["required"];
			expect(required.isArray() && required.size() == 1 && required[0].toString() == "size");
			expect(schema["properties"]["size"]["default"].isVoid());
			auto offset = schema["properties"]["offset"]["default"];
			expect(offset.isInt() && (int)offset == 0);
		}

		if (shouldRunTest("Vector Math hints follow native dispatch"))
		{
			/** Setup: Build the standalone catalogue and the same Math registrations used by completion.
			 *  Scenario: Compare every vector function with its native operation's compile-time dispatch.
			 *  Expected: All implemented kernels are exported, but only the selected non-scalar one is shown.
			 */
			using VM = hise::VectorMath;
			using B = VM::Backend;
			using Op = VM::Operation;
			auto root = docs::Helpers::createApiMetadata();
			auto math = docs::Helpers::find(*root, "Math");
			expect(math != nullptr);
			ComplexType::Ptr blockType = new DynType(TypeInfo(Types::ID::Float));
			FunctionClass::Ptr native = new MathFunctions(false, blockType);
			auto check = [&](const char* name, auto op)
			{
				constexpr auto operation = decltype(op)::value;
				constexpr auto selected = VM::resolveBackend<operation>();
				String backend;
				if (selected == B::XSIMD) backend = "xsimd";
				if (selected == B::Juce) backend = "juce";
#if HISE_VECTOR_MATH_ACCELERATE
				if (selected == B::VendorLibrary) backend = "accelerate";
#else
				if (selected == B::VendorLibrary) backend = "ipp";
#endif
				auto method = math != nullptr ? docs::Helpers::find(*math, name) : nullptr;
				expect(method != nullptr, name);
				if (method == nullptr) return;
				Array<FunctionData> matches;
				native->addMatchingFunctions(matches, NamespacedIdentifier("Math").getChildId(name));
				expectEquals(matches.size(), 1, name);
				if (matches.size() != 1) return;
				const auto& f = matches.getReference(0);
				expect(f.matchesApiDeclaration(*method, *math), name);
				auto text = f.getDocumentation();
				expect(text.contains("**Info: SIMD**") == backend.isNotEmpty(), name);
				for (auto note : method->admonitions)
					if (note->backend.isNotEmpty())
						expect(text.contains(note->description) == (note->backend == backend), name);
			};
#define CHECK_VECTOR_DOC(name, operation) check(#name, std::integral_constant<Op, Op::operation>{})
			CHECK_VECTOR_DOC(vcomplex2magphase, ComplexToMagPhase);
			CHECK_VECTOR_DOC(vmagphase2complex, MagPhaseToComplex);
			CHECK_VECTOR_DOC(vcmul, ComplexMultiply);
			CHECK_VECTOR_DOC(vcmulconj, ComplexMultiplyConjugate);
			CHECK_VECTOR_DOC(vcnormalise, ComplexNormalise);
			CHECK_VECTOR_DOC(vcmagsq, ComplexMagnitudeSquared);
			CHECK_VECTOR_DOC(vatan2, Atan2);
			CHECK_VECTOR_DOC(vhypot, Hypot);
			CHECK_VECTOR_DOC(vsincos, SinCos);
			CHECK_VECTOR_DOC(vwrapphase, WrapPhase);
			CHECK_VECTOR_DOC(vdiv, Divide);
			CHECK_VECTOR_DOC(vsqrt, SquareRoot);
			CHECK_VECTOR_DOC(vaddmul, AddMultiply);
			CHECK_VECTOR_DOC(vaddmuls, AddMultiplyScalar);
			CHECK_VECTOR_DOC(vramp, Ramp);
			CHECK_VECTOR_DOC(vthresh, Threshold);
			CHECK_VECTOR_DOC(vmax, Maximum);
			CHECK_VECTOR_DOC(venergy, Energy);
			CHECK_VECTOR_DOC(vdot, Dot);
#undef CHECK_VECTOR_DOC
		}

		if (shouldRunTest("Built-in constants and aliases follow native registrations"))
		{
			/** Setup: Collect standalone declarations and create compilers with different channel counts.
			 *  Scenario: Compare Math literals, the channel constant and the native array aliases.
			 *  Expected: Exact constant names and values, with no fixed channel count in the catalogue.
			 */
			auto root = docs::Helpers::createApiMetadata();
			auto symbols = [&](const char* owner, const char* group)
			{
				auto type = docs::Helpers::find(*root, owner);
				return type != nullptr ? docs::Helpers::find(*type, group) : nullptr;
			};
			auto math = symbols("Math", "$constants");
			auto globals = symbols("Globals", "$constants");
			auto aliases = symbols("Globals", "$aliases");
			expect(math != nullptr && globals != nullptr && aliases != nullptr);
			if (math && globals && aliases)
			{
				ComplexType::Ptr blockType = new DynType(TypeInfo(Types::ID::Float));
				FunctionClass::Ptr native = new MathFunctions(false, blockType);
				Array<Identifier> ids;
				native->getAllConstants(ids);
				expectEquals(ids.size(), math->children.size());
				for (auto id : ids)
				{
					auto field = docs::Helpers::find(*math, id);
					auto value = native->getConstantValue(NamespacedIdentifier("Math").getChildId(id));
					expect(field && field->typeString == "double" && value.getType() == Types::ID::Double
						&& field->defaultValue.isDouble() && (double)field->defaultValue == value.toDouble(), id.toString());
				}
				auto count = docs::Helpers::find(*globals, "NumChannels");
				expect(count && count->typeString == "int" && count->defaultValue.isVoid());
				expectEquals(aliases->children.size(), 5);
				for (int channels : { 2, 3 })
				{
					GlobalScope scope;
					Compiler compiler(scope);
					Types::SnexObjectDatabase::registerObjects(compiler, channels, {});
					auto& handler = compiler.getNamespaceHandler();
					auto value = handler.getConstantValue(NamespacedIdentifier("NumChannels"));
					expect(value.getType() == Types::ID::Integer && value.toInt() == channels);
					for (auto alias : aliases->children)
					{
						auto type = handler.getAliasType(NamespacedIdentifier(alias->id));
						auto spelling = alias->typeString.replace("NumChannels", String(channels));
						expectEquals(type.toString(false), spelling, alias->id.toString());
					}
				}
			}
		}

		if (shouldRunTest("Qualified Math and ranges catalogue matches all overloads"))
		{
			/** Setup: Register Math and the global built-ins independently of the catalogue.
			 *  Scenario: Compare qualified functions by full signature, retaining duplicate entries.
			 *  Expected: Exact agreement for each namespace with no leaks from other global built-ins.
			 */
			GlobalScope scope;
			Compiler compiler(scope);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			auto root = docs::Helpers::createApiMetadata();
			auto compare = [&](const char* name, FunctionClass::Ptr native)
			{
				auto owner = docs::Helpers::find(*root, name);
				expect(owner != nullptr && native != nullptr, name);
				if (owner == nullptr || native == nullptr) return;
				StringArray expected, actual;
				for (auto method : owner->children)
					if (method->matchesType(docs::Item::DataType::Function))
						expected.add(docs::Helpers::methodSignature(*method));
				Array<NamespacedIdentifier> seen;
				for (auto id : native->getFunctionIds())
				{
					if (id.getParent().toString() != name || !seen.addIfNotAlreadyThere(id)) continue;
					Array<FunctionData> matches;
					native->addMatchingFunctions(matches, id);
					for (const auto& f : matches)
					{
						actual.add(f.getSignature({}, false).replace(String(name) + "::", ""));
						expect(f.getDocumentation().isNotEmpty(), id.toString());
					}
				}
				expected.sort(false);
				actual.sort(false);
				expectEquals(actual.joinIntoString("\n"), expected.joinIntoString("\n"), name);
			};
			ComplexType::Ptr blockType = new DynType(TypeInfo(Types::ID::Float));
			compare("Math", new MathFunctions(false, blockType));
			compare("ranges", compiler.getInbuiltFunctionClass());
		}

		if (shouldRunTest("Index template declarations and conditional fields"))
		{
			/** Setup: Collect the generic index catalogue independently of the compiler.
			 *  Scenario: Compare every registered template and its parameter defaults with the catalogue.
			 *  Expected: Exact qualified names and defaults. Conditional loop fields have no validation children.
			 */
			GlobalScope scope;
			Compiler compiler(scope);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			auto root = docs::Helpers::createApiMetadata();
			int count = 0;
			for (const auto& t : compiler.getNamespaceHandler().getTemplateClassTypes())
			{
				if (t.id.id.getParent() != NamespacedIdentifier("index")) continue;
				++count;
				auto name = t.id.id.toString();
				auto owner = docs::Helpers::find(*root, Identifier(name));
				expect(owner != nullptr && t.apiMetadata != nullptr, name);
				if (owner == nullptr) continue;
				auto params = docs::Helpers::find(*owner, "$templateParameters");
				expect(params != nullptr && params->children.size() == t.argList.size(), name);
				if (params == nullptr || params->children.size() != t.argList.size()) continue;
				for (int i = 0; i < t.argList.size(); ++i)
				{
					const auto& p = t.argList.getReference(i);
					auto field = params->children[i];
					expect(field->id == p.argumentId.getIdentifier(), name);
					expect(field->typeString == (p.t == TemplateParameter::TypeTemplateArgument ? "typename" : "int"));
					expect(field->optional == p.constantDefined, name);
					if (p.constantDefined) expect(field->defaultValue.isInt() && (int)field->defaultValue == p.constant);
				}
				const bool conditional = name == "index::normalised" || name == "index::unscaled";
				for (auto id : { "start", "length" })
				{
					auto field = docs::Helpers::find(*owner, id);
					expect((field != nullptr) == (conditional || name == "index::looped"), name);
					if (field == nullptr) continue;
					expect(field->children.isEmpty() && field->defaultValue.isVoid());
					expect(field->optional == conditional && field->availability.isNotEmpty() == conditional);
				}
			}
			expectEquals(count, 8);
		}

		if (shouldRunTest("Standalone API matches public native registrations"))
		{
			/** Setup: Collect standalone metadata separately from a compiler with the built-ins.
			 *  Scenario: Compare public declarations in both directions, then corrupt fresh catalogue copies.
			 *  Expected: Exact agreement including duplicates, template order, references and return types.
			 */
			GlobalScope scope;
			Compiler compiler(scope);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			using Item = docs::Item;
			auto find = [](Item::Ptr parent, const Identifier& name) -> Item::Ptr
			{
				if (parent != nullptr)
					for (auto child : parent->children)
						if (child->id == name)
							return child;
				return nullptr;
			};

			// Compare sorted lists so duplicates fail. Resolve only the spellings used by these fixtures.
			auto documented = [](Item::Ptr owner, const String& element, int channels = 0)
			{
				StringArray entries;
				auto type = [&](const String& spelling) -> String
				{
					if (spelling == "block") return "dyn<float>";
					if (spelling == "auto&" && (owner->id == Identifier("MonoSample") ||
						owner->id == Identifier("StereoSample"))) return "any&";
					if (spelling == "dyn<DataType>") return "dyn<" + element + ">";
					if (spelling == "auto&" && owner->id == Identifier("span")) return "any&";
					if (spelling == "auto&" && owner->id == Identifier("dyn")) return "any";
					if (spelling == "ElementType&") return element + "&";
					if (spelling == "const ElementType&") return "const " + element + "&";
					if (spelling == "T&") return "ProcessDataDyn&";
					if (channels > 0) return spelling.replace("NumChannels", String(channels));
					return spelling;
				};
				for (auto item : owner->children)
				{
					auto name = item->id.toString();
					if (name == "$templateParameters")
					{
						StringArray params;
						for (auto p : item->children)
							params.add(p->typeString + " " + p->id.toString());
						entries.add("template<" + params.joinIntoString(", ") + ">");
					}
					else if (item->matchesType(Item::DataType::Function))
					{
#if !SNEX_ASMJIT_BACKEND
						if (owner->id == Identifier("dyn") && name == "toSimd") continue;
#endif
						String result = "void";
						StringArray args;
						for (auto field : item->children)
						{
							if (field->id == Identifier("$returnType"))
								result = type(field->typeString);
							else if (field->id == Identifier("$templateParameters"))
							{
								for (auto p : field->children)
									entries.add(name + "<" + p->typeString + " " + p->id.toString() + ">");
							}
							else if (field->id != Identifier("$availability"))
								args.add(type(field->typeString) + " " + field->id.toString() + (field->optional ? " = ..." : ""));
						}
						entries.add(result + " " + name + "(" + args.joinIntoString(", ") + ")");
					}
					else
						entries.add(type(item->typeString) + " " + name);
				}
				entries.sort(false);
				return entries.joinIntoString("\n");
			};

			auto root = docs::Helpers::createApiMetadata();
			struct Fixture { const char* name; Types::ID element = Types::ID::Void; int channels = 0; };
			const Fixture fixtures[] = {
				{ "PrepareSpecs" }, { "HiseEvent" }, { "sfloat" }, { "sdouble" }, { "DataReadLock" },
				{ "ModValue" }, { "PolyData", Types::ID::Float }, { "PolyData", Types::ID::Double },
				{ "OscProcessData" }, { "ProcessDataDyn" }, { "ProcessData", Types::ID::Void, 2 },
				{ "ProcessData", Types::ID::Void, 4 }, { "FrameProcessor", Types::ID::Void, 2 },
				{ "FrameProcessor", Types::ID::Void, 4 }, { "span", Types::ID::Float, 8 },
				{ "dyn", Types::ID::Float }, { "dyn", Types::ID::Double },
				{ "heap", Types::ID::Float }, { "heap", Types::ID::Integer },
				{ "ExternalData" }, { "MonoSample" }, { "StereoSample" }, { "FFTInfo" },
				{ "ChannelPtr" }, { "ExternalFunction" }, { "ExternalFunctionMap" }, { "ranges::Identity" }
			};
			for (const auto& fixture : fixtures)
			{
				const auto element = fixture.element;
				const auto id = NamespacedIdentifier::fromString(fixture.name);
				const bool poly = id == NamespacedIdentifier("PolyData");
				const bool array = !poly && element != Types::ID::Void;
				auto owner = find(root, Identifier(fixture.name));
				int count = 0;
				for (auto entry : root->children)
					if (entry->id == Identifier(fixture.name)) ++count;
				expectEquals(count, 1, id.toString());
				if (owner == nullptr) continue;

				StringArray entries;
				TemplateParameter::List instance;
				if (element != Types::ID::Void)
					instance.add(TemplateParameter(TypeInfo(element)));
				if (poly)
					instance.add(TemplateParameter(element == Types::ID::Float ? 16 : 8));
				else if (fixture.channels > 0)
					instance.add(TemplateParameter(fixture.channels));
				if (!instance.isEmpty())
				{
					for (const auto& t : compiler.getNamespaceHandler().getTemplateClassTypes())
					{
						if (t.id.id != id) continue;
						StringArray params;
						for (const auto& p : t.argList)
						{
							String kind = p.t == TemplateParameter::TypeTemplateArgument ? "typename" : "int";
							params.add(kind + " " + p.argumentId.getIdentifier().toString());
						}
						entries.add("template<" + params.joinIntoString(", ") + ">");
					}
				}
				auto native = compiler.getComplexType(id, instance, true);
				auto* st = dynamic_cast<StructType*>(native.get());
				expect(native != nullptr && (st == nullptr) == array, id.toString());
				if (native == nullptr || (!array && st == nullptr)) continue;
				for (int i = 0; st != nullptr && i < st->getNumMembers(); ++i)
				{
					auto name = st->getMemberName(i);
					if (st->getMemberVisibility(name) == NamespaceHandler::Visibility::Public)
						entries.add(st->getMemberTypeInfo(name).toString(false) + " " + name.toString());
				}
				if (id == NamespacedIdentifier("ProcessData") || id == NamespacedIdentifier("ProcessDataDyn"))
				{
					// The direct template factory creates the concrete method only when requested.
					auto as = st->getTemplateInstanceId();
					as.id = id.getChildId("as");
					auto& handler = compiler.getNamespaceHandler();
					for (const auto& method : handler.getAllTemplateObjectsWith(as))
						for (const auto& p : method.argList)
						{
							expect(p.t == TemplateParameter::TypeTemplateArgument);
							entries.add("as<typename " + p.argumentId.getIdentifier().toString() + ">");
						}
					auto r = Result::ok();
					auto target = compiler.getComplexType(NamespacedIdentifier("ProcessDataDyn"));
					handler.createTemplateFunction(as, { TemplateParameter(TypeInfo(target)) }, r);
					expect(r.wasOk(), r.getErrorMessage());
				}
				FunctionClass::Ptr fc = native->getFunctionClass();
				expect(fc != nullptr);
				if (fc == nullptr) continue;
				Array<NamespacedIdentifier> ids;
				for (const auto& name : fc->getFunctionIds())
				{
					if (FunctionClass::isConstructor(name) || FunctionClass::isDestructor(name) ||
						name.getIdentifier() == Identifier("operator[]") || !ids.addIfNotAlreadyThere(name) ||
						(st != nullptr && st->getMethodVisibility(name.getIdentifier()) != NamespaceHandler::Visibility::Public))
						continue;
					Array<FunctionData> matches;
					fc->addMatchingFunctions(matches, name);
					for (const auto& f : matches)
					{
						if (array)
						{
							const auto method = name.getIdentifier();
							const bool resize = method == Identifier("setSize") || method == Identifier("makeCopyOf");
							expect(f.isRealtimeSafe() == !resize, name.toString());
							expect(f.getDocumentation().contains("> **Warning: Not realtime-safe**") == resize, name.toString());
						}
						StringArray args;
						for (const auto& arg : f.args)
							args.add(arg.typeInfo.toString(false) + " " + arg.id.getIdentifier().toString()
								+ (f.hasDefaultParameter(arg) ? " = ..." : ""));
						entries.add(f.returnType.toString(false) + " " + name.getIdentifier().toString()
							+ "(" + args.joinIntoString(", ") + ")");
					}
				}
				entries.sort(false);
				const auto expected = entries.joinIntoString("\n");
				const auto spelling = TypeInfo(element).toString(false);
				const auto actual = documented(owner, spelling, fixture.channels);
				expectEquals(actual.replace("\n", "; "), expected.replace("\n", "; "), native->toString());
				if (!poly && owner->id != Identifier("ModValue")) continue;
				auto bad = find(docs::Helpers::createApiMetadata(), id.getIdentifier());
				auto method = find(bad, poly ? "get" : "getChangedValue");
				auto result = find(method, "$returnType");
				expect(result != nullptr);
				if (result == nullptr) continue;
				bad->children.add(method);
				expect(documented(bad, spelling) != expected);
				bad->children.removeLast();
				result->typeString = "double";
				expect(documented(bad, spelling) != expected);
				bad->children.removeObject(method);
				expect(documented(bad, spelling) != expected);
				expectEquals(documented(owner, spelling), expected);
			}
		}

		if (shouldRunTest("PolyData retains generic metadata across instantiations"))
		{
			/** Setup: Register the built-ins without parsing a document.
			 *  Scenario: Inspect the generic tree, instantiate two element types and try a mismatched method.
			 *  Expected: Shared help, independent concrete types and no mutation of the generic declaration.
			 */
			GlobalScope scope;
			Compiler compiler(scope);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			const NamespacedIdentifier poly("PolyData");
			FunctionData::DocItem::Ptr root;
			for (const auto& t : compiler.getNamespaceHandler().getTemplateClassTypes())
				if (t.id.id == poly)
					root = t.apiMetadata;

			auto child = [](FunctionData::DocItem::Ptr parent, const Identifier& name) -> FunctionData::DocItem::Ptr
			{
				if (parent != nullptr)
					for (auto item : parent->children)
						if (item->id == name)
							return item;
				return nullptr;
			};

			auto params = child(root, "$templateParameters");
			expect(child(params, "ElementType") != nullptr && child(params, "NumVoices") != nullptr);
			expect(child(root, "begin") == nullptr);
			auto method = child(root, "get");
			auto result = child(method, "$returnType");
			expect(result != nullptr);
			if (result != nullptr)
			{
				expectEquals(result->typeString, String("ElementType&"));
				for (auto element : { Types::ID::Float, Types::ID::Double })
				{
					auto type = compiler.getComplexType(poly, { TemplateParameter(TypeInfo(element)),
						TemplateParameter(element == Types::ID::Float ? 16 : 8) });
					Array<FunctionData> matches;
					if (type != nullptr)
					{
						auto* st = dynamic_cast<StructType*>(type.get());
						expect(st != nullptr);
						if (st != nullptr)
						{
							expect(st->getMethodVisibility("begin") == NamespaceHandler::Visibility::Private);
							for (int i = 0; i < st->getNumMembers(); ++i)
								expect(st->getMemberVisibility(st->getMemberName(i)) == NamespaceHandler::Visibility::Private);
						}
						FunctionClass::Ptr fc = type->getFunctionClass();
						if (fc != nullptr)
							fc->addMatchingFunctions(matches, fc->getClassName().getChildId("get"));
					}
					expectEquals(matches.size(), 1);
					if (matches.size() == 1)
					{
						auto& f = matches.getReference(0);
						expect(f.returnType == element && f.returnType.isRef());
						expect(f.documentation == method);
						expect(f.applyDocumentation(child(root, "size")).failed());
						expect(f.documentation == method);
					}
				}
				expectEquals(result->typeString, String("ElementType&"));
			}
		}

#endif

		if (shouldRunTest("Shared SNEX completion providers"))
		{
			/** Setup: A diagnostics snapshot and the production providers without a language manager.
			 *  Scenario: Query an incomplete local identifier and a Math receiver synchronously.
			 *  Expected: Both providers return matching insertion text without executing SNEX.
			 */
			String line = "void test() { int value = 42; val";
			auto report = Diagnostics::createReport({ line, base, 2 });
			expect(report->rootScope != nullptr);
			if (report->rootScope != nullptr)
			{
				mcl::TokenCollection tokens("SNEX");
				snex::debug::addCompletionProviders(tokens, [report] { return report->rootScope; },
				                                    [line] { return line; });
				tokens.rebuild();
				auto check = [&](String text, String expected)
				{
					auto c = mcl::CompletionContext::parse(text, text.length());
					auto list = tokens.getTokens(report->rootScope->closeLocation, c.previousExpression);
					for (auto t : tokens.filter(list, c.input, c.previousExpression, 0))
						if (t->getCodeToInsert(c.input).startsWith(expected))
							return true;
					return false;
				};
				expect(check(line, "value"));
				expect(check("Math.si", "sin("));
			}
		}
#endif

		if (shouldRunTest("Strict validation preserves recoverable completion symbols"))
		{
			/** Setup: A function containing an unknown name, followed by a valid declaration.
			 *  Scenario: Run strict function validation after building the recoverable report.
			 *  Expected: The error points at the unknown name and later symbols remain available.
			 */
			const String code = "int f() { return missing; }\nint laterValue = 2;";
			auto report = Diagnostics::createReport({ code, base, 2 });
			auto issue = Compiler::validateSyntax(code, base, 2, {});
			expect(issue.failed() && issue.errorMessage.contains("missing"));
			expectEquals(issue.charIndex, code.indexOf("missing"));
			expect(issue.sameUriAndProcessorId(base));
			expect(report->errors.isEmpty());
			auto tree = report->rootScope;
			expect(tree != nullptr);
			if (tree != nullptr)
				expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "later").size(), 1);
			expect(Compiler::validateSyntax("int f() { return 1; }", base, 2, {}).wasOk());
		}

		if (shouldRunTest("Realtime checks stop at incomplete arguments"))
		{
			/** Setup: An editor snapshot ending just after a call's opening parenthesis.
			 *  Scenario: Run the function call parser during a realtime safety check.
			 *  Expected: The parser reaches EOF and returns without diagnosing the unfinished call.
			 */
			auto report = Diagnostics::createReport({ "void process() { Engine.getUptime(", base, 2 });
			expect(report->rootScope != nullptr);
			if (report->rootScope != nullptr)
				Diagnostics::checkRealtimeSafety(report, {});
			expect(report->errors.isEmpty());
		}

		if (shouldRunTest("Unicode source offsets survive preprocessing and diagnostics"))
		{
			/** Setup: A supplementary character in a comment followed by a declaration or an invalid token.
			 *  Scenario: Parse both snapshots, including a directive after the comment.
			 *  Expected: Locations count JUCE code points rather than UTF-8 bytes.
			 */
			const auto prefix = String("/*") + String::charToString(0x1f600) + "*/ ";
			const auto code = prefix + "int number = 1;";
			auto tree = Diagnostics::buildDiagnosticTree({ code, base, 2 });
			expect(tree != nullptr);
			if (tree != nullptr)
			{
				auto node = tree->getSubTreeWithId("number", true);
				expect(node != nullptr);
				if (node != nullptr)
					expectEquals(node->getTokenLocation().charIndex, code.indexOf("number"));
			}
			for (auto suffix : { String("@; int ok;"), String("\r\n#error bad") })
			{
				auto report = Diagnostics::createReport({ prefix + suffix, base, 2 });
				expectEquals(report->errors.size(), 1);
				if (!report->errors.isEmpty())
					expectEquals(report->errors[0].charIndex, prefix.length() + (suffix.startsWith("@") ? 0 : 9));
			}
		}

		if(shouldRunTest("Typed parameters and locals survive incomplete source"))
		{
			/** Setup: A function with a typed parameter and a typed local.
			 *  Scenario: The next statement ends at an incomplete member expression.
			 *  Expected: Both definitions retain their types without compiling.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "void process(HiseEvent& e) { int value = 1; e.", base, 2 });
			auto function = tree->getSubTreeWithId("process", true);
			expect(function != nullptr);
			if (function != nullptr)
			{
				auto parameter = function->getSubTreeWithId("e", true);
				auto local = function->getSubTreeWithId("value", true);
				expect(parameter != nullptr && local != nullptr);
				if (parameter != nullptr)
				{
					expect(parameter->category == Identifier("parameter"));
					expect((bool)parameter->data->getProperty("isRef"));
					expect(parameter->data->getProperty("typeInfo").getObject() != nullptr);
				}
				if (local != nullptr)
					expectEquals(local->data->getProperty("typeInfo").toString(), String("int"));
			}
			expectEquals(tree->uri, base.uri);
		}

		if(shouldRunTest("Tree owns templated complex types after the parser goes away"))
		{
			/** Setup: Parse a declaration of a built-in templated complex type.
			 *  Scenario: Inspect its node after buildDiagnosticTree returns.
			 *  Expected: The tree's typeInfo property owns the complex type.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "void process(ProcessData<2>& data) {}", base, 2 });
			auto parameter = tree->getSubTreeWithId("data", true);
			expect(parameter != nullptr);
			if (parameter != nullptr)
			{
				auto* type = dynamic_cast<ComplexType*>(parameter->data->getProperty("typeInfo").getObject());
				expect(type != nullptr);
				if (type != nullptr)
					expect(type->toString().contains("ProcessData"));
				expect((bool)parameter->data->getProperty("isRef"));
			}
		}

		if(shouldRunTest("Built-in complex types expose registered functions"))
		{
			/** Setup: An uncompiled function has a typed HiseEvent parameter.
			 *  Scenario: Resolve e.getN against its location tree.
			 *  Expected: HiseEvent's registered method is offered without compiling.
			 */
			String source = "void process(HiseEvent& e) { e.getN";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto symbols = Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "e.getN");
			bool found = false;
			for (const auto& symbol : symbols)
				found |= symbol.name == "getNoteNumber" && symbol.isFunction;
			expect(found);
		}

		if(shouldRunTest("External data, read lock, and modulation types are registered"))
		{
			/** Setup: Each external type is declared without compiling its use.
			 *  Scenario: Query a field or method in incomplete source.
			 *  Expected: The registered type supplies the member completion.
			 */
			struct Case { const char* source; const char* expression; const char* expected; };
			const Case cases[] = {
				{ "void process() { ExternalData data; data.num", "data.num", "numSamples" },
				{ "void process() { DataReadLock lock; lock.isL", "lock.isL", "isLocked" },
				{ "void process() { ModValue mod; mod.getMod", "mod.getMod", "getModValue" }
			};

			for (const auto& c : cases)
			{
				auto tree = Diagnostics::buildDiagnosticTree({c.source, base, 2});
				bool found = false;
				for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, c.expression))
					found |= symbol.name == c.expected;
				expect(found, c.expected);
			}
		}

		if(shouldRunTest("Template headers do not hide class method locals"))
		{
			/** Setup: A templated struct contains a method with a built-in local.
			 *  Scenario: Resolve the local's member without instantiating the template.
			 *  Expected: The struct and method scopes and the local remain visible.
			 */
			String source = "template <int NV> struct Something { void dudel() { "
				"PrepareSpecs ps; ps.sam";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto st = tree->getSubTreeWithId("Something", true);
			expect(st != nullptr);
			if (st != nullptr)
				expect(st->category == Identifier("struct"));
			expect(tree->getSubTreeWithId("ps", true) != nullptr);
			bool found = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "ps.sam"))
				found |= symbol.name == "sampleRate";
			expect(found);
		}

		if(shouldRunTest("Template function headers do not hide local declarations"))
		{
			/** Setup: A template method omits a return type while being edited.
			 *  Scenario: Resolve a built-in local in its incomplete body.
			 *  Expected: The local is visible without template substitution.
			 */
			String source = "template <typename T> someMethod() { sfloat data; data.set";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			expect(tree->getSubTreeWithId("data", true) != nullptr);
			bool found = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "data.set"))
				found |= symbol.name == "set";
			expect(found);
		}

		if (shouldRunTest("Unknown template types do not erase later locals"))
		{
			/** Setup: A method uses an unresolved template type in its signature.
			 *  Scenario: Scan an incomplete method body with a known local.
			 *  Expected: The known local still resolves without template substitution.
			 */
			String source = "template <typename T> struct Holder { T process(T value) { "
				"sfloat data; data.set";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			expect(tree->getSubTreeWithId("data", true) != nullptr);
			bool found = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "data.set"))
				found |= symbol.name == "set";
			expect(found);
		}

		if (shouldRunTest("Standalone type provider includes registered external types"))
		{
			/** Setup: Register SNEX's non-template built-in types for the editor.
			 *  Scenario: Request global autocomplete tokens.
			 *  Expected: ExternalData, DataReadLock, and ModValue are offered.
			 */
			debug::ExternalTypeProvider provider;
			mcl::TokenCollection::List tokens;
			provider.addTokens(tokens);
			for (auto name : { "ExternalData", "DataReadLock", "ModValue" })
			{
				bool found = false;
				for (auto token : tokens)
					found |= token->tokenContent == name && token->matches(name, "", 0) &&
						!token->matches(name, "other.", 0);
				expect(found, name);
			}
		}

		if (shouldRunTest("Templated built-in receivers expose registered methods"))
		{
			/** Setup: A ProcessData<2> parameter in incomplete source.
			 *  Scenario: Resolve data.toFrame without compiling.
			 *  Expected: The registered toFrameData method is offered.
			 */
			String source = "void process(ProcessData<2>& data) { data.toFrame";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto symbols = Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "data.toFrame");
			bool found = false;
			for (const auto& symbol : symbols)
				found |= symbol.name == "toFrameData" && symbol.isFunction;
			expect(found);
		}

		if (shouldRunTest("Index templates complete after their namespace qualifier"))
		{
			/** Setup: Register the index template autocomplete tokens.
			 *  Scenario: Complete cl after typing index::.
			 *  Expected: Clamped matches and inserts without repeating index::.
			 */
			debug::TemplateProvider provider;
			mcl::TokenCollection::List tokens;
			provider.addTokens(tokens);
			bool found = false;
			for (auto token : tokens)
			{
				if (!token->tokenContent.startsWith("index::clamped"))
					continue;

				found = true;
				expect(token->matches("cl", "index::", 0));
				expect(token->getCodeToInsert("index::cl").startsWith("clamped<"));
				expect(token->matches("ind", "", 0));
				break;
			}
			expect(found);
		}

		if (shouldRunTest("Private members remain in the tree but not in completions"))
		{
			/** Setup: A struct declares both public and private fields.
			 *  Scenario: Query an Obj instance and inspect the definition tree.
			 *  Expected: The private field is indexed but not suggested.
			 */
			String source = "struct Obj { public: int something = 90; private: double hidden = 1.0; "
				"int secret() { return 1; } }; void f(Obj obj) { obj.";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto hidden = tree->getSubTreeWithId("hidden", true);
			expect(hidden != nullptr);
			if (hidden != nullptr)
				expectEquals((int)hidden->data->getProperty("visibility"),
				(int)NamespaceHandler::Visibility::Private);
			bool foundPublic = false;
			bool foundPrivate = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "obj."))
			{
				foundPublic |= symbol.name == "something";
				foundPrivate |= symbol.name == "hidden" || symbol.name == "secret";
			}
			expect(foundPublic && !foundPrivate);
		}

		if (shouldRunTest("Existing external private fields remain hidden"))
		{
			/** Setup: DataReadLock and ExternalData have private implementation fields.
			 *  Scenario: Request all members of typed parameters.
			 *  Expected: Public members remain, private fields are omitted.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "void f(DataReadLock lock, ExternalData data) { lock.", base, 2 });
			bool isLocked = false;
			bool internalLock = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "lock."))
			{
				isLocked |= symbol.name == "isLocked";
				internalLock |= symbol.name == "holdsLock" || symbol.name == "complexDataPtr";
			}
			expect(isLocked && !internalLock);
			expect(Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "data.isXYZAudioData").isEmpty());
		}

		if (shouldRunTest("ProcessData raw pointer is private in the type registry"))
		{
			/** Setup: ProcessData<2> has public metadata and an internal data pointer.
			 *  Scenario: Resolve members on a typed parameter.
			 *  Expected: numSamples is visible; data is private in the registry and hidden.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "void f(ProcessData<2>& pd) { pd.", base, 2 });
			auto pd = tree->getSubTreeWithId("pd", true);
			expect(pd != nullptr);
			if (pd != nullptr)
			{
				auto type = dynamic_cast<StructType*>(pd->data->getProperty("typeInfo").getObject());
				expect(type != nullptr);
				if (type != nullptr)
					expect(type->getMemberVisibility("data") == NamespaceHandler::Visibility::Private);
			}

			bool samples = false;
			bool rawData = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "pd."))
			{
				samples |= symbol.name == "numSamples";
				rawData |= symbol.name == "data";
			}
			expect(samples && !rawData);
		}

		if (shouldRunTest("Class members are private until a public section"))
		{
			/** Setup: A class has a default-private field and a public field.
			 *  Scenario: Complete a typed instance from another function.
			 *  Expected: Both fields are indexed; only the public one is offered.
			 */
			String source = "class Obj { int hidden; public: int shown; }; "
				"void f(Obj obj) { obj.";
			auto tree = Diagnostics::buildDiagnosticTree({source, base, 2});
			expect(tree->getSubTreeWithId("hidden", true) != nullptr);
			bool shown = false;
			bool hidden = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "obj."))
			{
				shown |= symbol.name == "shown";
				hidden |= symbol.name == "hidden";
			}
			expect(shown && !hidden);
		}

		if (shouldRunTest("Qualified lookup finds only static struct members"))
		{
			/** Setup: Two structs with static and instance fields.
			 *  Scenario: Complete Other::va from within X::method.
			 *  Expected: Only Other's matching static field is visible.
			 */
			String source = "struct Other { static const int value = 90; int variable; "
				"static int getValue() { return value; } }; "
				"struct X { int method() { return Other::va";
			auto tree = Diagnostics::buildDiagnosticTree({source, base, 2});
			auto cursor = tree->closeLocation;
			auto values = Diagnostics::resolveDiagnosticSymbols(tree, cursor, "Other::va");
			expectEquals(values.size(), 1);
			if (!values.isEmpty())
			{
				expectEquals(values[0].node->id.toString(), String("value"));
				expect(values[0].type.getType() == Types::ID::Integer);
			}
			expect(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "Other::var").isEmpty());
			expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "Other::get").size(), 1);
		}

		if (shouldRunTest("Nested namespace qualification and explicit root"))
		{
			/** Setup: A namespace with a struct and an ordinary namespace variable.
			 *  Scenario: Resolve relative and root-qualified expressions from a method.
			 *  Expected: Each qualifier walks its own scope, not unrelated subtrees.
			 */
			String source = "namespace N { int setting = 1; "
				"struct Other { static const int value = 90; int instance; }; "
				"struct X { int method() { return Other::va";
			auto tree = Diagnostics::buildDiagnosticTree({source, base, 2});
			auto cursor = tree->closeLocation;
			expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "Other::va").size(), 1);
			expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "N::Other::va").size(), 1);
			expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "::N::Other::va").size(), 1);
			expect(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "::Other::va").isEmpty());
			expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "N::set").size(), 1);
		}

		if (shouldRunTest("Relative and root-qualified types with the same name"))
		{
			/** Setup: A root struct and a namespaced struct share an identifier.
			 *  Scenario: Complete Other:: and ::Other:: within the namespace.
			 *  Expected: Each expression selects only the correct struct.
			 */
			String source = "struct Other { static const int rootValue = 1; }; "
				"namespace N { struct Other { static const int nestedValue = 2; }; "
				"struct X { int method() { return Other::";
			auto tree = Diagnostics::buildDiagnosticTree({source, base, 2});
			auto cursor = tree->closeLocation;
			auto relative = Diagnostics::resolveDiagnosticSymbols(tree, cursor, "Other::");
			auto absolute = Diagnostics::resolveDiagnosticSymbols(tree, cursor, "::Other::");
			expectEquals(relative.size(), 1);
			expectEquals(absolute.size(), 1);
			if (!relative.isEmpty())
				expectEquals(relative[0].node->id.toString(), String("nestedValue"));
			if (!absolute.isEmpty())
				expectEquals(absolute[0].node->id.toString(), String("rootValue"));
		}

		if (shouldRunTest("Instance lookup and nearest enclosing struct"))
		{
			/** Setup: A nested struct method with an outer field and a typed argument.
			 *  Scenario: Resolve an instance field and unqualified names.
			 *  Expected: Outer fields are not implicit members of Inner.
			 */
			String source = "struct Outer { int outerValue; "
				"struct Inner { int innerValue; int method(Inner other) { other.innerValue; innerV";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto cursor = tree->closeLocation;
			expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "other.innerV").size(), 1);
			expectEquals(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "innerV").size(), 1);
			expect(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "outerV").isEmpty());
		}

		if (shouldRunTest("Local shadowing and declaration order"))
		{
			/** Setup: An inner block shadows a typed local; a third local follows.
			 *  Scenario: Resolve names at the inner use and the later outer use.
			 *  Expected: Nearest preceding declarations win, future locals stay hidden.
			 */
			String source = "void f() { int value; { float value; value; } value; int future; }";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto inner = tree->closeLocation;
			inner.charIndex = source.indexOf("value; }") + 2;
			auto innerValue = Diagnostics::resolveDiagnosticSymbols(tree, inner, "value");
			expectEquals(innerValue.size(), 1);
			if (!innerValue.isEmpty())
				expect(innerValue[0].type.getType() == Types::ID::Float);

			auto outer = tree->closeLocation;
			outer.charIndex = source.indexOf("} value;") + 4;
			auto outerValue = Diagnostics::resolveDiagnosticSymbols(tree, outer, "value");
			expectEquals(outerValue.size(), 1);
			if (!outerValue.isEmpty())
				expect(outerValue[0].type.getType() == Types::ID::Integer);
			expect(Diagnostics::resolveDiagnosticSymbols(tree, outer, "future").isEmpty());
		}

		if (shouldRunTest("Resolver rejects a tree from another source"))
		{
			/** Setup: A completed diagnostic tree belongs to one source URI.
			 *  Scenario: Query it from an editor showing a different file.
			 *  Expected: No symbols from the previous source are returned.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "int previous;", base, 2 });
			auto cursor = tree->closeLocation;
			cursor.uri = "other.snex";
			expect(Diagnostics::resolveDiagnosticSymbols(tree, cursor, "previous").isEmpty());
		}

		if (shouldRunTest("Using aliases preserve external and source-defined member types"))
		{
			/** Setup: A using alias names PrepareSpecs and a source-defined struct.
			 *  Scenario: Complete a typed alias variable and an auto copy.
			 *  Expected: Both aliases resolve to the original complex types.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "using MyType = PrepareSpecs; MyType mt; "
				"struct Obj { int value; }; using Local = Obj; "
				"void f(Local obj) { auto copy = obj; copy.", base, 2 });
			bool sampleRate = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "mt.sa"))
				sampleRate |= symbol.name == "sampleRate";
			expect(sampleRate);
			bool value = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "copy.va"))
				value |= symbol.name == "value";
			expect(value);
			expect(tree->getSubTreeWithId("MyType", true) != nullptr);
		}

		if (shouldRunTest("Templated integer parameters resolve as one in editor types"))
		{
			/** Setup: A method and a struct use integer template parameters.
			 *  Scenario: Infer FrameProcessor from ProcessData<NC> in each body.
			 *  Expected: Both receivers have FrameProcessor<1> members.
			 */
			auto methodTree = Diagnostics::buildDiagnosticTree({ "template <int NC> void process(ProcessData<NC>& pd) "
				"{ auto fd = pd.toFrameData(); fd.", base, 2 });
			bool next = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(methodTree, methodTree->closeLocation, "fd.ne"))
				next |= symbol.name == "next";
			expect(next);
			auto classTree = Diagnostics::buildDiagnosticTree({ "template <int NC> struct Holder { ProcessData<NC> pd; "
				"void f() { auto fd = pd.toFrameData(); fd.", base, 2 });
			next = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(classTree, classTree->closeLocation, "fd.ne"))
				next |= symbol.name == "next";
			expect(next);
		}

		if (shouldRunTest("Public inherited members resolve on derived receivers"))
		{
			/** Setup: Public source structs form a three-level inheritance chain.
			 *  Scenario: Complete Derived and Leaf receivers and infer an inherited field.
			 *  Expected: Public ancestor fields and derived fields remain available.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "struct Base { private: int hidden; public: int x; }; "
				"class Derived : public Base { public: int value; }; "
				"struct Leaf : Derived { int leaf; }; "
				"void f(Derived dd, Leaf ll) { auto result = dd.x; ll.", base, 2 });
			bool value = false, inherited = false, hidden = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "dd."))
			{
				value |= symbol.name == "value";
				inherited |= symbol.name == "x";
				hidden |= symbol.name == "hidden";
			}
			expect(value && inherited && !hidden);
			bool leaf = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "ll."))
				leaf |= symbol.name == "leaf";
			expect(leaf);
			bool x = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "ll.x"))
				x |= symbol.name == "x";
			expect(x);
			auto result = tree->getSubTreeWithId("result", true);
			expect(result != nullptr);
			if (result != nullptr)
				expectEquals(result->data->getProperty("typeInfo").toString(), String("int"));
		}

		if (shouldRunTest("Private derived names hide public base members"))
		{
			/** Setup: A derived class redeclares a public base field privately.
			 *  Scenario: Query that field on a derived instance.
			 *  Expected: The hidden base field is not exposed by autocomplete.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "struct Base { int x; }; "
				"struct Derived : Base { private: int x; public: int value; }; "
				"void f(Derived dd) { dd.", base, 2 });
			bool value = false, x = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "dd."))
			{
				value |= symbol.name == "value";
				x |= symbol.name == "x";
			}
			expect(value && !x);
		}

		if (shouldRunTest("AutoPass resolves member calls and subsequent auto locals"))
		{
			/** Setup: A ProcessData parameter has a typed toFrameData() method.
			 *  Scenario: Two autos use the previous inferred type; a call result has a field.
			 *  Expected: FrameProcessor members are available and the field is integer.
			 */
			String source = "void process(ProcessData<2>& data) { "
				"auto fd = data.toFrameData(); auto second = fd; "
				"auto index = data.toFrameData().frameIndex; second.";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto fd = tree->getSubTreeWithId("fd", true);
			auto second = tree->getSubTreeWithId("second", true);
			auto index = tree->getSubTreeWithId("index", true);
			expect(fd != nullptr && second != nullptr && index != nullptr);
			if (fd != nullptr && second != nullptr && index != nullptr)
			{
				auto start = (int)fd->data->getProperty("initializerStart");
				auto end = (int)fd->data->getProperty("initializerEnd");
				expectEquals(source.substring(start, end), String("data.toFrameData()"));
				expect(fd->data->hasProperty("typeInfo"));
				expect(second->data->hasProperty("typeInfo"));
				expectEquals(index->data->getProperty("typeInfo").toString(), String("int"));
			}
			bool next = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "second."))
				next |= symbol.name == "next" && symbol.isFunction;
			expect(next);
		}

		if (shouldRunTest("AutoPass resolves nested fields, calls, and double subscripts"))
		{
			/** Setup: A source struct returns another source struct with a field.
			 *  Scenario: Infer a method-call field, two nested subscripts, then an auto copy.
			 *  Expected: Scalar and struct types propagate through each expression.
			 */
			String source = "struct Obj { int value; Obj get() { return Obj(); } }; "
				"void f(Obj obj, span<span<Obj, 2>, 3>& grid) { "
				"auto n = obj.get().value; auto element = grid[0][1]; "
				"auto copy = element; copy.";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto n = tree->getSubTreeWithId("n", true);
			auto element = tree->getSubTreeWithId("element", true);
			auto copy = tree->getSubTreeWithId("copy", true);
			expect(n != nullptr && element != nullptr && copy != nullptr);
			if (n != nullptr && element != nullptr && copy != nullptr)
			{
				expectEquals(n->data->getProperty("typeInfo").toString(), String("int"));
				expect(element->data->hasProperty("typeInfo"));
				expect(copy->data->hasProperty("typeInfo"));
			}
			bool value = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "copy."))
				value |= symbol.name == "value";
			expect(value);
		}

		if (shouldRunTest("AutoPass follows an overloaded subscript return type"))
		{
			/** Setup: ProcessData supplies operator[] returning a channel block.
			 *  Scenario: Index the process data and then index its channel block.
			 *  Expected: The nested expression has a float element type.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "void f(ProcessData<2>& pd) { auto sample = pd[0][1]; }", base, 2 });
			auto sample = tree->getSubTreeWithId("sample", true);
			expect(sample != nullptr);
			if (sample != nullptr)
				expectEquals(sample->data->getProperty("typeInfo").toString(), String("float"));
		}

		if (shouldRunTest("AutoPass leaves unsupported and ambiguous expressions unknown"))
		{
			/** Setup: A method name is overloaded and an initializer is a binary expression.
			 *  Scenario: Infer both, then a later valid identifier initializer.
			 *  Expected: Neither unsupported type is guessed; later types still resolve.
			 */
			String source = "struct Obj { Obj get(int x) { return Obj(); } "
				"Obj get(float x) { return Obj(); } int value; }; "
				"void f(Obj obj) { auto unknown = obj.get(1); "
				"auto arithmetic = obj.value + 1; auto known = obj; known.";
			auto tree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			auto unknown = tree->getSubTreeWithId("unknown", true);
			auto arithmetic = tree->getSubTreeWithId("arithmetic", true);
			expect(unknown != nullptr && arithmetic != nullptr);
			if (unknown != nullptr && arithmetic != nullptr)
			{
				expect(!unknown->data->hasProperty("typeInfo"));
				expect(!arithmetic->data->hasProperty("typeInfo"));
			}
			bool value = false;
			for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(tree, tree->closeLocation, "known."))
				value |= symbol.name == "value";
			expect(value);
		}

		if (shouldRunTest("Document words cannot replace member completions"))
		{
			/** Setup: An earlier line contains a standalone max token.
			 *  Scenario: Request completion after Math. or an object receiver.
			 *  Expected: A plain document word cannot displace a typed method.
			 */
			CodeDocument code;
			code.replaceAllContent("Math.max(1, 2); obj.hidden; index::clamped<2>;");
			mcl::TokenCollection::List tokens;
			mcl::SimpleDocumentTokenProvider::addTokensStatic(tokens, code);
			for (auto token : tokens)
			{
				if (token->tokenContent == "max")
					expect(!token->matches("max", "Math.", 0));
				if (token->tokenContent == "hidden")
					expect(!token->matches("hidden", "obj.", 0));
				if (token->tokenContent == "clamped")
					expect(!token->matches("cl", "index::", 0));
			}
		}

		if (shouldRunTest("Math min, max, and map retain parameter selections"))
		{
			/** Setup: The same Math token provider supplies all three functions.
			 *  Scenario: Inspect inserted text and selection ranges for each name.
			 *  Expected: Min and max behave like map, with selectable arguments.
			 */
			debug::MathFunctionProvider provider;
			mcl::TokenCollection::List tokens;
			provider.addTokens(tokens);
			for (auto name : { "min", "max", "map" })
			{
				bool found = false;
				for (auto token : tokens)
				{
					if (!token->matches(name, "Math.", 0) || !token->getCodeToInsert(name).startsWith(String(name) + "("))
						continue;

					found = true;
					auto selection = token->getSelectionRangeAfterInsert(String("Math.") + name);
					expect(!selection.isEmpty(), name);
					break;
				}
				expect(found, name);
			}
		}

		if (shouldRunTest("Editor collection rebuilds through the shared provider API"))
		{
			/** Setup: An editor collection with background work disabled.
			 *  Scenario: Register a provider through the base class, then clear and rebuild its cache.
			 *  Expected: Provider signals reach the editor and synchronous updates restore the entries.
			 */
			mcl::ThreadedTokenCollection editor(mcl::LanguageIds::SNEX);
			editor.setUseBackgroundThread(false);
			mcl::TokenCollection& collection = editor;
			auto provider = new debug::KeywordProvider();
			collection.addTokenProvider(provider);
			collection.updateIfSync();
			expect(editor.hasEntries("float", {}, 0));
			provider->signalClear(sendNotificationSync);
			expect(collection.getTokens(base, {}).isEmpty());
			collection.updateIfSync();
			expect(editor.hasEntries("float", {}, 0));
		}

		if (shouldRunTest("Cancelled editor rebuild preserves the last complete token list"))
		{
			/** Setup: An editor with a cached token and a provider that can cancel after producing two tokens.
			 *  Scenario: Cancel just before sorting, then retry without cancellation.
			 *  Expected: No exception escapes JUCE sort, the old cache survives, and the retry publishes sorted tokens.
			 */
			struct Provider : mcl::TokenCollection::Provider
			{
				void addTokens(mcl::TokenCollection::List& list) override
				{
					if (initial)
						list.add(new mcl::TokenCollection::Token("cached"));
					else
					{
						list.add(new mcl::TokenCollection::Token("second"));
						list.add(new mcl::TokenCollection::Token("first"));
						cancelled = cancelAfterAdding;
					}
				}

				bool shouldAbortTokenRebuild(Thread*) const override { return cancelled; }
				bool initial = true, cancelAfterAdding = true, cancelled = false;
			};

			mcl::ThreadedTokenCollection editor(mcl::LanguageIds::SNEX);
			editor.setUseBackgroundThread(false);
			auto provider = new Provider();
			editor.addTokenProvider(provider);
			editor.updateIfSync();
			provider->initial = false;
			editor.updateIfSync();
			auto cached = editor.getTokens(base, {});
			expectEquals(cached.size(), 1);
			if (cached.size() == 1)
				expectEquals(cached[0]->tokenContent, String("cached"));

			provider->cancelled = provider->cancelAfterAdding = false;
			editor.updateIfSync();
			auto updated = editor.getTokens(base, {});
			expectEquals(updated.size(), 2);
			if (updated.size() == 2)
				expectEquals(updated[0]->tokenContent, String("first"));
		}

		if (shouldRunTest("Editor extracts receiver and inserts typed completion"))
		{
			/** Setup: A text document and language manager have a diagnostic tree only.
			 *  Scenario: Extract the autocomplete context at e.getN.
			 *  Expected: Contextual tokens include getNoteNumber() without F5.
			 */
			String source = "void process(HiseEvent& e) { e.getN";
			CodeDocument code;
			code.replaceAllContent(source);
			mcl::TextDocument text(code);
			GlobalScope scope;
			debug::SnexLanguageManager manager(code, scope);
			manager.diagnosticTree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			mcl::TokenCollection tokens(mcl::LanguageIds::SNEX);
			manager.addTokenProviders(&tokens);

			auto input = text.createAutocompleteData({ 0, source.length() });
			expectEquals(input.tokenBefore, String("e."));
			auto suggestions = tokens.getTokens(manager.diagnosticTree->closeLocation, input.tokenBefore);
			bool found = false;
			for (auto token : suggestions)
				if (token->tokenContent == "getNoteNumber" && token->matches(input.input, input.tokenBefore, 0))
				{
					found = token->getCodeToInsert(input.input) == "getNoteNumber()";
					break;
				}
			expect(found);
		}

		if (shouldRunTest("Method insertion preserves arguments and selection ranges"))
		{
			/** Setup: HiseEvent exposes a method with a named parameter.
			 *  Scenario: Complete e.setN using the contextual token provider.
			 *  Expected: The selectable argument uses the documented name and inferred type.
			 */
			String source = "void process(HiseEvent& e) { e.setN";
			CodeDocument code;
			code.replaceAllContent(source);
			GlobalScope scope;
			debug::SnexLanguageManager manager(code, scope);
			manager.diagnosticTree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			mcl::TokenCollection tokens(mcl::LanguageIds::SNEX);
			manager.addTokenProviders(&tokens);

			auto suggestions = tokens.getTokens(manager.diagnosticTree->closeLocation, "e.");
			bool found = false;
			for (auto token : suggestions)
			{
				if (token->tokenContent != "setNoteNumber")
					continue;

				found = true;
				auto insertion = token->getCodeToInsert("setN");
				expect(insertion.startsWith("setNoteNumber(") && insertion.contains("int"));
				auto ranges = token->getSelectionRangeAfterInsert("setN");
				expect(!ranges.isEmpty());
				if (!ranges.isEmpty())
					expectEquals(insertion.substring(ranges[0].getStart(), ranges[0].getEnd()), String("int noteNumber"));
				expect(token->c == debug::FourColourScheme::getColour(debug::FourColourScheme::Method));
				break;
			}
			expect(found);
		}

		if (shouldRunTest("Source-defined method arguments remain selectable"))
		{
			/** Setup: A struct declares a static method with two parameters.
			 *  Scenario: Complete Other::set from another struct.
			 *  Expected: The insertion retains both tabbable argument selections.
			 */
			String source = "struct Other { static int setValue(int value, float scale) { return value; } }; "
				"struct X { int method() { return Other::set";
			CodeDocument code;
			code.replaceAllContent(source);
			GlobalScope scope;
			debug::SnexLanguageManager manager(code, scope);
			manager.diagnosticTree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			mcl::TokenCollection tokens(mcl::LanguageIds::SNEX);
			manager.addTokenProviders(&tokens);
			auto suggestions = tokens.getTokens(manager.diagnosticTree->closeLocation, "Other::");
			bool found = false;
			for (auto token : suggestions)
			{
				if (token->tokenContent != "setValue")
					continue;

				found = true;
				auto insertion = token->getCodeToInsert("set");
				expect(insertion.contains("int value") && insertion.contains("float scale"));
				expectEquals(token->getSelectionRangeAfterInsert("set").size(), 2);
				break;
			}
			expect(found);
		}

		if (shouldRunTest("Editor extracts qualified static receiver"))
		{
			/** Setup: A source-defined static field is visible through Other::.
			 *  Scenario: Extract the popup's receiver before the partial name.
			 *  Expected: The contextual provider offers the matching static member.
			 */
			String source = "struct Other { static const int value = 90; }; "
				"struct X { int method() { return Other::va";
			CodeDocument code;
			code.replaceAllContent(source);
			mcl::TextDocument text(code);
			GlobalScope scope;
			debug::SnexLanguageManager manager(code, scope);
			manager.diagnosticTree = Diagnostics::buildDiagnosticTree({ source, base, 2 });
			mcl::TokenCollection tokens(mcl::LanguageIds::SNEX);
			manager.addTokenProviders(&tokens);

			auto input = text.createAutocompleteData({ 0, source.length() });
			expectEquals(input.tokenBefore, String("Other::"));
			auto suggestions = tokens.getTokens(manager.diagnosticTree->closeLocation, input.tokenBefore);
			bool found = false;
			for (auto token : suggestions)
			{
				if (token->tokenContent != "value" || !token->matches(input.input, input.tokenBefore, 0))
					continue;

				found = true;
				expectEquals(token->getCodeToInsert(input.input), String("value"));
				expect(token->c != debug::FourColourScheme::getColour(debug::FourColourScheme::Method));
				break;
			}
			expect(found);
		}

		if (shouldRunTest("Malformed declaration does not erase earlier definitions"))
		{
			/** Setup: A valid typed local precedes an incomplete template type.
			 *  Scenario: Run the definition scan on an unsaved editor snapshot.
			 *  Expected: The valid declaration remains available.
			 */
			auto tree = Diagnostics::buildDiagnosticTree({ "void process() { int value = 1; ProcessData<", base, 2 });
			expect(tree->getSubTreeWithId("value", true) != nullptr);
		}
	}
};



} // namespace jit
} // namespace snex
