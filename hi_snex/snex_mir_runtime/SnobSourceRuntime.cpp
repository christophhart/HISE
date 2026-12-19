// Included by PortableMirRuntime.cpp inside snex::mir_runtime.
struct PortableMirRuntime::State
{
	PortableMirArtifact::Metadata metadata;
	std::map<String, void*> functions;
	SnexCallableObjectBase::RuntimeCallableList callbacks;
	jit::GlobalScope scope;
	ReferenceCountedArray<jit::FunctionClass> classes;
	jit::JitObject object;
};

struct PortableMirRuntime::Helpers
{
	using Metadata = PortableMirArtifact::Metadata;

	static Result checkHeader(const Metadata& m, int capacity)
	{
		if (capacity <= 0 || m.numChannels != (uint32)capacity)
			return Result::fail("SNOB channel capacity mismatch");
		if (m.abiVersion != 1)
			return Result::fail("SNOB callback ABI version mismatch");
		for (const auto& p : m.parameters)
		{
			int matches = 0;
			for (const auto& f : m.functions)
				if (f.id == "setParameter" + String(p.index) && f.abiSignature == "void(double)")
					++matches;
			if (matches != 1)
				return Result::fail("Expected one SNOB parameter callback for " + p.getId());
		}
		return Result::ok();
	}

	static Result checkInterface(const Metadata& expected, const Metadata& actual)
	{
		const auto& a = expected.nodeProperties;
		const auto& b = actual.nodeProperties;
#define CHECK_PROPERTY(field) if (a.field != b.field) return Result::fail("SNOB specialization changed " #field);
		CHECK_PROPERTY(isModNode)
		CHECK_PROPERTY(isPolyphonic)
		CHECK_PROPERTY(hasTail)
		CHECK_PROPERTY(isSuspendedOnSilence)
		CHECK_PROPERTY(getFixChannelAmount)
		CHECK_PROPERTY(isProcessingHiseEvent)
		CHECK_PROPERTY(isNormalisedModulation)
#undef CHECK_PROPERTY
		for (size_t i = 0; i < std::size(a.externalDataSlots); ++i)
			if (a.externalDataSlots[i] != b.externalDataSlots[i])
				return Result::fail("SNOB specialization changed external data slots for type " + String((int)i));

		// Parameter metadata lives only in the header. Check its bindings along with all exported roots.
		std::set<std::pair<String, String>> signatures;
		for (const auto& f : actual.functions)
			signatures.emplace(f.id, f.abiSignature);
		for (const auto& f : expected.functions)
			if (!signatures.erase({ f.id, f.abiSignature }))
				return Result::fail("Missing or changed SNOB function: " + f.id + " " + f.abiSignature);
		if (!signatures.empty())
			return Result::fail("Unexpected SNOB function: " + signatures.begin()->first);
		if (actual.functions.size() != expected.functions.size())
			return Result::fail("Ambiguous SNOB function signature");
		return Result::ok();
	}
};

PortableMirRuntime::PortableMirRuntime() = default;
PortableMirRuntime::~PortableMirRuntime() = default;

std::pair<Result, PortableMirArtifact::Metadata> PortableMirRuntime::parseMetadata(const MemoryBlock& artifact,
                                                                                 int channelCapacity)
{
	PortableMirArtifact::Metadata metadata;
	auto result = PortableMirArtifact::readMetadata(artifact, metadata);
	if (result.wasOk())
		result = Helpers::checkHeader(metadata, channelCapacity);
	if (result.failed())
		return { result, {} };
	return { result, std::move(metadata) };
}

Result PortableMirRuntime::validate(const MemoryBlock& artifact, int channelCapacity,
                                    PortableMirArtifact::Metadata* output)
{
	PortableMirArtifact::Metadata metadata;
	MemoryBlock payload;
	if (auto r = PortableMirArtifact::read(artifact, metadata, payload); r.failed())
		return r;
	auto result = Helpers::checkHeader(metadata, channelCapacity);
	if (result.wasOk() && output != nullptr)
		*output = std::move(metadata);
	return result;
}

Result PortableMirRuntime::load(const MemoryBlock& artifact, int channelCapacity)
{
	return load(artifact, channelCapacity, {});
}

