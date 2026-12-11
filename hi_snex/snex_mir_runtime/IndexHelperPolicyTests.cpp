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

class IndexHelperPolicyTests : public jit::FilterableUnitTest
{
public:
	IndexHelperPolicyTests() : FilterableUnitTest("index_helper_policy", "snex_index") {}

	void runTest() override
	{
		/** Setup: A valid static span specialization and independently described operands.
		 *  Scenario: Change policy, size, layout, interpolation and bound fields individually.
		 *  Expected: Inconsistent requests/uses reject; failed instantiation preserves output.
		 */
		using Request = mir::IndexHelperRequest;
		Request request;
		request.elementSize = 4;
		request.indexLimit = 151;
		mir::IndexHelperUse use;
		use.elementSize = 4;
		use.indexLimit = 151;
		use.indexStorageSize = 4;
		use.spanCapacity = 197;
		if (shouldRunTest("Request checks do not trust nominal type names or clamp bad bounds"))
		{
		expect(mir::validateIndexHelperUse(request, use).wasOk());
		// Enclosing capacity does not affect static-bound helper identity, but every use must fit.
		auto smaller = use;
		smaller.spanCapacity = 150;
		expect(mir::validateIndexHelperUse(request, smaller).failed());

		for (int variant = 0; variant < 11; ++variant)
		{
			auto bad = request;

			switch (variant)
			{
			case 0:
				bad.checkOnAssign = true;
				break;
			case 1:
				bad.indexLimit = -1;
				break;
			case 2:
				bad.elementSize = 0;
				break;
			case 3:
				bad.objectLimit = 197;
				break;
			case 4:
				bad.object = Request::Object::Dyn;
				break;
			case 5:
				bad.policy = static_cast<Request::Policy>(17);
				break;
			case 6:
				bad.shape = static_cast<Request::Shape>(17);
				break;
			case 7:
				bad.object = static_cast<Request::Object>(17);
				break;
			case 8:
				bad.indexScalar = Types::ID::Pointer;
				break;
			case 9:
				bad.elementScalar = Types::ID::Float;
				break;
			case 10:
				bad.indexLimit = 0;
				break;
			}

			expect(mir::validateIndexHelperUse(bad, use).failed());
			mir::IndexHelperCode sentinel;
			sentinel.label = "preserved";
			sentinel.fragment = "unchanged";
			sentinel.imports.add("retained");
			expect(mir::instantiateIndexHelper(bad, 0, sentinel).failed());
			expectEquals(sentinel.label, String("preserved"));
			expectEquals(sentinel.fragment, String("unchanged"));
			expectEquals(sentinel.imports.joinIntoString(","), String("retained"));
		}

		for (int variant = 0; variant < 9; ++variant)
		{
			auto bad = use;
			if (variant == 0)
				bad.elementSize = 8;
			if (variant == 1)
				bad.indexStorageSize = 3;
			if (variant == 2)
				bad.indexScalar = Types::ID::Double;
			if (variant == 3)
				bad.indexValueOffset = 4;
			if (variant == 4)
				bad.object = Request::Object::Dyn;
			if (variant == 5)
				bad.checkOnAssign = true;
			if (variant == 6)
				bad.policy = Request::Policy::Clamped;
			if (variant == 7)
				bad.shape = Request::Shape::Unscaled;
			if (variant == 8)
				bad.indexLimit = 149;
			expect(mir::validateIndexHelperUse(request, bad).failed());
		}

		request.indexLimit = use.indexLimit = 0;
		request.objectLimit = 197;
		expect(mir::validateIndexHelperUse(request, use).wasOk());
		use.spanCapacity = 239;
		expect(mir::validateIndexHelperUse(request, use).failed());
		request.object = use.object = Request::Object::Dyn;
		request.objectLimit = use.spanCapacity = 0;
		expect(mir::validateIndexHelperUse(request, use).wasOk());
		request.checkOnAssign = true;
		expect(mir::validateIndexHelperUse(request, use).failed(), "Reject even when index bound is dynamic");
		request.checkOnAssign = false;
		request.shape = use.shape = Request::Shape::LerpUnscaled;
		request.indexScalar = use.indexScalar = Types::ID::Double;
		request.elementScalar = use.elementScalar = Types::ID::Double;
		request.elementSize = use.elementSize = 8;
		use.indexStorageSize = 8;
		expect(mir::validateIndexHelperUse(request, use).wasOk());
		use.elementScalar = Types::ID::Float;
		expect(mir::validateIndexHelperUse(request, use).failed());
		mir::IndexHelperCode sentinel;

		expect(mir::instantiateIndexHelper(request, 4096, sentinel).failed());
		}

		/** Setup: Three/four-lane double frames share a 32-byte stride but not a logical result shape.
		 *  Scenario: Forge counts/strides/scalars and compare valid specialization identities.
		 *  Expected: Exact frame facts match; invalid requests reject and lane counts do not deduplicate.
		 */
		if (shouldRunTest("Frame lane count is independent of padded stride"))
		{
		request = Request();
		use = mir::IndexHelperUse();
		request.indexLimit = use.indexLimit = 0;
		request.object = use.object = Request::Object::Dyn;
		request.shape = use.shape = Request::Shape::LerpUnscaled;
		request.indexScalar = use.indexScalar = Types::ID::Double;
		request.elementScalar = use.elementScalar = Types::ID::Double;
		use.indexStorageSize = 8;
		request.frameElements = use.frameElements = 3;
		request.elementSize = use.elementSize = 32;
		use.elementScalar = Types::ID::Double;
		expect(mir::validateIndexHelperUse(request, use).wasOk());
		auto four = request;
		four.frameElements = 4;
		expect(!(four == request));
		expect(four.getSpecializationKey() != request.getSpecializationKey());
		expect(mir::validateIndexHelperUse(four, use).failed());

		for (int variant = 0; variant < 5; ++variant)
		{
			auto bad = request;
			if (variant == 0)
				bad.frameElements = -1;
			if (variant == 1)
				bad.frameElements = 5;
			if (variant == 2)
				bad.elementSize = 24;
			if (variant == 3)
				bad.elementScalar = Types::ID::Float;
			if (variant == 4)
				bad.frameElements = 0;
			expect(mir::validateIndexHelperUse(bad, use).failed());
			mir::IndexHelperCode output;
			output.label = "preserved";
			expect(mir::instantiateIndexHelper(bad, 0, output).failed());
			expectEquals(output.label, String("preserved"));
		}
		}

		testCompilerExtraction();
		testRequestTransport();
		testCatalogDecoder();

		/** Setup: Two independently instantiated helpers with common native imports.
		 *  Scenario: Put their namespaced prototypes/functions in one module and inline-call one.
		 *  Expected: No symbol collisions, trusted native resolution and the expected address.
		 */
		if (shouldRunTest("Multiple helper fragments share one optimized module"))
		{
		request = Request();
		request.elementSize = 4;
		request.object = Request::Object::Dyn;
		mir::IndexHelperCode first, second;
		expect(mir::instantiateIndexHelper(request, 0, first).wasOk());
		request.policy = Request::Policy::Clamped;
		expect(mir::instantiateIndexHelper(request, 1, second).wasOk());
		StringArray imports(first.imports);

		imports.addArray(second.imports);
		imports.removeDuplicates(false);
		String text("main: module\n");
		for (const auto& import : imports)
			text << "import " << import << "\n";
		text << first.fragment << second.fragment;
		text << "caller_proto: proto i64, p:buffer, p:index\n"
		     << "caller_ppp: func i64, p:buffer, p:index\nlocal i64:result\n"
		     << "inline caller_proto, " << second.label << ", result, buffer, index\nret result\nendfunc\n"
		     << "export caller_ppp\nendmodule\n";
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);

		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		mir::MirCompiler mirCompiler(scope);

		mirCompiler.setLibraryFunctions(compiler.getFunctionMap());
		jit::JitObject object(mirCompiler.compileMirCode(text));

		expect(mirCompiler.getLastError().wasOk(), mirCompiler.getLastError().getErrorMessage());
		if (mirCompiler.getLastError().failed())
			return;
		using Function = int* (*)(void*, void*);
		auto function = reinterpret_cast<Function>(object["caller"].function);

		expect(function != nullptr);
		if (function == nullptr)
			return;
		int data[3] = {1, 2, 3};
		Types::dyn<int> view(data, 3);
		int index = 29;

		expect(function(&view, &index) == data + 2);
		index = -29;
		expect(function(&view, &index) == data);
		}
	}

