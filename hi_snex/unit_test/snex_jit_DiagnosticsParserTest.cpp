namespace snex {
namespace jit {

class DiagnosticsParserTest : public UnitTest
{
public:
	DiagnosticsParserTest() : UnitTest("SNEX diagnostic definition scan", "snex") {}

	void runTest() override
	{
		hise::UriLocation base;
		base.processorId = "diagnostics-test";
		base.uri = "test.snex";

		beginTest("Typed parameters and locals survive incomplete source");
		{
			/** Setup: A function with a typed parameter and a typed local.
			 *  Scenario: The next statement ends at an incomplete member expression.
			 *  Expected: Both definitions retain their types without compiling.
			 */
			auto tree = buildDiagnosticTree("void process(HiseEvent& e) { int value = 1; e.", base, 2);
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

		beginTest("Tree owns templated complex types after the parser goes away");
		{
			/** Setup: Parse a declaration of a built-in templated complex type.
			 *  Scenario: Inspect its node after buildDiagnosticTree returns.
			 *  Expected: The tree's typeInfo property owns the complex type.
			 */
			auto tree = buildDiagnosticTree("void process(ProcessData<2>& data) {}", base, 2);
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

		beginTest("Built-in complex types expose registered functions");
		{
			/** Setup: An uncompiled function has a typed HiseEvent parameter.
			 *  Scenario: Resolve e.getN against its location tree.
			 *  Expected: HiseEvent's registered method is offered without compiling.
			 */
			String source = "void process(HiseEvent& e) { e.getN";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto symbols = resolveDiagnosticSymbols(tree, tree->closeLocation, "e.getN");
			bool found = false;
			for (const auto& symbol : symbols)
				found |= symbol.name == "getNoteNumber" && symbol.isFunction;
			expect(found);
		}

		beginTest("External data, read lock, and modulation types are registered");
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
				auto tree = buildDiagnosticTree(c.source, base, 2);
				bool found = false;
				for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, c.expression))
					found |= symbol.name == c.expected;
				expect(found, c.expected);
			}
		}

		beginTest("Template headers do not hide class method locals");
		{
			/** Setup: A templated struct contains a method with a built-in local.
			 *  Scenario: Resolve the local's member without instantiating the template.
			 *  Expected: The struct and method scopes and the local remain visible.
			 */
			String source = "template <int NV> struct Something { void dudel() { "
				"PrepareSpecs ps; ps.sam";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto st = tree->getSubTreeWithId("Something", true);
			expect(st != nullptr);
			if (st != nullptr)
				expect(st->category == Identifier("struct"));
			expect(tree->getSubTreeWithId("ps", true) != nullptr);
			bool found = false;
			for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, "ps.sam"))
				found |= symbol.name == "sampleRate";
			expect(found);
		}

		beginTest("Template function headers do not hide local declarations");
		{
			/** Setup: A template method omits a return type while being edited.
			 *  Scenario: Resolve a built-in local in its incomplete body.
			 *  Expected: The local is visible without template substitution.
			 */
			String source = "template <typename T> someMethod() { sfloat data; data.set";
			auto tree = buildDiagnosticTree(source, base, 2);
			expect(tree->getSubTreeWithId("data", true) != nullptr);
			bool found = false;
			for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, "data.set"))
				found |= symbol.name == "set";
			expect(found);
		}

		beginTest("Unknown template types do not erase later locals");
		{
			/** Setup: A method uses an unresolved template type in its signature.
			 *  Scenario: Scan an incomplete method body with a known local.
			 *  Expected: The known local still resolves without template substitution.
			 */
			String source = "template <typename T> struct Holder { T process(T value) { "
				"sfloat data; data.set";
			auto tree = buildDiagnosticTree(source, base, 2);
			expect(tree->getSubTreeWithId("data", true) != nullptr);
			bool found = false;
			for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, "data.set"))
				found |= symbol.name == "set";
			expect(found);
		}

		beginTest("Standalone type provider includes registered external types");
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

		beginTest("Templated built-in receivers expose registered methods");
		{
			/** Setup: A ProcessData<2> parameter in incomplete source.
			 *  Scenario: Resolve data.toFrame without compiling.
			 *  Expected: The registered toFrameData method is offered.
			 */
			String source = "void process(ProcessData<2>& data) { data.toFrame";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto symbols = resolveDiagnosticSymbols(tree, tree->closeLocation, "data.toFrame");
			bool found = false;
			for (const auto& symbol : symbols)
				found |= symbol.name == "toFrameData" && symbol.isFunction;
			expect(found);
		}

		beginTest("Index templates complete after their namespace qualifier");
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

		beginTest("Private members remain in the tree but not in completions");
		{
			/** Setup: A struct declares both public and private fields.
			 *  Scenario: Query an Obj instance and inspect the definition tree.
			 *  Expected: The private field is indexed but not suggested.
			 */
			String source = "struct Obj { public: int something = 90; private: double hidden = 1.0; "
				"int secret() { return 1; } }; void f(Obj obj) { obj.";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto hidden = tree->getSubTreeWithId("hidden", true);
			expect(hidden != nullptr);
			if (hidden != nullptr)
				expectEquals((int)hidden->data->getProperty("visibility"),
				(int)NamespaceHandler::Visibility::Private);
			bool foundPublic = false;
			bool foundPrivate = false;
			for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, "obj."))
			{
				foundPublic |= symbol.name == "something";
				foundPrivate |= symbol.name == "hidden" || symbol.name == "secret";
			}
			expect(foundPublic && !foundPrivate);
		}

		beginTest("Existing external private fields remain hidden");
		{
			/** Setup: DataReadLock and ExternalData have private implementation fields.
			 *  Scenario: Request all members of typed parameters.
			 *  Expected: Public members remain, private fields are omitted.
			 */
			auto tree = buildDiagnosticTree("void f(DataReadLock lock, ExternalData data) { lock.", base, 2);
			bool isLocked = false;
			bool internalLock = false;
			for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, "lock."))
			{
				isLocked |= symbol.name == "isLocked";
				internalLock |= symbol.name == "holdsLock" || symbol.name == "complexDataPtr";
			}
			expect(isLocked && !internalLock);
			expect(resolveDiagnosticSymbols(tree, tree->closeLocation, "data.isXYZAudioData").isEmpty());
		}

		beginTest("ProcessData raw pointer is private in the type registry");
		{
			/** Setup: ProcessData<2> has public metadata and an internal data pointer.
			 *  Scenario: Resolve members on a typed parameter.
			 *  Expected: numSamples is visible; data is private in the registry and hidden.
			 */
			auto tree = buildDiagnosticTree("void f(ProcessData<2>& pd) { pd.", base, 2);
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
			for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, "pd."))
			{
				samples |= symbol.name == "numSamples";
				rawData |= symbol.name == "data";
			}
			expect(samples && !rawData);
		}

		beginTest("Class members are private until a public section");
		{
			/** Setup: A class has a default-private field and a public field.
			 *  Scenario: Complete a typed instance from another function.
			 *  Expected: Both fields are indexed; only the public one is offered.
			 */
			String source = "class Obj { int hidden; public: int shown; }; "
				"void f(Obj obj) { obj.";
			auto tree = buildDiagnosticTree(source, base, 2);
			expect(tree->getSubTreeWithId("hidden", true) != nullptr);
			bool shown = false;
			bool hidden = false;
			for (const auto& symbol : resolveDiagnosticSymbols(tree, tree->closeLocation, "obj."))
			{
				shown |= symbol.name == "shown";
				hidden |= symbol.name == "hidden";
			}
			expect(shown && !hidden);
		}

		beginTest("Qualified lookup finds only static struct members");
		{
			/** Setup: Two structs with static and instance fields.
			 *  Scenario: Complete Other::va from within X::method.
			 *  Expected: Only Other's matching static field is visible.
			 */
			String source = "struct Other { static const int value = 90; int variable; "
				"static int getValue() { return value; } }; "
				"struct X { int method() { return Other::va";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto cursor = tree->closeLocation;
			auto values = resolveDiagnosticSymbols(tree, cursor, "Other::va");
			expectEquals(values.size(), 1);
			if (!values.isEmpty())
			{
				expectEquals(values[0].node->id.toString(), String("value"));
				expect(values[0].type.getType() == Types::ID::Integer);
			}
			expect(resolveDiagnosticSymbols(tree, cursor, "Other::var").isEmpty());
			expectEquals(resolveDiagnosticSymbols(tree, cursor, "Other::get").size(), 1);
		}

		beginTest("Nested namespace qualification and explicit root");
		{
			/** Setup: A namespace with a struct and an ordinary namespace variable.
			 *  Scenario: Resolve relative and root-qualified expressions from a method.
			 *  Expected: Each qualifier walks its own scope, not unrelated subtrees.
			 */
			String source = "namespace N { int setting = 1; "
				"struct Other { static const int value = 90; int instance; }; "
				"struct X { int method() { return Other::va";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto cursor = tree->closeLocation;
			expectEquals(resolveDiagnosticSymbols(tree, cursor, "Other::va").size(), 1);
			expectEquals(resolveDiagnosticSymbols(tree, cursor, "N::Other::va").size(), 1);
			expectEquals(resolveDiagnosticSymbols(tree, cursor, "::N::Other::va").size(), 1);
			expect(resolveDiagnosticSymbols(tree, cursor, "::Other::va").isEmpty());
			expectEquals(resolveDiagnosticSymbols(tree, cursor, "N::set").size(), 1);
		}

		beginTest("Relative and root-qualified types with the same name");
		{
			/** Setup: A root struct and a namespaced struct share an identifier.
			 *  Scenario: Complete Other:: and ::Other:: within the namespace.
			 *  Expected: Each expression selects only the correct struct.
			 */
			String source = "struct Other { static const int rootValue = 1; }; "
				"namespace N { struct Other { static const int nestedValue = 2; }; "
				"struct X { int method() { return Other::";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto cursor = tree->closeLocation;
			auto relative = resolveDiagnosticSymbols(tree, cursor, "Other::");
			auto absolute = resolveDiagnosticSymbols(tree, cursor, "::Other::");
			expectEquals(relative.size(), 1);
			expectEquals(absolute.size(), 1);
			if (!relative.isEmpty())
				expectEquals(relative[0].node->id.toString(), String("nestedValue"));
			if (!absolute.isEmpty())
				expectEquals(absolute[0].node->id.toString(), String("rootValue"));
		}

		beginTest("Instance lookup and nearest enclosing struct");
		{
			/** Setup: A nested struct method with an outer field and a typed argument.
			 *  Scenario: Resolve an instance field and unqualified names.
			 *  Expected: Outer fields are not implicit members of Inner.
			 */
			String source = "struct Outer { int outerValue; "
				"struct Inner { int innerValue; int method(Inner other) { other.innerValue; innerV";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto cursor = tree->closeLocation;
			expectEquals(resolveDiagnosticSymbols(tree, cursor, "other.innerV").size(), 1);
			expectEquals(resolveDiagnosticSymbols(tree, cursor, "innerV").size(), 1);
			expect(resolveDiagnosticSymbols(tree, cursor, "outerV").isEmpty());
		}

		beginTest("Local shadowing and declaration order");
		{
			/** Setup: An inner block shadows a typed local; a third local follows.
			 *  Scenario: Resolve names at the inner use and the later outer use.
			 *  Expected: Nearest preceding declarations win, future locals stay hidden.
			 */
			String source = "void f() { int value; { float value; value; } value; int future; }";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto inner = tree->closeLocation;
			inner.charIndex = source.indexOf("value; }") + 2;
			auto innerValue = resolveDiagnosticSymbols(tree, inner, "value");
			expectEquals(innerValue.size(), 1);
			if (!innerValue.isEmpty())
				expect(innerValue[0].type.getType() == Types::ID::Float);

			auto outer = tree->closeLocation;
			outer.charIndex = source.indexOf("} value;") + 4;
			auto outerValue = resolveDiagnosticSymbols(tree, outer, "value");
			expectEquals(outerValue.size(), 1);
			if (!outerValue.isEmpty())
				expect(outerValue[0].type.getType() == Types::ID::Integer);
			expect(resolveDiagnosticSymbols(tree, outer, "future").isEmpty());
		}

		beginTest("Resolver rejects a tree from another source");
		{
			/** Setup: A completed diagnostic tree belongs to one source URI.
			 *  Scenario: Query it from an editor showing a different file.
			 *  Expected: No symbols from the previous source are returned.
			 */
			auto tree = buildDiagnosticTree("int previous;", base, 2);
			auto cursor = tree->closeLocation;
			cursor.uri = "other.snex";
			expect(resolveDiagnosticSymbols(tree, cursor, "previous").isEmpty());
		}

		beginTest("Auto initializer is recorded without inferring a type");
		{
			/** Setup: An auto local is initialized by a built-in member call.
			 *  Scenario: Scan the definition before AutoPass is implemented.
			 *  Expected: The initializer span is retained, but no type is guessed.
			 */
			String source = "void process(ProcessData<2>& data) { auto fd = data.toFrameData(); }";
			auto tree = buildDiagnosticTree(source, base, 2);
			auto fd = tree->getSubTreeWithId("fd", true);
			expect(fd != nullptr);
			if (fd != nullptr)
			{
				auto start = (int)fd->data->getProperty("initializerStart");
				auto end = (int)fd->data->getProperty("initializerEnd");
				expectEquals(source.substring(start, end), String("data.toFrameData()"));
				expect(!fd->data->hasProperty("typeInfo"));
			}
		}

		beginTest("Document words cannot replace member completions");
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

		beginTest("Math min, max, and map retain parameter selections");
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

		beginTest("Editor extracts receiver and inserts typed completion");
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
			manager.diagnosticTree = buildDiagnosticTree(source, base, 2);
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

		beginTest("Method insertion preserves arguments and selection ranges");
		{
			/** Setup: HiseEvent exposes a method with a named parameter.
			 *  Scenario: Complete e.setN using the contextual token provider.
			 *  Expected: The inserted signature retains a selectable generated Param argument.
			 */
			String source = "void process(HiseEvent& e) { e.setN";
			CodeDocument code;
			code.replaceAllContent(source);
			GlobalScope scope;
			debug::SnexLanguageManager manager(code, scope);
			manager.diagnosticTree = buildDiagnosticTree(source, base, 2);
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
					expect(insertion.substring(ranges[0].getStart(), ranges[0].getEnd()).contains("Param"));
				expect(token->c == debug::FourColourScheme::getColour(debug::FourColourScheme::Method));
				break;
			}
			expect(found);
		}

		beginTest("Source-defined method arguments remain selectable");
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
			manager.diagnosticTree = buildDiagnosticTree(source, base, 2);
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

		beginTest("Editor extracts qualified static receiver");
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
			manager.diagnosticTree = buildDiagnosticTree(source, base, 2);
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

		beginTest("Malformed declaration does not erase earlier definitions");
		{
			/** Setup: A valid typed local precedes an incomplete template type.
			 *  Scenario: Run the definition scan on an unsaved editor snapshot.
			 *  Expected: The valid declaration remains available.
			 */
			auto tree = buildDiagnosticTree("void process() { int value = 1; ProcessData<", base, 2);
			expect(tree->getSubTreeWithId("value", true) != nullptr);
		}
	}
};

static DiagnosticsParserTest diagnosticsParserTest;

} // namespace jit
} // namespace snex
