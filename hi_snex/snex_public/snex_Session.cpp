#include "snex_Session.h"
namespace snex
{

#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
namespace jit
{
bool runSourceTests(const Diagnostics::Source& source, bool standalone,
                    const ExternalPreprocessorDefinition::List& scopeDefinitions, hise::UriErrorLogger& logger,
                    const CableAssertion& record, int& passed, int& total)
{
	using namespace hise;
	using Graph = scriptnode::dsl::Compiler;
	const auto& text = source.code;
	const auto& base = source.baseLocation;
	const auto filename = base.uri.replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false);
	const auto stem = filename.upToLastOccurrenceOf(".", false, false);
	const auto entry = stem.upToFirstOccurrenceOf(".", false, false);
	bool failed = false;
	auto locate = [&](UriLocation& location)
	{
		if (location.uri.isEmpty()) location.uri = base.uri;
		if (location.uri != base.uri || location.charIndex < 0) return;
		const auto prefix = text.substring(0, location.charIndex);
		location.line = prefix.length() - prefix.removeCharacters("\n").length() + 1;
		location.col = prefix.length() - prefix.lastIndexOfChar('\n');
	};
	auto report = [&](UriError issue)
	{
		locate(issue);
		for (auto& frame : issue.callstack) locate(frame.second);
		failed |= issue.errorType == UriError::Error;
		logger.logUriError(UriError::Compilation, issue, sendNotificationSync);
	};

	Preprocessor pp(text);
	if (standalone)
	{
		// The library compiler resolves includes separately for production and test code.
		pp.libraryInclude = [](int, const String&, bool) { return true; };
	}
	pp.setCurrentFileName(base.uri);
	pp.setIncludableLibraryNamespaces(Types::SnexObjectDatabase::getAvailableLibraryList());
	auto definitions = scopeDefinitions;
	auto processed = pp.processWithResult(definitions, true);
	if (pp.getResult().failed())
	{
		auto message = pp.getResult().getErrorMessage();
		auto issue = UriError::fail(message.fromFirstOccurrenceOf(":", false, false));
		issue.fillLocation(base);
		issue.charIndex = message.getIntValue();
		report(issue);
		return false;
	}

	// Inspect handwritten interfaces only. Test compilation needs the original DSL blocks.
	auto blocks = std::move(pp.blocksFound);
	pp.blocksFound.clear();
	for (const auto& block : blocks)
		if (block.parameters) pp.blocksFound.push_back(block);
	LibraryTestSource library;
	if (standalone && !library.prepare(source, scopeDefinitions, logger)) return false;
	auto analysis = standalone ? library.analysis : Diagnostics::inspect(source, processed, pp);
	if (!standalone)
		for (const auto& issue : analysis->blockIssues) report(issue);

	scriptnode::metadata::Catalogue catalogue;
	if (auto r = scriptnode::metadata::Catalogue::createBuiltin(catalogue); r.failed())
		throw UriError::fail(r.getErrorMessage());

	SourceLibraries::Document libraries;
	auto makeInput = [&](const Preprocessor::SourceBlock& block)
	{
		Graph::Input input;
		input.source = block.source;
		input.originalIndices = block.originalIndices;
		input.origin = base;
		input.origin.charIndex = block.header;
		input.graphId = block.name.isEmpty() ? (block.library ? entry : stem) : block.name;
		input.available = &analysis->embeddedNodes;
		return input;
	};
	for (const auto& block : blocks)
	{
		if (!block.library) continue;
		auto input = makeInput(block);
		if (!libraries.blocks.emplace(input.graphId, input).second)
		{
			auto issue = UriError::fail("Duplicate #lib block: " + input.graphId);
			issue.fillLocation(input.origin);
			report(issue);
		}
	}

