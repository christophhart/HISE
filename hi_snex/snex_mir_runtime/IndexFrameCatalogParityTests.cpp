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

class IndexFrameCatalogParityTests : public jit::FilterableUnitTest
{
public:
	IndexFrameCatalogParityTests() : FilterableUnitTest("index_frame_catalog_parity", "snex_index") {}

	void runTest() override
	{
		/** Setup: All 48 coalesced frame helpers plus independently compiled native getFrom harnesses.
		 *  Scenario: Vary lanes, padding, bounds, precision and coordinates; round-trip and load opaque requests.
		 *  Expected: Every logical lane matches native C++ bitwise, with intact output guards and no fallback.
		 */
		instantiations = comparisons = 0;
		if (!hasTestFilter())
			shouldRunTest("Frame catalog contains 48 configurations");
		auto executable = File::getSpecialLocation(File::currentExecutableFile);
		auto root = File(executable.getFullPathName().upToFirstOccurrenceOf("snex_playground", true, true));
		directory = root.getChildFile("index_samples/generated");
		auto catalog = JSON::parse(directory.getChildFile("catalog.json"));
		auto* entries = catalog.getProperty("entries", {}).getDynamicObject();

		if (entries == nullptr)
		{
			if (!hasTestFilter())
				expect(false, "Generate the full index catalog first");
			return;
		}
		int cases = 0;

		for (const auto& property : entries->getProperties())
		{
			const auto& entry = property.value;
			if (!(bool)entry["aggregate_interpolation"])
				continue;
			if (!shouldRunTest(property.name.toString()))
				continue;
			jit::GlobalScope scope;

			scope.addOptimization(jit::OptimizationIds::Inlining);
			jit::Compiler compiler(scope);

			compiler.setUseInterpreter(false);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			auto source =
			    directory.getChildFile("sources/" + property.name.toString() + "_reference.snex").loadFileAsString();
			auto ordinary = compiler.compileJitObject(source);

			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (compiler.getCompileResult().failed())
				continue;
			MemoryBlock artifact;
			auto result = PortableMirExporter::write(compiler, ordinary, source, scope.getOptimizationPassList(), {}, 2,
			                                         artifact);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				continue;
			// Lane counts belong to local lowering, not the source artifact (3 and 4 can share a stride).
			auto original = mir::MirCompiler::createLoweringInput(
			    compiler.getAST(), compiler.getNamespaceHandler().createDataLayouts(), compiler.getFunctionMap());
			mir::LoweringInput input;
			result = mir::extractCompilerIndexHelpers(compiler, original, input);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				continue;
			expectEquals(input.indexHelpers.size(), 1);
			if (input.indexHelpers.size() != 1)
				continue;
			expectEquals(input.indexHelpers[0].frameElements, 13);
			expectEquals(input.indexHelpers[0].getCatalogKey(), property.name.toString());
			PortableMirRuntime runtime;
			result = runtime.load(artifact, 2);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				continue;
			auto portable = runtime.findFunction("sample");
			auto reference = ordinary["sample"].function;

			expect(portable != nullptr && reference != nullptr);
			imports = compiler.getFunctionMap();
			if (entry["policy"].toString() == "wrapped")
				runPolicy<true>(entry, scope, portable, reference);
			else
				runPolicy<false>(entry, scope, portable, reference);
			++cases;
		}

		if (!hasTestFilter())
		{
			expectEquals(cases, 48);
			expectEquals(instantiations, 336);
			expectEquals(comparisons, 4519776);
		}
		logMessage("Frame helpers: " + String(instantiations) + " instantiations, " + String(comparisons) +
		           " bitwise lane comparisons");
	}

private:
	template <bool Wrapped> void runPolicy(const var& entry, jit::GlobalScope& scope, void* portable, void* reference)
	{
		if (entry["element_scalar"].toString() == "float")
			runWidths<float, Wrapped>(entry, scope, portable, reference);
		else
			runWidths<double, Wrapped>(entry, scope, portable, reference);
	}

	template <typename Scalar, bool Wrapped>
	void runWidths(const var& entry, jit::GlobalScope& scope, void* portable, void* reference)
	{
		if (entry["bounds"].toString() == "static")
		{
			runShape<Scalar, Wrapped, 151, 13>(entry, scope, 197, portable, reference);
			runShape<Scalar, Wrapped, 173, 3>(entry, scope, 239);
			runShape<Scalar, Wrapped, 173, 4>(entry, scope, 239);
			runShape<Scalar, Wrapped, 173, 17>(entry, scope, 239);
			runShape<Scalar, Wrapped, 173, 23>(entry, scope, 239);
			runShape<Scalar, Wrapped, 1, 1>(entry, scope, 1);
			runShape<Scalar, Wrapped, 2, 2>(entry, scope, 2);
		}
		else
		{
			runShape<Scalar, Wrapped, 0, 13>(entry, scope, 197, portable, reference);
			runShape<Scalar, Wrapped, 0, 3>(entry, scope, 239);
			runShape<Scalar, Wrapped, 0, 4>(entry, scope, 239);
			runShape<Scalar, Wrapped, 0, 17>(entry, scope, 239);
			runShape<Scalar, Wrapped, 0, 23>(entry, scope, 239);
			runShape<Scalar, Wrapped, 0, 1>(entry, scope, 1);
			runShape<Scalar, Wrapped, 0, 2>(entry, scope, 2);
		}
	}

