/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex
{
namespace mir_runtime
{
using namespace juce;
using namespace hise;

/** Offline execution checks only. This is not an artifact/catalog admission path. */
class IndexCatalogParityTests : public jit::FilterableUnitTest
{
public:
	IndexCatalogParityTests() : FilterableUnitTest("index_catalog_parity", "snex_index") {}

	void runTest() override
	{
		/** Setup: The complete offline catalog, independently sampled with Inlining enabled.
		 *  Scenario: Instantiate every template at baseline, combined-probe and tiny bounds.
		 *  Expected: Exact addresses or bitwise scalar results match the native index classes.
		 */
		if (!hasTestFilter())
			shouldRunTest("All 78 catalog configurations execute against native references");
		instantiations = comparisons = extractedCases = extractedComparisons = 0;
		auto executable = File::getSpecialLocation(File::currentExecutableFile);
		auto root = File(executable.getFullPathName().upToFirstOccurrenceOf("snex_playground", true, true));
		directory = root.getChildFile("index_samples/generated");
		auto catalog = JSON::parse(directory.getChildFile("catalog.json"));
		auto entries = catalog.getProperty("entries", {}).getDynamicObject();

		if (entries == nullptr)
		{
			if (!hasTestFilter())
				expect(false, "Generate the full index catalog first");
			return;
		}
		if (!hasTestFilter())
			expectEquals(entries->getProperties().size(), 126);
		std::unique_ptr<jit::GlobalScope> scope;
		std::unique_ptr<jit::Compiler> compiler;
		int executed = 0;

		for (const auto& property : entries->getProperties())
		{
			const auto& entry = property.value;
			if ((bool)entry["aggregate_interpolation"])
				continue;
			if (!shouldRunTest(property.name.toString()))
				continue;
			if (!scope)
			{
				scope = std::make_unique<jit::GlobalScope>();
				compiler = std::make_unique<jit::Compiler>(*scope);
				Types::SnexObjectDatabase::registerObjects(*compiler, 2, {});
				imports = compiler->getFunctionMap();
			}
			auto text = directory.getChildFile(entry["template"].toString()).loadFileAsString();
			// Source/template hashes are checked independently by test_index_samples.py.
			expect(text.isNotEmpty(), "Sampled template must exist");
			prepareExtraction(property.name.toString());
			if (entry["policy"].toString() == "wrapped")
				runPolicy<true>(entry, text, *scope);
			else
				runPolicy<false>(entry, text, *scope);
			++executed;
		}

		if (!hasTestFilter())
		{
			expectEquals(executed, 78);
			expectEquals(instantiations, 672);
			expectEquals(comparisons, 1401408);
			expectEquals(extractedCases, 78);
			expectEquals(extractedComparisons, 162828);
		}
		logMessage("Executed " + String(executed) + " configurations, " + String(instantiations) +
		           " instantiations and " + String(comparisons) + " comparisons");
	}

private:
	void prepareExtraction(const String& key)
	{
		extractedMir.clear();
		extractedFunctionLabel.clear();
		jit::GlobalScope scope;

		scope.clearOptimizations();
		scope.addOptimization(jit::OptimizationIds::Inlining);
		jit::Compiler compiler(scope);

		compiler.setUseInterpreter(false);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		auto source = directory.getChildFile("sources/" + key + ".snex").loadFileAsString();
		auto object = compiler.compileJitObject(source);

		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (compiler.getCompileResult().failed())
			return;
		auto input = mir::MirCompiler::createLoweringInput(
		    compiler.getAST(), compiler.getNamespaceHandler().createDataLayouts(), compiler.getFunctionMap());
		mir::LoweringInput prepared;
		auto result = mir::extractCompilerIndexHelpers(compiler, input, prepared);

		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		for (const auto& entry : prepared.getRootFunctions())
			if (entry.second.id == NamespacedIdentifier("sample"))
				extractedFunctionLabel = entry.first.upToLastOccurrenceOf("_", false, false);
		expectEquals(prepared.indexHelpers.size(), 1);
		if (prepared.indexHelpers.size() != 1)
			return;
		expectEquals(prepared.indexHelpers[0].getCatalogKey(), key);
		mir::MirBuilder builder(prepared);
		result = builder.parse();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
			extractedMir = builder.getMirText();
		// Staging round-trip only: decoded input is still untrusted and not production admission.
		MemoryBlock bytes;
		result = PortableAst::encodeLoweringInput(prepared, bytes);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		mir::LoweringInput decoded;
		result = PortableAst::decodeLoweringInput(bytes, decoded);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		expectEquals(decoded.indexHelpers.size(), 1);
		expect(decoded.indexHelpers[0] == prepared.indexHelpers[0]);
		mir::MirBuilder reconstructed(decoded);
		result = reconstructed.parse();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
			expectEquals(reconstructed.getMirText(), extractedMir);
	}

	template <bool Wrapped> void runPolicy(const var& entry, const String& text, jit::GlobalScope& scope)
	{
		if (entry["bounds"].toString() == "static")
		{
			runPrecision<Wrapped, 151, 13>(entry, text, scope, 197);
			runPrecision<Wrapped, 173, 23>(entry, text, scope, 239);
			runPrecision<Wrapped, 1, 13>(entry, text, scope, 1);
			runPrecision<Wrapped, 2, 23>(entry, text, scope, 2);
		}
		else
		{
			runPrecision<Wrapped, 0, 13>(entry, text, scope, 197);
			runPrecision<Wrapped, 0, 23>(entry, text, scope, 239);
			runPrecision<Wrapped, 0, 13>(entry, text, scope, 1);
			runPrecision<Wrapped, 0, 23>(entry, text, scope, 2);
		}
	}

	template <bool Wrapped, int Bound, int Width>
	void runPrecision(const var& entry, const String& text, jit::GlobalScope& scope, int capacity)
	{
		using Base = std::conditional_t<Wrapped, index::wrapped<Bound, false>, index::clamped<Bound, false>>;
		if (entry["element_scalar"].toString() == "float")
			runShape<float, Base, Width>(entry, text, scope, capacity);
		else
			runShape<double, Base, Width>(entry, text, scope, capacity);
	}

	template <typename Scalar, typename Base, int Width>
	void runShape(const var& entry, const String& text, jit::GlobalScope& scope, int capacity)
	{
		using Frame = Types::span<Scalar, Width>;
		using Unscaled = index::unscaled<Scalar, Base>;
		using Normalised = index::normalised<Scalar, Base>;
		auto shape = entry["shape"].toString();
		if (shape == "integer")
			runReferences<Base, Frame>(entry, text, scope, capacity);
		else if (shape.startsWith("lerp_normalised"))
			runHelper<index::lerp<Normalised>, Scalar>(entry, text, scope, capacity);
		else if (shape.startsWith("lerp_unscaled"))
			runHelper<index::lerp<Unscaled>, Scalar>(entry, text, scope, capacity);
		else if (shape.startsWith("hermite_normalised"))
			runHelper<index::hermite<Normalised>, Scalar>(entry, text, scope, capacity);
		else if (shape.startsWith("hermite_unscaled"))
			runHelper<index::hermite<Unscaled>, Scalar>(entry, text, scope, capacity);
		else if (shape.startsWith("normalised"))
			runReferences<Normalised, Frame>(entry, text, scope, capacity);
		else
			runReferences<Unscaled, Frame>(entry, text, scope, capacity);
	}

	template <typename Index, typename Frame>
	void runReferences(const var& entry, const String& text, jit::GlobalScope& scope, int capacity)
	{
		runHelper<Index, Frame>(entry, text, scope, capacity);
		// Address-returning helpers must also work with scalar strides and independent element precision.
		runHelper<Index, int>(entry, text, scope, capacity);
		runHelper<Index, float>(entry, text, scope, capacity);
		runHelper<Index, double>(entry, text, scope, capacity);
	}

	template <typename Index, typename Element>
	void runHelper(const var& entry, String text, jit::GlobalScope& scope, int capacity)
	{
		using Input = typename Index::Type;
		const int bound = Index::LogicType::getUpperLimit();
		text = text.replace("%ELEMENT_SIZE%", String(sizeof(Element)))
		           .replace("%INDEX_LIMIT%", String(bound))
		           .replace("%OBJECT_LIMIT%", String(capacity));
		expect(!text.containsChar('%'), "All numeric markers substituted");
		using Request = mir::IndexHelperRequest;
		Request request;
		request.policy = entry["policy"].toString() == "wrapped" ? Request::Policy::Wrapped : Request::Policy::Clamped;
		request.object = entry["object"].toString() == "dyn" ? Request::Object::Dyn : Request::Object::Span;
		const auto shape = entry["shape"].toString();
		if (shape == "integer")
			request.shape = Request::Shape::Integer;
		else if (shape.startsWith("lerp_unscaled"))
			request.shape = Request::Shape::LerpUnscaled;
		else if (shape.startsWith("lerp_normalised"))
			request.shape = Request::Shape::LerpNormalised;
		else if (shape.startsWith("hermite_unscaled"))
			request.shape = Request::Shape::HermiteUnscaled;
		else if (shape.startsWith("hermite_normalised"))
			request.shape = Request::Shape::HermiteNormalised;
		else if (shape.startsWith("unscaled"))
			request.shape = Request::Shape::Unscaled;
		else
			request.shape = Request::Shape::Normalised;
		request.indexScalar = getScalarId<Input>();
		request.elementScalar = Index::isInterpolator() ? getScalarId<Element>() : Types::ID::Void;
		request.elementSize = (int)sizeof(Element);
		request.indexLimit = bound;
		request.objectLimit = request.object == Request::Object::Span && bound == 0 ? capacity : 0;
		mir::IndexHelperUse use;
		use.policy = request.policy;
		use.shape = request.shape;
		use.indexLimit = bound;
		use.object = request.object;
		use.indexScalar = getScalarId<Input>();
		use.elementScalar = getScalarId<Element>();
		use.elementSize = (int)sizeof(Element);
		use.spanCapacity = request.object == Request::Object::Span ? capacity : 0;
		use.indexStorageSize = (int)sizeof(Input);
		auto policy = mir::validateIndexHelperUse(request, use);

		expect(policy.wasOk(), policy.getErrorMessage());
		if (policy.failed())
			return;
		mir::IndexHelperCode code;
		auto status = mir::instantiateIndexHelper(request, (unsigned int)instantiations, code);

		expect(status.wasOk(), status.getErrorMessage());
		if (status.failed())
			return;
		String module("main: module\n");
		for (const auto& import : code.imports)
			module << "import " << import << "\n";
		module << code.fragment << "export " << code.label << "\nendmodule\n";
		mir::MirCompiler compiler(scope);

		compiler.setLibraryFunctions(imports);
		jit::JitObject object(compiler.compileMirCode(module));

		expect(compiler.getLastError().wasOk(), compiler.getLastError().getErrorMessage());
		if (compiler.getLastError().failed())
			return;
		auto function = object[code.label.upToLastOccurrenceOf("_", false, false)].function;

		expect(function != nullptr);
		if (function == nullptr)
			return;
		++instantiations;
		std::unique_ptr<mir::MirCompiler> extractedCompiler;
		jit::JitObject extractedObject;
		void* extractedFunction = nullptr;

		if (extractedMir.isNotEmpty())
		{
			extractedCompiler = std::make_unique<mir::MirCompiler>(scope);
			extractedCompiler->setLibraryFunctions(imports);
			extractedObject = extractedCompiler->compileMirCode(extractedMir);
			expect(extractedCompiler->getLastError().wasOk(), extractedCompiler->getLastError().getErrorMessage());
			if (extractedCompiler->getLastError().wasOk())
				extractedFunction = extractedObject[extractedFunctionLabel].function;
			expect(extractedFunction != nullptr);
			if (extractedFunction != nullptr)
				++extractedCases;
			extractedMir.clear(); // The first instantiation is the source harness's exact layout/bounds.
		}

		std::vector<Element> storage((size_t)capacity);

		for (int i = 0; i < capacity; ++i)
		{
			if constexpr (std::is_arithmetic<Element>::value)
				storage[(size_t)i] = Element((i * 17) % 43) * Element(0.125) - Element(2);
			else
				for (int j = 0; j < storage[(size_t)i].size(); ++j)
					storage[(size_t)i][j] = typename Element::DataType(i + j);
		}

		Types::dyn<Element> view(storage.data(), (size_t)capacity);
		void* buffer =
		    entry["object"].toString() == "dyn" ? static_cast<void*>(&view) : static_cast<void*>(storage.data());
		Index native;
		int mismatches = 0;
		auto compare = [&](Input input)
		{
			native = input;
			bool equal;
			if constexpr (Index::isInterpolator())
			{
				using Function = Element (*)(void*, void*);
				auto actual = reinterpret_cast<Function>(function)(buffer, &input);
				auto expected = native.getFrom(view);
				equal = std::memcmp(&actual, &expected, sizeof(Element)) == 0;

				if (extractedFunction != nullptr)
				{
					auto extracted = reinterpret_cast<Function>(extractedFunction)(buffer, &input);
					equal = equal && std::memcmp(&extracted, &expected, sizeof(Element)) == 0;
				}

				if (!equal && mismatches < 2)
					logMessage("value input=" + String((double)input) + " actual=" + String((double)actual, 16) +
					           " expected=" + String((double)expected, 16));
			}
			else
			{
				using Function = Element* (*)(void*, void*);
				auto actual = reinterpret_cast<Function>(function)(buffer, &input);
				equal = actual == &native.getFrom(view);
				if (extractedFunction != nullptr)
					equal = equal && reinterpret_cast<Function>(extractedFunction)(buffer, &input) == actual;
			}
			if (!equal)
				++mismatches;
			++comparisons;
			if (extractedFunction != nullptr)
				++extractedComparisons;
		};
		for (int i = -1024; i <= 1024; ++i)
			compare(std::is_integral<Input>::value ? Input(i) : Input(i) / Input(128));
		const int limit = bound == 0 ? capacity : bound;

		for (int edge : {-2 * limit, -limit, -1, 0, 1, limit - 1, limit, 2 * limit})
		{
			compare(Input(edge));
			if constexpr (std::is_floating_point<Input>::value)
			{
				compare(Input(edge) + Input(0.25));
				compare(Input(edge) - Input(0.25));
				compare(std::nextafter(Input(edge), Input(-1000000)));
				compare(std::nextafter(Input(edge), Input(1000000)));
			}
		}

		compare(Input(-0.0));
		expectEquals(mismatches, 0,
		             "capacity=" + String(capacity) + " bound=" + String(bound) + " stride=" + String(sizeof(Element)));
	}

	template <typename T> static constexpr Types::ID getScalarId()
	{
		if constexpr (std::is_same<T, int>::value)
			return Types::ID::Integer;
		else if constexpr (std::is_same<T, float>::value)
			return Types::ID::Float;
		else if constexpr (std::is_same<T, double>::value)
			return Types::ID::Double;
		else
			return Types::ID::Void;
	}

	String extractedMir, extractedFunctionLabel;
	File directory;
	Array<StaticFunctionPointer> imports;
	int instantiations = 0, comparisons = 0, extractedCases = 0, extractedComparisons = 0;
};

} // namespace mir_runtime
} // namespace snex