	std::vector<Graph::CableTest> runs;
	if (standalone && !libraries.blocks.count(entry))
		throw UriError::fail("Missing library entry #lib block");
	for (const auto& block : blocks)
	{
		if (block.parameters) continue;
		if (standalone && !block.library) throw UriError::fail("Expected #lib, not #graph");
		auto input = makeInput(block);
		input.compileCableTests = true;
		Graph::Output result;
		if (!block.library)
			result = SourceLibraries::processGraph(source.sourceLibraries, input, catalogue, false, &pp);
		else
			result = SourceLibraries::compileLibraryTests(source.sourceLibraries, input, libraries, catalogue, pp);
		for (const auto& issue : result.errors) report(issue);
		for (const auto& issue : result.warnings) report(issue);
		for (auto& test : result.cableTests)
		{
			locate(test.location);
			for (auto& probe : test.probes) locate(probe.location);
			if (standalone || test.suiteName.isEmpty()) runs.push_back(std::move(test));
		}
	}
	if (failed) return false;
	passed = 0;
	total = (int)runs.size();
	if (standalone) return library.runLibraryTests(runs, logger, record, passed);
	for (const auto& test : runs)
	{
		try
		{
			if (runCableTest(test, logger, record)) ++passed;
		}
		catch (UriError& e)
		{
			if (e.uri.isEmpty()) e.fillLocation(test.location);
			report(e);
		}
	}
	return true;
}

LibraryTestResult runLibraryTests(const Diagnostics::Source& source)
{
	using namespace hise;
	struct Logger : UriErrorLogger
	{
		explicit Logger(const Diagnostics::Source& s) : input(s) {}
		void handleAsyncUpdate() override {} // Collect results synchronously on the compilation thread.
		String getUriProcessorId() const override { return input.baseLocation.processorId; }
		std::pair<bool, String> getUriContent(const String& uri) const override
		{
			if (uri == input.baseLocation.uri) return { true, input.code };
			return { false, "Unknown SNEX source: " + uri };
		}
		void logUriError(SourceType type, const UriError& e, NotificationType) override
		{
			if (type == UriError::Log || e.errorType == UriError::Warning)
			{
				result.issues.add(e);
				return;
			}
			if (e.errorType != UriError::Error || result.error.failed()) return;
			result.error = e;
			result.error.sourceType = type;
			if (result.error.uri.isEmpty()) result.error.fillLocation(input.baseLocation);
		}
		const Diagnostics::Source& input;
		LibraryTestResult result;
	} logger(source);

	auto& result = logger.result;
	int assertions = 0, failedAssertions = 0, passed = 0, total = 0;
	auto assertionError = UriError::ok();
	auto record = [&](const String& name, const String& failure, const UriLocation& location)
	{
		++assertions;
		if (failure.isEmpty()) return;
		auto issue = UriError::fail("test failed: " + name + " - " + failure);
		issue.sourceType = UriError::Runtime;
		issue.fillLocation(location);
		if (++failedAssertions == 1) assertionError = issue;
		result.issues.add(issue);
	};
	try
	{
		GlobalScope scope;
		if (!runSourceTests(source, true, scope.getPreprocessorDefinitions(), logger, record, passed, total)
		    && result.error.wasOk())
			throw UriError::fail("Library compilation failed");
	}
	catch (const UriError& e)
	{
		logger.logUriError(UriError::Compilation, e, sendNotificationSync);
	}
	if (result.error.failed()) return result;
	result.summary = "Library tests passed: " + String(passed) + "/" + String(total) + "; assertions: "
	               + String(assertions - failedAssertions) + "/" + String(assertions);
	if (failedAssertions != 0)
	{
		result.assertionFailed = true;
		result.error = assertionError;
	}
	return result;
}

bool LibraryTestSource::prepare(const Diagnostics::Source& source,
                                const ExternalPreprocessorDefinition::List& definitions,
                                hise::UriErrorLogger& logger, bool suites)
{
	using namespace hise;
	original = source;
	scopeDefinitions = definitions;
	const auto& origin = source.baseLocation;
	String code = source.code;
	linked.clear();
	SourceLibraries::SourceLines lines;
	auto issue = SourceLibraries::prepareHandwritten(source.sourceLibraries, code, origin, definitions,
	                                                  &linked, suites, &lines);
	if (issue.failed())
	{
		const auto filename = origin.uri.replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false);
		if (issue.line < 1 && (issue.uri == origin.uri || issue.uri == filename))
		{
			UriLocationBuilder root(source.code, source.code);
			root.baseLocation = origin;
			issue.fillLocation(root.createLocation(jmax(0, issue.charIndex)));
		}
		logger.logUriError(UriError::Compilation, issue, sendNotificationSync);
		return false;
	}

	Preprocessor pp(code);
	pp.compileLibrarySuites = suites;
	pp.setCurrentFileName(origin.uri);
	pp.setIncludableLibraryNamespaces(Types::SnexObjectDatabase::getAvailableLibraryList());
	auto defs = definitions;
	processed = pp.processWithResult(defs, true);
	locations = new UriLocationBuilder(code, pp.getResult().failed() ? code : processed);
	locations->baseLocation = origin;
	locations->sourceLines = std::move(lines);
	if (pp.getResult().failed())
	{
		auto message = pp.getResult().getErrorMessage();
		auto error = UriError::fail(message.fromFirstOccurrenceOf(":", false, false));
		error.fillLocation(locations->createLocation(message.getIntValue()));
		logger.logUriError(UriError::Compilation, error, sendNotificationSync);
		return false;
	}

	hasTests = pp.hasActiveTestBlock;
	pp.blocksFound.erase(std::remove_if(pp.blocksFound.begin(), pp.blocksFound.end(),
		[](const auto& b) { return !b.parameters; }), pp.blocksFound.end());
	auto input = source;
	input.singleNetwork = false;
	input.code = code;
	input.sourceLines = locations->sourceLines;
	analysis = Diagnostics::inspect(input, processed, pp);
	for (const auto& error : analysis->blockIssues)
		logger.logUriError(UriError::Compilation, error, sendNotificationSync);
	return std::none_of(analysis->blockIssues.begin(), analysis->blockIssues.end(),
	                    [](const UriError& e) { return e.errorType == UriError::Error; });
}