	template <typename Scalar, bool Wrapped, int Bound, int Width>
	void runShape(const var& entry, jit::GlobalScope& scope, int capacity, void* portable = nullptr,
	              void* reference = nullptr)
	{
		using Base = std::conditional_t<Wrapped, index::wrapped<Bound, false>, index::clamped<Bound, false>>;
		using Unscaled = index::unscaled<Scalar, Base>;
		using Normalised = index::normalised<Scalar, Base>;
		auto shape = entry["shape"].toString();
		if (shape.startsWith("lerp_normalised"))
			runHelper<index::lerp<Normalised>, Scalar, Width>(entry, scope, capacity, portable, reference);
		else if (shape.startsWith("lerp_unscaled"))
			runHelper<index::lerp<Unscaled>, Scalar, Width>(entry, scope, capacity, portable, reference);
		else if (shape.startsWith("hermite_normalised"))
			runHelper<index::hermite<Normalised>, Scalar, Width>(entry, scope, capacity, portable, reference);
		else
			runHelper<index::hermite<Unscaled>, Scalar, Width>(entry, scope, capacity, portable, reference);
	}

	template <typename Index, typename Scalar, int Width>
	void runHelper(const var& entry, jit::GlobalScope& scope, int capacity, void* portable, void* reference)
	{
		using Frame = Types::span<Scalar, Width>;
		using Request = mir::IndexHelperRequest;
		using Function = void (*)(void*, void*, void*);
		Request request;
		request.policy = entry["policy"].toString() == "wrapped" ? Request::Policy::Wrapped : Request::Policy::Clamped;
		request.object = entry["object"].toString() == "dyn" ? Request::Object::Dyn : Request::Object::Span;
		auto shape = entry["shape"].toString();
		request.shape = shape.startsWith("lerp_normalised")      ? Request::Shape::LerpNormalised
		                : shape.startsWith("lerp_unscaled")      ? Request::Shape::LerpUnscaled
		                : shape.startsWith("hermite_normalised") ? Request::Shape::HermiteNormalised
		                                                         : Request::Shape::HermiteUnscaled;
		request.indexScalar = request.elementScalar =
		    std::is_same<Scalar, float>::value ? Types::ID::Float : Types::ID::Double;
		request.frameElements = Width;
		request.elementSize = (int)sizeof(Frame);
		request.indexLimit = Index::LogicType::getUpperLimit();
		request.objectLimit = request.object == Request::Object::Span && request.indexLimit == 0 ? capacity : 0;
		mir::IndexHelperCode code;
		auto result = mir::instantiateIndexHelper(request, (unsigned int)instantiations, code);

		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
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
		std::vector<Frame> storage((size_t)capacity);
		for (int i = 0; i < capacity; ++i)
			for (int lane = 0; lane < Width; ++lane)
				storage[(size_t)i][lane] = Scalar((i * 17 + lane * 11) % 43) * Scalar(0.125) - Scalar(2);
		Types::dyn<Frame> view(storage.data(), (size_t)capacity);
		void* buffer = request.object == Request::Object::Dyn ? static_cast<void*>(&view) : storage.data();

		struct Output
		{
			uint64 before = 0x12345678;
			Frame value;
			uint64 after = 0x87654321;
		};

		Index native;
		int mismatches = 0;
		auto compare = [&](Scalar input)
		{
			native = input;
			auto expected = native.getFrom(view);

			for (auto candidate : {function, portable, reference})
			{
				if (candidate == nullptr)
					continue;
				Output output;

				reinterpret_cast<Function>(candidate)(&output.value, buffer, &input);
				bool equal = output.before == 0x12345678 && output.after == 0x87654321;

				for (int lane = 0; lane < Width; ++lane)
				{
					equal = equal && std::memcmp(&output.value[lane], &expected[lane], sizeof(Scalar)) == 0;
					++comparisons;
				}

				if (!equal)
					++mismatches;
			}
		};
		for (int i = -512; i <= 512; ++i)
			compare(Scalar(i) / Scalar(64));
		const int limit = request.indexLimit == 0 ? capacity : request.indexLimit;

		for (int edge : {-2 * limit, -limit, -1, 0, 1, limit - 1, limit, 2 * limit})
		{
			compare(Scalar(edge));
			compare(Scalar(edge) + Scalar(0.25));
			compare(std::nextafter(Scalar(edge), Scalar(-1000000)));
			compare(std::nextafter(Scalar(edge), Scalar(1000000)));
		}

		compare(Scalar(-0.0));
		expectEquals(mismatches, 0, "width=" + String(Width) + " capacity=" + String(capacity));
	}

	File directory;
	Array<StaticFunctionPointer> imports;
	int instantiations = 0, comparisons = 0;
};

} // namespace mir_runtime
} // namespace snex