private:
	void testCatalogDecoder()
	{
		/** Setup: One instance-local dictionary decoder and differently sized catalog entries.
		 *  Scenario: Decode large, small and repeated snippets with multiple specializations.
		 *  Expected: Exact independent output; no stale bytes from the reusable Zstd buffer.
		 */
		if (!shouldRunTest("Lazy dictionary decoder handles large-to-small frames and repeated requests"))
			return;
		using Request = mir::IndexHelperRequest;
		Request large;
		large.object = Request::Object::Dyn;
		large.shape = Request::Shape::HermiteNormalised;
		large.indexScalar = large.elementScalar = Types::ID::Double;
		large.elementSize = 8;
		Request small;
		small.elementSize = 4;
		small.indexLimit = 151;
		mir::IndexHelperCatalog catalog;

		for (unsigned int i = 0; i < 6; ++i)
		{
			auto request = i % 2 == 0 ? large : small;
			if (i == 3)
				request.indexLimit = 173;
			mir::IndexHelperCode actual, expected;
			auto result = catalog.instantiate(request, i, actual);

			expect(result.wasOk(), result.getErrorMessage());
			result = mir::instantiateIndexHelper(request, i, expected);
			expect(result.wasOk(), result.getErrorMessage());
			expectEquals(actual.fragment, expected.fragment);
			expectEquals(actual.label, expected.label);
			expectEquals(actual.imports.joinIntoString(","), expected.imports.joinIntoString(","));
		}
	}

	void testRequestTransport()
	{
		/** Setup: Shared input with a structured request and no executable module.
		 *  Scenario: Round-trip requests, then corrupt enums, scalar flags, sizes and booleans.
		 *  Expected: Bounded framing rejects corruption atomically; it grants no execution authority.
		 */
		if (!shouldRunTest("Request transport is closed and transactional"))
			return;
		mir::LoweringInput input;
		input.ast = ValueTree("SyntaxTree");
		mir::IndexHelperRequest request;
		request.elementSize = 4;
		request.indexLimit = 151;
		input.indexHelpers.add(request);
		MemoryBlock bytes;
		auto result = PortableAst::encodeLoweringInput(input, bytes);

		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		mir::LoweringInput decoded;
		result = PortableAst::decodeLoweringInput(bytes, decoded);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		expectEquals(decoded.indexHelpers.size(), 1);
		expect(decoded.indexHelpers[0] == request);
		// Final record: 3 enum bytes, 2 two-byte types, 3 uint32 sizes, 1 flag, uint32 lane count.
		for (int field : {0, 1, 2, 4, 6, 10, 14, 18, 19, 23})
		{
			auto corrupt = bytes;
			auto* record = (uint8*)corrupt.getData() + corrupt.getSize() - 24;
			record[field] = 0xff;
			mir::LoweringInput sentinel;
			sentinel.ast = ValueTree("sentinel");
			sentinel.indexHelpers.add(request);
			expect(PortableAst::decodeLoweringInput(corrupt, sentinel).failed());
			expect(sentinel.ast.hasType("sentinel"));
			expectEquals(sentinel.indexHelpers.size(), 1);
			expect(sentinel.indexHelpers[0] == request);
		}
	}

	void testCompilerExtraction()
	{
		/** Setup: Ordinary compiler trees, including configurations absent from the catalog.
		 *  Scenario: Extract covered operations without executing the unchecked examples.
		 *  Expected: Requests deduplicate; unsupported uses fail without publishing partial output.
		 */
		if (!shouldRunTest("Compiler index extraction fails closed and publishes atomically"))
			return;
		const String sources[] = {
		    "int sample(span<int,197>& a, span<int,239>& b, index::wrapped<151,false>& i) { return a[i] + b[i]; }",
		    "int sample(span<int,197>& a, index::wrapped<198,false>& i) { return a[i]; }",
		    "int sample(dyn<int>& a, index::wrapped<151,false>& i) { return a[i]; }",
		    "int sample(dyn<int>& a, index::wrapped<0,true>& i) { return a[i]; }",
		    "int sample(span<int,197>& a, index::wrapped<151,true>& i) { return a[i]; }",
		    "int sample(span<int,197>& a, index::unsafe<0>& i) { return a[i]; }",
		    "int sample(span<int,197>& a, span<int,100>& b, index::wrapped<151,false>& i) { return a[i] + b[i]; }"};

		for (int i = 0; i < (int)std::size(sources); ++i)
		{
			jit::GlobalScope scope;

			scope.clearOptimizations();
			scope.addOptimization(jit::OptimizationIds::Inlining);
			jit::Compiler compiler(scope);

			compiler.setUseInterpreter(false);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			auto object = compiler.compileJitObject(sources[i]);

			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (compiler.getCompileResult().failed())
				continue;
			auto input = mir::MirCompiler::createLoweringInput(
			    compiler.getAST(), compiler.getNamespaceHandler().createDataLayouts(), compiler.getFunctionMap());
			auto before = input.ast.createCopy();
			mir::LoweringInput output;
			output.ast = ValueTree("sentinel");
			output.indexHelpers.add({});
			auto result = mir::extractCompilerIndexHelpers(compiler, input, output);

			expect(input.ast.isEquivalentTo(before), "Extraction must not mutate compiler input");

			if (i == 0)
			{
				expect(result.wasOk(), result.getErrorMessage());
				expectEquals(output.indexHelpers.size(), 1);
				int operations = 0;
				std::function<void(const ValueTree&)> count = [&](const ValueTree& node)
				{
					if (node.hasType("IndexAccess"))
						++operations;
					for (auto child : node)
						count(child);
				};

				count(output.ast);
				expectEquals(operations, 2);
			}
			else
			{
				expect(result.failed(), "Unsupported index use must reject: " + String(i));
				expect(output.ast.hasType("sentinel"));
				expectEquals(output.indexHelpers.size(), 1);
				expectEquals(output.indexHelpers[0].elementSize, 0);
			}
		}
	}
};

} // namespace mir_runtime
} // namespace snex