bool LibraryTestSource::runLibraryTests(const std::vector<scriptnode::dsl::Compiler::CableTest>& runs,
                                        hise::UriErrorLogger& logger, const CableAssertion& record, int& passed) const
{
	using namespace hise;
	using Callable = SnexCallableObjectBase::RuntimeCallable;
	const auto& origin = original.baseLocation;
	auto fail = [&](const UriLocation& location, const String& message)
	{
		auto error = UriError::fail(message);
		error.fillLocation(location);
		logger.logUriError(UriError::Compilation, error, sendNotificationSync);
		return false;
	};

	passed = 0;
	// Never register the test API or include test dependencies in the production check.
	for (bool suites : { false, true })
	{
		LibraryTestSource authoring;
		if (suites && !authoring.prepare(original, scopeDefinitions, logger, true)) return false;
		const auto& program = suites ? authoring : *this;
		std::map<int, String> assertions;
		std::map<String, String> descriptions;
		if (suites && program.analysis->rootScope)
		{
			for (auto member : *program.analysis->rootScope)
			{
				if (member->category == Identifier("function"))
					descriptions[member->id.toString()] = member->data->getProperty("documentation").toString();
				if (member->category != Identifier("enum") || member->id != Identifier("unit_tests")) continue;
				for (auto item : *member)
				{
					auto label = "unit_tests::" + item->id.toString();
					auto doc = item->data->getProperty("documentation").toString();
					if (doc.isNotEmpty()) label << ": " << doc;
					assertions[(int)item->data->getProperty("value")] = label;
				}
			}
		}

		String suite;
		bool success = true;
		UriLocation location = origin;
		GlobalScope scope;
		scope.setUriClasses(&logger, nullptr, origin);
		SnexCallableObjectBase::RuntimeCallableList callbacks;
#if SNEX_INTERPRETER_BACKEND
		interpreter::Engine* engine = nullptr;
		if (suites)
		{
			auto check = [&](const var::NativeFunctionArgs& args) -> var
			{
				auto index = (int)args.arguments[1];
				auto it = assertions.find(index);
				String message;
				if (it == assertions.end()) message = "No unit_tests enum member for index " + String(index);
				else if (!(bool)args.arguments[0]) message = "condition is false";
				if (message.isNotEmpty()) success = false;
				auto label = it == assertions.end() ? String(index) : it->second;
				record(suite + " / " + label, message, engine ? engine->getDebugLocation() : location);
				return {};
			};
			callbacks.push_back(Callable::createClassDotMethod("void Console.expect(int, int)", check));
			callbacks.back().isDebugCall = true;
		}
#else
		if (suites) return fail(origin, "Library suites require the SNEX interpreter");
#endif
		auto classes = scope.addRuntimeCallables(callbacks);
		Compiler compiler(scope);
		compiler.setUseInterpreter(suites);
		compiler.setUriErrorLogger(&logger, origin);
		compiler.setLinkedNamespaces(program.linked);
		using Database = Types::SnexObjectDatabase;
		auto libraries = Database::resolveLibraries(compiler, original.numChannels, program.analysis->importedLibraries);
		Database::registerObjects(compiler, original.numChannels, libraries);
		compiler.getNamespaceHandler().parameterEnums = program.analysis->parameterEnums;
		auto object = compiler.compilePreprocessedCode(program.processed, program.locations);
		if (auto result = compiler.getCompileResult(); result.failed())
		{
			// ClassCompiler has already sent located parser errors to the logger.
			if (result.getErrorMessage().startsWith("Line ")) return false;
			return fail(origin, "Library compilation failed: " + result.getErrorMessage());
		}
		if (!suites && hasTests) continue;
#if SNEX_INTERPRETER_BACKEND
		engine = dynamic_cast<interpreter::Engine*>(object.getFunctionCollection());
#endif
		std::map<String, FunctionData> methods;
		for (const auto& run : runs)
		{
			if (run.suiteName.isEmpty()) continue;
			const NamespacedIdentifier id { Identifier(run.suiteName) };
			auto method = object[id];
			if (!method.isValid() || !method.args.isEmpty() || method.returnType.getType() != Types::ID::Void)
				return fail(run.location, "Expected void " + id.toString() + "()");
			methods.emplace(run.suiteName, method);
		}
		for (const auto& run : runs)
		{
			location = run.location;
			try
			{
				if (run.suiteName.isEmpty())
				{
					if (runCableTest(run, logger, record)) ++passed;
					continue;
				}
				suite = run.description.isNotEmpty() ? run.description : descriptions[run.suiteName];
				if (suite.isEmpty()) suite = run.suiteName + "()";
				success = true;
				methods.at(run.suiteName).callVoid();
				if (success) ++passed;
			}
			catch (UriError& e)
			{
				if (e.uri.isEmpty()) e.fillLocation(location);
				logger.logUriError(UriError::Runtime, e, sendNotificationSync);
			}
		}
		return true;
	}
	return false;
}

static scriptnode::analyse::cable_probe* findCableProbe(Compiler& compiler, JitObject& object,
                                                        ValueTree root, const String& nodeId)
{
	using Probe = scriptnode::analyse::cable_probe;
	Array<int> path;
	if (!cppgen::ValueTreeIterator::getNodePath(path, root, nodeId))
		return nullptr;

	// Follow the same variadic members and wrapper offsets as the SNEX get<I>() inliner.
	// Never infer native addresses from construction order or from the C++ container ABI.
	auto instance = compiler.getNamespaceHandler().getVariableType(NamespacedIdentifier("instance"));
	auto type = instance.getTypedIfComplexType<StructType>();
	size_t offset = 0;
	for (auto index : path)
	{
		auto member = TemplateClassBuilder::VariadicHelpers::getVariadicMemberIdFromIndex(index);
		if (type == nullptr || !type->hasMember(member))
			return nullptr;

		WrapBuilder::InnerData child(type->getMemberComplexType(member).get(), WrapBuilder::GetSelfAsObject);
		if (child.st == nullptr || !child.resolve())
			return nullptr;

		offset += type->getMemberOffset(member) + child.offset;
		type = child.st;
	}

	auto storage = object.getFunctionCollection()->getRootStorage("instance");
	if (type == nullptr || type->id.toString() != "analyse::cable_probe" || type->getRequiredByteSize() != sizeof(Probe)
		|| storage.address == nullptr || offset + sizeof(Probe) > storage.size)
		return nullptr;

	return reinterpret_cast<Probe*>(static_cast<char*>(storage.address) + offset);
}

