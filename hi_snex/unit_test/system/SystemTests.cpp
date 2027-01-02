namespace snex::system_tests
{
using namespace juce;
using namespace hise;
using Types::span;

enum class Backend { Interpreter, Mir, Snob, Shared };
enum class Passes { None, Inline, Loop, InlineLoop, All };

struct Configuration
{
	const char* id;
	Backend backend;
	Passes passes = Passes::None;
};

static constexpr Configuration configurations[] = {
	{ "interpreter", Backend::Interpreter },
	{ "mir-o0", Backend::Mir },
	{ "mir-inline", Backend::Mir, Passes::Inline },
	{ "mir-loop", Backend::Mir, Passes::Loop },
	{ "mir-inline-loop", Backend::Mir, Passes::InlineLoop },
	{ "mir-o3", Backend::Mir, Passes::All },
	{ "snob-o0", Backend::Snob },
	{ "snob-o3", Backend::Snob, Passes::All },
	{ "shared", Backend::Shared }
};

class SystemTests : public jit::FilterableUnitTest
{
public:
	SystemTests() : FilterableUnitTest("snex_system_tests", "snex_system") {}
	void runTest() override;

	enum class SourceTier { Standard, Exhaustive, Stress };

	struct Coverage
	{
		StringArray smoke;
		bool shared = false;
		bool flagPairs = false;
		SourceTier tier = SourceTier::Standard;
		bool instantiateMir = false;
		jit::SourceLibraries::Provider::Ptr provider;
	};

	/** Setup: A native fixture and independent expected samples for one complete sequence.
	 *  Scenario: Replay the inputs from fresh state for each selected execution path.
	 *  Expected: Every output matches both references, including after artifact reload.
	 */
	template <typename T>
	void check(const String& name, T (*native)(T), std::initializer_list<T> inputs,
	           std::initializer_list<T> expected, const Coverage& coverage, double tolerance = 0.0,
	           const String& source = {})
	{
		Array<T> reference;
		if (inputs.size() == 0 || inputs.size() != expected.size())
		{
			beginTest(name);
			expect(false, "Expected one result per input");
			return;
		}
		runCases(name, coverage, 2, {}, [&](const String& replay, auto first, auto second, int instances)
		{
			if (reference.isEmpty())
				for (auto input : inputs)
					reference.add(native(input));
			int i = 0;
			for (auto input : inputs)
			{
				const auto target = expected.begin()[i];
				const auto ref = reference[i];
				auto compare = [&](T actual)
				{
					auto matches = [=](T a, T b) { return std::abs((double)a - (double)b) <= tolerance; };
					String message;
					message << replay << " step=" << i << " input=" << input << " expected=" << target
					        << " native=" << ref << " actual=" << actual;
					expect(matches(ref, target) && matches(actual, target) && matches(actual, ref), message);
				};
				if (instances == 2)
				{
					compare(first.template call<T>(input));
					compare(second.template call<T>(input));
				}
				else
					compare((i % 2 == 0 ? first : second).template call<T>(input));
				++i;
			}
		}, source);
	}

	template <typename Execute>
	void runCases(const String& name, const Coverage& coverage, int channels, const String& includes,
	              Execute callback, String source = {})
	{
		const auto filter = getTestFilter().toLowerCase().replaceCharacter('_', '-');
		const auto key = name.replaceCharacter('_', '-');
		const bool generated = source.isNotEmpty();
		for (const auto& config : configurations)
		{
			if (!selected(filter, key, config, coverage))
				continue;

			const auto id = key + "/" + config.id;

			beginTest(id);
			const auto replay = "--test:snex_system_tests --solo:" + id;
			std::fprintf(stderr, "Starting test: %s\n", replay.toRawUTF8());
			std::fflush(stderr);
			if (source.isEmpty())
			{
				const auto file = jit::JitFileTestCase::getTestFileDirectory().getSiblingFile("system_tests")
				                  .getChildFile(name + ".h");
				source = file.loadFileAsString();
				const auto executable = File::getSpecialLocation(File::currentExecutableFile);
				if (source.isEmpty() || file.getLastModificationTime() > executable.getLastModificationTime())
				{
					expect(false, "Missing or newer fixture; rebuild playground: " + file.getFullPathName());
					return;
				}
				source = includes + source;
			}
			// Match the playground launcher's existing multiline failure delimiters.
			const auto listing = generated ? "\n" + source + ">>>" : String();
			const auto diagnostic = generated ? "<<< " + replay + listing : replay;
			auto execute = [&](auto first, auto second, int instances)
			{
				if (!valid(first) || !valid(second))
				{
					expect(false, diagnostic + " missing test function");
					return;
				}
				callback(diagnostic, first, second, instances);
			};
			const int before = jit::ComplexType::numInstances;
			auto result = runConfiguration(config, source, channels, coverage, execute);
			expectEquals(jit::ComplexType::numInstances, before, replay + " complex type lifetime");
			if (result.failed())
				expect(false, (generated ? "<<< " : "") + replay + " " + result.getErrorMessage() + listing);
		}
	}

	static bool valid(const jit::FunctionData& f) { return f.isResolved(); }
	static bool valid(snob::Runtime::BoundFunction f) { return f != nullptr; }

private:
	static bool selected(const String& filter, const String& key, const Configuration& config,
	                     const Coverage& coverage)
	{
		if (config.backend == Backend::Shared && !coverage.shared)
			return false;
		if (filter.isEmpty() || filter == "smoke")
			return coverage.smoke.contains(config.id);
		if (filter == "stress")
			return coverage.tier == SourceTier::Stress;
		if (filter == "exhaustive" || filter == key.upToFirstOccurrenceOf("/", false, false))
			return coverage.tier != SourceTier::Stress;
		if (filter == "standard")
		{
			if (coverage.tier != SourceTier::Standard)
				return false;
			// O0/O3 cover each fixture x flag. Pin all four flag pairs on the loop trigger.
			return coverage.flagPairs || config.passes == Passes::None || config.passes == Passes::All;
		}
		return filter == key || key.startsWith(filter + "/")
		       || filter == key + "/" + config.id;
	}

public:
	// Library parity uses the same compiler, export and source-free reload path without tier sampling.
	template <typename Execute>
	static Result runConfiguration(const Configuration& config, String source, int channels,
	                               const Coverage& coverage, Execute execute)
	{
		MemoryBlock artifact;
		{
			jit::GlobalScope scope;
			if (config.passes == Passes::All)
				for (const auto& pass : jit::OptimizationIds::Helpers::getAllIds())
					scope.addOptimization(pass);
			if (config.passes == Passes::Inline || config.passes == Passes::InlineLoop)
				scope.addOptimization(jit::OptimizationIds::Inlining);
			if (config.passes == Passes::Loop || config.passes == Passes::InlineLoop)
				scope.addOptimization(jit::OptimizationIds::LoopOptimisation);
			jit::Compiler compiler(scope);
			compiler.setUseInterpreter(config.backend == Backend::Interpreter);
			if (coverage.provider)
			{
				UriLocation origin;
				origin.uri = "Consumer.snex";
				StringArray linked;
				auto issue = jit::SourceLibraries::prepareHandwritten(coverage.provider, source, origin,
				                                                       scope.getPreprocessorDefinitions(), &linked);
				if (!issue.wasOk())
					return Result::fail(issue.errorMessage);
				compiler.setLinkedNamespaces(linked);
			}
			Types::LibraryBuilderBase::List libraries;
			if (source.contains("#include"))
				libraries = Types::SnexObjectDatabase::parseIncludes(compiler, channels, source, false);
			Types::SnexObjectDatabase::registerObjects(compiler, channels, libraries);
			if (config.backend == Backend::Shared)
			{
				auto pair = compiler.compileJitAndInterpreter(source);
				if (compiler.getCompileResult().failed())
					return compiler.getCompileResult();
				if (!pair.first || !pair.second)
					return Result::fail("Missing shared interpreter or MIR object");
				execute(pair.first["test"], pair.second["test"], 1);
				return Result::ok();
			}
			auto object = compiler.compileJitObject(source);
			if (compiler.getCompileResult().failed())
				return compiler.getCompileResult();
			if (coverage.instantiateMir && config.backend == Backend::Mir)
			{
				jit::JitObject sibling;
				auto result = object.instantiate(sibling);
				if (result.failed())
					return result;
				execute(object["test"], sibling["test"], 2);
				return Result::ok();
			}
			if (config.backend != Backend::Snob)
			{
				execute(object["test"], object["test"], 1);
				return Result::ok();
			}
			StringArray ids;
			for (auto* library : libraries)
				ids.add(library->getFactoryId().toString());
			auto result = snob::Exporter::write(compiler, object, source, scope.getOptimizationPassList(),
			                                    ids, channels, artifact);
			if (result.failed())
				return result;
		}
		// Both instances must be alive before the first write to catch accidental sharing.
		snob::Runtime first, second;
		for (auto* runtime : { &first, &second })
		{
			auto result = runtime->load(artifact, channels);
			if (result.failed())
				return result;
		}
		execute(first.findFunction("test"), second.findFunction("test"), 2);
		return Result::ok();
	}
};

#include "../../../tools/snex_playground/system_tests/templates/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/storage/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/iteration/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/functions/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/dsp/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/containers/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/lifetime/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/control/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/wrappers/Tests.cpp"

#include "../../../tools/snex_playground/system_tests/libraries/Tests.cpp"
#include "../../../tools/snex_playground/system_tests/compositions/Tests.cpp"

void SystemTests::runTest()
{
	templates::run(*this);
	storage::run(*this);
	iteration::run(*this);
	functions::run(*this);
	dsp::run(*this);
	containers::run(*this);
	lifetime::run(*this);
	control::run(*this);
	wrappers::run(*this);
	const auto filter = getTestFilter().toLowerCase();
	if (filter == "standard" || filter == "exhaustive" || filter.startsWith("libraries"))
		libraries::run(*this);
	if (filter == "standard" || filter == "exhaustive" || filter == "stress" || filter.startsWith("compositions"))
		compositions::run(*this);
}
}
