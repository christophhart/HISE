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