bool runCableTest(const scriptnode::dsl::Compiler::CableTest& test, hise::UriErrorLogger& logger,
                  const CableAssertion& record)
{
	using namespace hise;
	using Builder = cppgen::ValueTreeBuilder;
	using CreateData = SnexCallableObjectBase::CreateData;
	using Probe = scriptnode::analyse::cable_probe;
	auto fail = [&](const UriLocation& location, const String& message)
	{
		auto error = UriError::fail("Cable test " + test.description + ": " + message);
		error.fillLocation(location);
		logger.logUriError(UriError::Runtime, error, sendNotificationSync);
		return false;
	};

	auto root = test.network.getChild(0);
	if (test.inputs.empty() || test.probes.empty() || root.getChildWithName("Parameters").getNumChildren() != 1)
		return fail(test.location, "Expected one input parameter, a non-empty sweep and at least one probe");

	Builder builder(root, Builder::Format::JitCompiledInstance);
	auto generated = builder.createJitCode();
	if (generated.r.failed())
		return fail(test.location, generated.r.getErrorMessage());

	GlobalScope scope;
	auto id = test.network["ID"].toString();
	auto cd = CreateData().withInstanceId(id).withContext(CreateData::Context::WrappedTemplateNode);
	cd.numChannels = generated.channels;
	cd.parameters.emplace_back(root.getChildWithName("Parameters").getChild(0));
	auto transformers = Types::ScriptnodeCallbacks::createCodeTransformers(cd);
	for (auto transformer : transformers)
		scope.registerCodeTransformer(transformer);

	Compiler compiler(scope);
	compiler.setUseInterpreter(false);
	auto object = compiler.compileJitObject(generated.code);
	if (auto result = compiler.getCompileResult(); result.failed())
		return fail(test.location, result.getErrorMessage());
	if (!object)
		return fail(test.location, "Missing JIT object");

	SnexCallableObjectBase::FunctionCollection callbacks;
	if (auto result = object.initialiseScriptnodeFunctions(callbacks); result.failed())
		return fail(test.location, result.getErrorMessage());
	auto setter = object["setParameter0"];
	auto prepare = object["prepare"];
	auto reset = object["reset"];
	if (!setter.isValid() || !prepare.isValid() || !reset.isValid())
		return fail(test.location, "Missing generated parameter, prepare or reset callback");

	Types::PrepareSpecs specs;
	specs.sampleRate = test.sampleRate;
	specs.blockSize = 64;
	specs.numChannels = generated.channels;
	specs.voiceIndex = scope.getPolyHandler();
	{
		Types::PolyHandler::ScopedPrepareError errors(specs.voiceIndex);
		prepare.callVoid(&specs);
		if (specs.hasError())
			return fail(test.location, "Network preparation failed");
	}
	reset.callVoid();

	struct Binding
	{
		Probe* probe = nullptr;
		uint64 sequence = 0;
		StringArray observations;
	};
	std::vector<Binding> bindings(test.probes.size());
	for (size_t i = 0; i < bindings.size(); ++i)
	{
		const auto& source = test.probes[i];
		if (!source.expected.empty() && source.expected.size() != test.inputs.size())
			return fail(source.location, source.label + ": sweep length mismatch");
		auto probe = findCableProbe(compiler, object, root, source.nodeId);
		if (probe == nullptr)
			return fail(source.location, "Cannot bind " + source.nodeId + " (" + source.label + ")");
		probe->setParameter<1>(source.tolerance);
		probe->setParameter<2>(source.expected.empty() ? -1 : (int)i);
		bindings[i].probe = probe;
		bindings[i].sequence = probe->getLastReport().sequence;
	}

	bool passed = true;
	for (size_t row = 0; row < test.inputs.size(); ++row)
	{
		for (size_t i = 0; i < bindings.size(); ++i)
			if (!test.probes[i].expected.empty())
				bindings[i].probe->setParameter<3>(test.probes[i].expected[row]);

		setter.callVoid(test.inputs[row]);
		for (size_t i = 0; i < bindings.size(); ++i)
		{
			auto& binding = bindings[i];
			const auto& source = test.probes[i];
			const auto report = binding.probe->getLastReport();
			const bool delivered = report.sequence != binding.sequence;
			binding.sequence = report.sequence;
			const bool observing = source.expected.empty();
			if (observing)
				binding.observations.add(delivered ? var(report.value).toString() : "<not delivered>");
			if (observing && delivered) continue;
			const auto description = test.description + ": " + source.label;
			if (delivered && report.testIndex == (int)i && std::abs(report.value - report.expected) <= report.tolerance)
			{
				record(description, {}, source.location);
				continue;
			}

			String message;
			message << "branch " << (int)i << ", sweep[" << (int)row << "] input "
				<< test.inputs[row] << ", expected ";
			if (observing)
				message << "delivery";
			else
				message << source.expected[row] << " ~" << source.tolerance;
			message << ", actual " << (delivered ? var(report.value).toString() : "<not delivered>");
			if (observing) fail(source.location, source.label + ": " + message);
			else record(description, message, source.location);
			passed = false;
		}
	}

	for (size_t i = 0; i < bindings.size(); ++i)
	{
		const auto& values = bindings[i].observations;
		if (values.isEmpty()) continue;
		const auto& source = test.probes[i];
		auto text = values.size() == 1 ? values[0] : "{" + values.joinIntoString(", ") + "}";
		auto info = UriError::info(test.description + ": " + source.label + " = " + text);
		info.fillLocation(source.location);
		logger.logUriError(UriError::Log, info, sendNotificationSync);
	}
	return passed;
}
} // namespace jit
#endif