Result PortableMirRuntime::load(const MemoryBlock& artifact, int channelCapacity,
                                const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables)
{
	auto next = std::make_unique<State>();
	auto& m = next->metadata;
	MemoryBlock payload;
	if (auto r = PortableMirArtifact::read(artifact, m, payload); r.failed())
		return r;
	if (auto r = Helpers::checkHeader(m, channelCapacity); r.failed())
		return r;

	const auto* bytes = static_cast<const char*>(payload.getData());
	jit::Preprocessor::PreparedSource prepared;
	prepared.code = String::fromUTF8(bytes, (int)payload.getSize());
	prepared.libraries = m.includedLibraries;
	prepared.runtimeIds = m.runtimePreprocessors;
	auto values = m.preprocessors.clone();
	for (const auto& id : prepared.runtimeIds)
		if (runtimeDefinitions.hasProperty(Identifier(id)))
			values.getDynamicObject()->setProperty(Identifier(id), runtimeDefinitions[Identifier(id)]);
	String specialized;
	StringArray libraries;
	if (auto r = prepared.specialize(values, specialized, libraries); r.failed())
		return r;

	for (const auto& requirement : m.callbacks)
	{
		// Even when the producer strips debug calls, the local parser needs their signatures
		// before the optimizer can remove the calls and their argument expressions.
		if (requirement.isDebugCall && m.optimizations.contains(jit::OptimizationIds::NoDebugCalls))
		{
			SnexCallableObjectBase::RuntimeCallable stub;
			stub.classId = Identifier(requirement.id.upToFirstOccurrenceOf("::", false, false));
			stub.methodName = Identifier(requirement.id.fromFirstOccurrenceOf("::", false, false));
			stub.isDebugCall = true;
			const auto signature = Callable::parseSignature("void" +
			    requirement.signature.fromFirstOccurrenceOf("(", true, false));
			if (!signature || signature.getFunctionSignature(stub.methodName) != requirement.signature)
				return Result::fail("Invalid debug callback: " + requirement.id);
			stub.callback.fillSignature(signature);
			stub.callback.callback = [](const var::NativeFunctionArgs&) -> var { return {}; };
			next->callbacks.push_back(stub);
			continue;
		}
		const SnexCallableObjectBase::RuntimeCallable* match = nullptr;
		for (const auto& cb : runtimeCallables)
			if (cb.classId.toString() + "::" + cb.methodName.toString() == requirement.id)
			{
				if (match || cb.isDebugCall != requirement.isDebugCall ||
				    cb.callback.toSignature().getFunctionSignature(cb.methodName) != requirement.signature)
					return Result::fail("Ambiguous or mismatched SNOB callback: " + requirement.id);
				match = &cb;
			}
		if (!match)
			return Result::fail("Missing SNOB callback: " + requirement.id);
		next->callbacks.push_back(*match);
	}

	try
	{
		for (const auto& id : m.optimizations)
			next->scope.addOptimization(id);
		if (!enableDebugCalls)
			next->scope.addOptimization(jit::OptimizationIds::NoDebugCalls);
		next->classes = next->scope.addRuntimeCallables(next->callbacks);
		jit::Compiler compiler(next->scope);
		compiler.setUseInterpreter(false);
		compiler.setMirDumpTarget(mirDump);
		auto resolved = Types::SnexObjectDatabase::resolveLibraries(compiler, channelCapacity, libraries);
		Types::SnexObjectDatabase::registerObjects(compiler, channelCapacity, resolved);
		next->object = compiler.compilePreprocessedCode(specialized);
		if (auto r = compiler.getCompileResult(); r.failed())
			return r;
		PortableMirArtifact::Metadata actual;
		if (auto r = describeSource(next->object, actual, &next->functions); r.failed())
			return r;
		if (auto r = Helpers::checkInterface(m, actual); r.failed())
			return r;
		// Bind only locally generated labels and addresses, never exporter-supplied labels.
		m.functions = std::move(actual.functions);
		if (astDump != nullptr)
			*astDump = compiler.getAST().toXmlString();
		state = std::move(next);
		return Result::ok();
	}
	catch (const UriError& e)
	{
		return Result::fail(e.toMessageWithLocation());
	}
	catch (const String& e)
	{
		return Result::fail(e);
	}
}