std::pair<bool, String> SnexSession::FileCodeProvider::getContent(const String& uri) const
{
	if (uri == getUri() && file.existsAsFile())
		return { true, file.loadFileAsString() };

	return { false, "Unknown SNEX source: " + uri };
}

SnexSession::ValueCodeProvider::ValueCodeProvider(Value& source, const String& uri_, const Identifier& instanceId_) :
	uri(uri_),
	instanceId(instanceId_)
{
	value.referTo(source);
}

std::pair<bool, String> SnexSession::ValueCodeProvider::getContent(const String& requestedUri) const
{
	if (requestedUri == uri)
		return { true, value.toString() };

	return { false, "Unknown SNEX source: " + requestedUri };
}

SnexSession::SnexSession(const CreateData& cd, std::unique_ptr<CodeProvider> source_):
	SnexCallableObjectBase(cd),
	source(std::move(source_)),
	errorProvider(*this),
	useInterpreter(false)
{
	getGlobalScope().getPolyHandler()->setEnabled(true);

	jassert(source != nullptr);
	jassert(cd.getProcessorId().isNotEmpty());
	jassert(cd.numChannels > 0);

	scope.projectNodes = cd.projectNodes;
	scope.setPreprocessorDefinitions(cd.preprocessors);
	scope.setUriClasses(&errorProvider, this, getBaseLocation());

	auto transformers = ScriptnodeCallbacks::createCodeTransformers(cd);

	for (auto transformer : transformers)
		scope.registerCodeTransformer(transformer);

	if (cd.optimizations.isEmpty())
	{
		for (auto o : OptimizationIds::Helpers::getAllIds())
			scope.addOptimization(o);
	}
	else
	{
		for (auto o : cd.optimizations)
			scope.addOptimization(o);
	}
}

void SnexSession::registerCallbacks()
{
	// The factory creates the session before HiseScript registers runtime functions.
}

void SnexSession::refreshCallables()
{
	functionMap.clear();
	scriptnodeFunctions.clear();

	for (const auto& item : getCallables())
		functionMap.push_back({ item.first, item.second });

	bumpCompileCounter();

	if (cd.context != CreateData::Context::RawFunctions)
	{
		lastCompileResult = initialiseScriptnodeFunctions();

		if (lastCompileResult.failed())
			functionMap.clear();
	}
}

void SnexSession::clearRuntimeCallables()
{
	functionMap.clear();

	this->scriptnodeFunctions.clear();

	bumpCompileCounter();

	{
		const juce::ScopedLock lock(breakpointLock);
#if SNEX_INTERPRETER_BACKEND
		if (currentInterpreter != nullptr)
			currentInterpreter->setBreakpointChecksEnabled(false);
		currentInterpreter = nullptr;
#endif
		setExecutor(nullptr);
	}

	interpreterObject = {};
	jitObject = {};
	mainClassType = nullptr;
	lastCompileResult = Result::ok();
	
	SnexCallableObjectBase::clearRuntimeCallables();
	scope.clearDebugMessages();
	errorProvider.logLocationTree(nullptr, sendNotificationAsync);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Debug);
	refreshBreakpointAttachments();

	for (auto s : hiseRuntimeClasses)
		getGlobalScope().deregisterObject(s);

	hiseRuntimeClasses.clear();

	runtimeCallablesFinalised = false;
}

void SnexSession::finaliseRuntimeCallables()
{
	if (runtimeCallablesFinalised)
		return;

	ReferenceCountedArray<jit::FunctionClass> newClasses;
	try
	{
		newClasses = scope.addRuntimeCallables(runtimeCallables);
	}
	catch (const String& error)
	{
		throw convertToUriError(Result::fail(error));
	}

	for (auto c : newClasses)
		hiseRuntimeClasses.add(c->getClassName());

	newClasses.clear();

	auto ok = compileFromSource();

	if (!ok.wasOk())
	{
		for (auto c : hiseRuntimeClasses)
			getGlobalScope().deregisterObject(c);

		hiseRuntimeClasses.clear();
		throw getLastCompileError();
	}

	runtimeCallablesFinalised = true;
}

Result SnexSession::initialiseScriptnodeFunctions()
{
	if (!lastCompileResult.wasOk())
		return lastCompileResult;

	if (isUsingInterpreter())
		return interpreterObject.initialiseScriptnodeFunctions(this->scriptnodeFunctions);
	else
		return jitObject.initialiseScriptnodeFunctions(this->scriptnodeFunctions);
}

std::pair<bool, String> SnexSession::getUriContent(const String& uri) const
{
	return source->getContent(uri);
}

hise::UriLocation SnexSession::getBaseLocation() const
{
	return cd.url.second;
}

void SnexSession::sourceChanged()
{
	{
		const juce::ScopedLock lock(breakpointLock);
#if SNEX_INTERPRETER_BACKEND
		if (currentInterpreter != nullptr)
			currentInterpreter->setBreakpointChecksEnabled(false);
		currentInterpreter = nullptr;
#endif
	}
	refreshBreakpointAttachments();
	errorProvider.logLocationTree(nullptr, sendNotificationAsync);
	errorProvider.clearUriErrors(hise::UriError::Compilation);
	errorProvider.clearUriErrors(hise::UriError::Runtime);
	scope.setUriClasses(&this->errorProvider, this, getBaseLocation());
}

void SnexSession::setUseInterpreter(bool shouldUseInterpreter)
{
	if (isUsingInterpreter() == shouldUseInterpreter)
		return;

	useInterpreter = shouldUseInterpreter;

	scope.clearOptimizations();

	if (!cd.optimizations.isEmpty())
	{
		for (auto o : cd.optimizations)
			scope.addOptimization(o);
	}
	else if (!useInterpreter)
	{
		for (auto o : OptimizationIds::Helpers::getAllIds())
			scope.addOptimization(o);
	}

	{
		const juce::ScopedLock lock(breakpointLock);
#if SNEX_INTERPRETER_BACKEND
		updateBreakpointChecksUnderLock();
#endif
	}
	errorProvider.clearUriErrors(hise::UriError::Runtime);
	errorProvider.clearUriErrors(hise::UriError::Debug);
	if (interpreterObject && jitObject)
		refreshCallables();

	for (auto bl : backendListeners)
	{
		if (bl != nullptr)
			bl->onBackendSelection(shouldUseInterpreter);
	}
}

UriError SnexSession::convertToUriError(const Result& r)
{
	auto error = r.getErrorMessage();

	if (error.startsWith("Line "))
	{
		error = error.fromFirstOccurrenceOf("Line ", false, false);
		UriError e;
		e.fillLocation(getBaseLocation());
		e.errorType = UriError::Error;
		e.line = error.getIntValue();
		error = error.fromFirstOccurrenceOf("(", false, false);
		e.col = error.getIntValue();
		e.errorMessage = error.fromFirstOccurrenceOf(":", false, false);
		return e;
	}
	else
	{
		auto e = UriError::fail(error);
		e.fillLocation(getBaseLocation());
		return e;
	}
}

UriError SnexSession::getLastCompileError()
{
	// Result alone loses the URI and carries compiler coordinates, not the mapped diagnostic.
	for (auto& entry : errorProvider.getErrorList(UriError::Compilation))
	{
		if (entry.first.errorType != UriError::Error)
			continue;

		entry.first.sourceType = UriError::SourceType::None; // The caller may log it again.
		return entry.first;
	}

	return convertToUriError(lastCompileResult);
}

Result SnexSession::compileFromSource()
{
	auto content = getUriContent(source->getUri());

	if (content.first)
		return compile(content.second);

	lastCompileResult = Result::fail("Can't resolve " + source->getUri());
	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Diagnostics);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	reportCompilationError(lastCompileResult.getErrorMessage());
	return lastCompileResult;
}

Result SnexSession::compile(const String& sourceText)
{
	auto sourceSnapshot = sourceText;
	auto linkedNamespaces = cd.linkedNamespaces;
	auto sourceLines = cd.sourceLines;
	exportNamespaces.clear();
	UriErrorLogger::SimpleProfiler sp("source compilation");

	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Diagnostics);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	scope.clearDebugMessages();

	jit::Compiler compiler(scope);
	compiler.setContext(cd.context);
	compiler.setUseInterpreter(isUsingInterpreter());
	compiler.setInitialStateTarget(std::exchange(initialState, nullptr));
	compiler.setUriErrorLogger(&errorProvider, getBaseLocation());
	
	try
	{
		UriErrorLogger::SimpleProfiler sp("registering libraries");
#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
		if (sourceLines.empty() && sourceSnapshot.contains("#include"))
		{
			auto status = jit::SourceLibraries::prepareHandwritten(getSourceLibraries(), sourceSnapshot,
				getBaseLocation(), scope.getPreprocessorDefinitions(), &linkedNamespaces, false, &sourceLines);

			if (!status.wasOk())
			{
				// Link errors already refer to the unexpanded input or to a dependency.
				sourceLines.clear();
				if (status.line < 1 && status.charIndex >= 0 && status.uri == getBaseLocation().uri)
				{
					UriLocationBuilder root(sourceText, sourceText);
					root.baseLocation = getBaseLocation();
					status.fillLocation(root.createLocation(status.charIndex));
				}
				throw status;
			}
		}
#endif
		// Reuse the include scan before the SNEX-only node transformers inject root callbacks.
		auto libraries = SnexObjectDatabase::parseIncludes(compiler, cd.numChannels, sourceSnapshot, true, &exportSource);
		Types::SnexObjectDatabase::registerObjects(compiler, cd.numChannels, libraries);
	}
	catch (UriError& e)
	{
		e.processorId = getBaseLocation().processorId;
		if (e.uri.isEmpty())
			e.uri = getBaseLocation().uri;

		if (e.uri == getBaseLocation().uri)
			UriLocationBuilder::mapSourceLine(e, sourceLines);

		lastCompileResult = Result::fail(e.errorMessage);
		errorProvider.logUriError(hise::UriError::SourceType::Compilation, e);
		return lastCompileResult;
	}
	
	compiler.setLinkedNamespaces(linkedNamespaces);
	auto compiledObjects = compiler.compileJitAndInterpreter(sourceSnapshot, cd.numChannels, std::move(sourceLines));
	parameterEnums = compiler.getNamespaceHandler().parameterEnums;
	snexExclusive = compiler.isSnexExclusive();
	usedRuntimeSignatures = compiler.getUsedRuntimeSignatures();
	lastCompileResult = compiler.getCompileResult();

	if (lastCompileResult.wasOk() && compiledObjects.first && compiledObjects.second)
	{
		// The include scan and compiler share preprocessing; scriptnode transformers
		// append callbacks, leaving the parsed namespace prefix at the same offsets.
		if (const int end = compiler.getLinkedNamespaceEnd())
		{
			const auto prefix = compiler.getPreprocessedCode().substring(0, end);

			if (!exportSource.startsWith(prefix))
				return lastCompileResult = Result::fail("Source transformer changed the linked namespace prefix");

			exportNamespaces = prefix;
			exportSource = exportSource.substring(end);
		}

		interpreterObject = compiledObjects.first;
		jitObject = compiledObjects.second;

		

#if SNEX_INTERPRETER_BACKEND
		if (auto* engine = dynamic_cast<interpreter::Engine*>(interpreterObject.getFunctionCollection()))
		{
			setExecutor(engine);
			
			{
				const juce::ScopedLock lock(breakpointLock);
				if (currentInterpreter != nullptr)
					currentInterpreter->setBreakpointChecksEnabled(false);
				currentInterpreter = engine;
				updateBreakpointChecksUnderLock();
			}
			errorProvider.logLocationTree(engine->getLocationTree(), sendNotificationAsync);
			refreshBreakpointAttachments();
		}
#endif
	}

	if (lastCompileResult.wasOk())
	{
		jit::ComplexType::Ptr compiledClass;
		auto instanceId = source->getInstanceId();

		if (instanceId.isValid())
		{
			auto classId = NamespacedIdentifier(instanceId);
			compiledClass = compiler.getComplexType(classId);

			for (const auto& templateType : compiler.getNamespaceHandler().getTemplateClassTypes())
			{
				if (templateType.id.id != classId)
					continue;

				int voiceAmount = 1;

				if (auto ph = scope.getPolyHandler())
					if (ph->isEnabled())
						voiceAmount = NUM_POLYPHONIC_VOICES;

				// Only use instances created while compiling the source. Instantiating a new class here
				// would run template passes after the compiler's temporary scopes have been released.
				compiledClass = compiler.getNamespaceHandler().getExistingTemplateInstantiation(
					classId, { jit::TemplateParameter(voiceAmount) });
				break;
			}
		}

		mainClassType = compiledClass;
		refreshCallables();

		for (auto bl : backendListeners)
		{
			if (bl != nullptr)
				bl->postCompileCallback();
		}
	}
	else
	{
		bool hasCompilerError = false;

		for (const auto& entry : errorProvider.getErrorList(hise::UriError::Compilation))
			if (entry.first.errorType == hise::UriError::Error)
				hasCompilerError = true;

		if (!hasCompilerError)
			reportCompilationError(lastCompileResult.getErrorMessage(), compiler.getUriLocationBuilder());
	}

	return lastCompileResult;
}

std::pair<SnexSession::AttachState, hise::UriBreakpoint> SnexSession::attachBreakpoint(const hise::UriBreakpoint& bp)
{
#if SNEX_INTERPRETER_BACKEND
	ReferenceCountedObjectPtr<interpreter::Engine> engine;
	Array<hise::UriBreakpoint> requested;
	{
		const juce::ScopedLock lock(breakpointLock);
		engine = currentInterpreter;
		requested = requestedBreakpoints;
	}

	if (engine != nullptr && bp.expression == "true" && bp.breakOnHit)
	{
		if (auto* statement = engine->resolveBreakpoint(bp))
		{
			for (const auto& existing : requested)
			{
				if (existing.matches(bp))
					continue;

				if (engine->resolveBreakpoint(existing) == statement)
					return { AttachState::Duplicate, bp };
			}

			auto resolved = bp;
			resolved.fillLocation(statement->locationBuilder->createLocation((int)statement->astNode[interpreter::AstIds::charIndex]));
			return { AttachState::OK, resolved };
		}
	}
#endif
	return { AttachState::Unresolved, bp };
}

void SnexSession::onUriBreakpointChange(const hise::UriBreakpoint& bp, UriBreakpointListener::ChangeType changeType)
{
	if (changeType == UriBreakpointListener::ChangeType::AttachStateChange)
		return;

	const juce::ScopedLock lock(breakpointLock);

	for (int i = requestedBreakpoints.size(); --i >= 0;)
		if (requestedBreakpoints.getReference(i).matches(bp))
			requestedBreakpoints.remove(i);

	if (changeType != UriBreakpointListener::ChangeType::Removed)
		requestedBreakpoints.add(bp);

#if SNEX_INTERPRETER_BACKEND
	updateBreakpointChecksUnderLock();
#endif
}

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
void SnexSession::replaceSourceBreakpoints(const String& uri, const Array<hise::UriBreakpoint>& breakpoints)
{
	const juce::ScopedLock lock(breakpointLock);

	for (int i = sourceBreakpoints.size(); --i >= 0;)
		if (sourceBreakpoints.getReference(i).uri == uri)
			sourceBreakpoints.remove(i);

	for (auto bp : breakpoints)
	{
		bp.processorId = getUriProcessorId();
		bp.uri = uri;
		sourceBreakpoints.add(bp);
	}

#if SNEX_INTERPRETER_BACKEND
	updateBreakpointChecksUnderLock();
#endif
}
#endif

void SnexSession::onBreakpointClear()
{
	const juce::ScopedLock lock(breakpointLock);
	requestedBreakpoints.clear();
#if SNEX_INTERPRETER_BACKEND
	updateBreakpointChecksUnderLock();
#endif
}

void SnexSession::refreshBreakpointAttachments()
{
	WeakReference<SnexSession> weakThis(this);
	MessageManager::callAsync([weakThis]()
	{
		if (auto* session = weakThis.get())
		{
			auto breakpoints = session->resetAttachmentAndCreateBreakpointList();

			for (const auto& bp : breakpoints)
				session->setBreakpointState(session->attachBreakpoint(bp), sendNotificationSync);
		}
	});
}

#if SNEX_INTERPRETER_BACKEND
void SnexSession::updateBreakpointChecksUnderLock()
{
	if (currentInterpreter == nullptr)
		return;

	const bool active = isUsingInterpreter() && getThreadRunner(false) != nullptr;
	Array<hise::UriBreakpoint> combined;
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (active && !sourceBreakpoints.isEmpty())
	{
		combined = requestedBreakpoints;
		combined.addArray(sourceBreakpoints);
	}
#endif
	const auto& requests = active && combined.isEmpty() ? requestedBreakpoints : combined;
	const bool hasTargets = currentInterpreter->queueBreakpointUpdate(requests);
	currentInterpreter->setBreakpointChecksEnabled(hasTargets);
}

#endif



std::map<Identifier, Callable> SnexSession::getCallables()
{
	std::map<Identifier, Callable> map;

	for (auto f : interpreterObject.getFunctionIds())
	{
		if (f.isInGlobalNamespace())
		{
			auto fi = interpreterObject[f];
			auto ji = jitObject[f];

			auto fToUse = isUsingInterpreter() ? fi : ji;

			auto scriptnodeCallback = ScriptnodeCallbacks::getCallbackId(fi.id);

			if(scriptnodeCallback != ScriptnodeCallbacks::OptionalOffset &&
			   scriptnodeCallback != ScriptnodeCallbacks::ResetFunction)
				continue;

			jassert(fi.isResolved() && ji.isResolved());

			auto isFloatBlock = [](const jit::TypeInfo& type)
			{
				return type == Types::ID::Block ||
					(type.isComplexType() && type.getComplexType()->getActualTypeString() == "dyn<float>");
			};

			if (fi.args.size() > Callable::NumMaxArguments ||
				fi.returnType.isComplexType() || isFloatBlock(fi.returnType))
			{
				// Complex returns need an ownership contract before becoming a HiseScript var.
				continue;
			}

			Callable cb;

			std::vector<Types::ID> argTypes;

			bool hasComplexArgs = false;

			for (auto a : fi.args)
			{
				auto t = isFloatBlock(a.typeInfo) ? Types::ID::Block : a.typeInfo.getType();

				hasComplexArgs |= t == Types::ID::Pointer;

				argTypes.push_back(t);
				cb.addArgs(t);
			}

			

			if (hasComplexArgs)
				continue;
			
			cb.returnType = fi.returnType.getType();

			WeakReference<SnexSession> weakSession(this);

			cb.callback = [argTypes, fToUse, weakSession](const var::NativeFunctionArgs& a)
			{
				try
				{
					VariableStorage args[Callable::NumMaxArguments];
					block blockViews[Callable::NumMaxArguments];

					for (int i = 0; i < a.numArguments; i++)
					{
						if (argTypes[i] == Types::ID::Block)
						{
							if (auto buffer = a.arguments[i].getBuffer())
							{
								blockViews[i] = block(buffer->begin(), buffer->size);
								args[i].set(&blockViews[i], sizeof(block));
							}
							else
								throw UriError::fail("SNEX callback expects a Buffer at argument " + String(i + 1));
						}
						else
							args[i] = VariableStorage(argTypes[i], a.arguments[i]);
					}

					if (fToUse.returnType == Types::ID::Void)
					{
						fToUse.callVoidDynamic(args, a.numArguments);
						return var();
					}
					else
					{
						return fToUse.callDynamic(args, a.numArguments).toVar();
					}
				}
				catch (snex::interpreter::Engine::CallError& e)
				{
					if (auto* session = weakSession.get())
						session->errorProvider.logUriError(UriErrorLogger::SourceType::Runtime, e.e);
					return var();
				}
			};

			map[fi.id.id] = cb;
		}
	}

	return map;
}

void SnexSession::checkRealtimeSafety(Diagnostics::Report::Ptr report)
{
	if (report != nullptr && !runtimeCallables.empty())
		Diagnostics::checkRealtimeSafety(report, runtimeCallables);
}



void SnexSession::reportCompilationError(const String& message, UriLocationBuilder::Ptr locations)
{
	hise::UriError error;
	error.errorType = hise::UriError::ErrorType::Error;
	error.errorMessage = message;
	error.fillLocation(getBaseLocation());
	error.line = 1;
	error.col = 1;

	if (message.startsWith("Line"))
	{
		error.line = message.fromFirstOccurrenceOf("Line", false, false).getIntValue();

		if (message.contains("("))
			error.col = message.fromFirstOccurrenceOf("(", false, false).getIntValue();

		if (message.contains(":"))
			error.errorMessage = message.fromFirstOccurrenceOf(":", false, false).trim();
	}

	if (locations != nullptr)
		error.fillLocation(locations->createLocationFromLineAndCol(error.line, error.col));

	errorProvider.logUriError(hise::UriError::SourceType::Compilation, error);
}

} // namespace snex
