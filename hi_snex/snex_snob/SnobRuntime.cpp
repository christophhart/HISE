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
namespace snob
{
using namespace juce;
using namespace hise;

struct Runtime::State
{
	// The module fixes the compiler, target ABI and native catalogue. Dynamic providers and
	// host imports bypass this registry. Compare actual inputs, not filenames or source hashes.
	struct Key
	{
		MemoryBlock payload;
		String specialized;
		StringArray definitions, libraries, optimizations;
		std::map<String, StringArray> parameterEnums;
		int channels = 0;

		bool operator==(const Key& other) const
		{
			return channels == other.channels && payload == other.payload && specialized == other.specialized
			    && definitions == other.definitions && libraries == other.libraries
			    && optimizations == other.optimizations && parameterEnums == other.parameterEnums;
		}
	};

	struct Slot
	{
		explicit Slot(Key k) : key(std::move(k)) {}
		const Key key;
		std::mutex publication;
		Program program;
	};

	static std::shared_ptr<Slot> acquire(Key key)
	{
		// Only load threads enter here. Keep no source, code or instance alive between owners.
		static std::mutex guard;
		static std::vector<std::weak_ptr<Slot>> slots;
		std::lock_guard<std::mutex> lock(guard);
		slots.erase(std::remove_if(slots.begin(), slots.end(), [](const auto& s) { return s.expired(); }),
		            slots.end());
		for (const auto& weak : slots)
			if (auto live = weak.lock())
				if (live->key == key)
					return live;
		auto fresh = std::make_shared<Slot>(std::move(key));
		slots.push_back(fresh);
		return fresh;
	}

	std::shared_ptr<Slot> slot;
	bool reused = false;
	Artifact::Metadata metadata;
	std::map<String, BoundFunction> functions;
	SnexCallableObjectBase::RuntimeCallableList callbacks;
	jit::GlobalScope scope;
	ReferenceCountedArray<jit::FunctionClass> classes;
	jit::JitObject object;
};

struct Runtime::Helpers
{
	using Metadata = Artifact::Metadata;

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

	static Result checkInterface(const Metadata& expected, const Metadata& actual, bool voicePair = false)
	{
		const auto& a = expected.nodeProperties;
		const auto& b = actual.nodeProperties;
#define CHECK_PROPERTY(field) if (a.field != b.field) return Result::fail("SNOB specialization changed " #field);
		CHECK_PROPERTY(isModNode)
		if (!voicePair)
		{
			CHECK_PROPERTY(isPolyphonic)
		}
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

	static Result bind(State& candidate)
	{
		Artifact::Metadata actual;
		if (auto r = describeSource(candidate.object, actual, &candidate.functions); r.failed())
			return r;
		if (auto r = checkInterface(candidate.metadata, actual); r.failed())
			return r;
		// Use only locally generated labels and addresses, never exporter-supplied labels.
		candidate.metadata.functions = std::move(actual.functions);
		return Result::ok();
	}
};

Result Runtime::checkMetadata(const Artifact::Metadata& metadata, int channelCapacity)
{
	return Helpers::checkHeader(metadata, channelCapacity);
}

Result Runtime::checkVoicePair(const Artifact::Metadata& mono, const Artifact::Metadata& poly)
{
	if (mono.nodeProperties.isPolyphonic || !poly.nodeProperties.isPolyphonic)
		return Result::fail("Expected mono and polyphonic SNOB variants");
	if (mono.numChannels != poly.numChannels)
		return Result::fail("SNOB variants have different channel counts");
	if (mono.parameterUnits != poly.parameterUnits || mono.parameterEnums != poly.parameterEnums ||
	    mono.parameters.size() != poly.parameters.size() ||
	    (!mono.parameters.empty() && scriptnode::parameter::encoder(mono.parameters).writeItems() !=
	                                  scriptnode::parameter::encoder(poly.parameters).writeItems()))
		return Result::fail("SNOB variants have different parameter definitions");

	return Helpers::checkInterface(mono, poly, true);
}

Runtime::Runtime() = default;
Runtime::~Runtime() = default;

std::pair<Result, Artifact::Metadata> Runtime::parseMetadata(const MemoryBlock& artifact,
                                                                                 int channelCapacity)
{
	Artifact::Metadata metadata;
	auto result = Artifact::readMetadata(artifact, metadata);
	if (result.wasOk())
		result = Helpers::checkHeader(metadata, channelCapacity);
	if (result.failed())
		return { result, {} };
	return { result, std::move(metadata) };
}

Result Runtime::validate(const MemoryBlock& artifact, int channelCapacity,
                                    Artifact::Metadata* output)
{
	Artifact::Metadata metadata;
	MemoryBlock payload;
	if (auto r = Artifact::read(artifact, metadata, payload); r.failed())
		return r;
	auto result = Helpers::checkHeader(metadata, channelCapacity);
	if (result.wasOk() && output != nullptr)
		*output = std::move(metadata);
	return result;
}

bool Runtime::didReuseProgram() const
{
	return state && state->reused;
}

void Runtime::clear()
{
	state.reset();
}

Runtime::ProgramMemory Runtime::getProgramMemory() const
{
	return state != nullptr ? measureProgram(state->object) : ProgramMemory{};
}

Result Runtime::instantiate(Runtime& destination) const
{
	if (!state || this == &destination)
		return Result::fail("Expected a loaded source and a distinct destination");

	auto next = std::make_unique<State>();
	if (auto r = state->object.instantiate(next->object); r.failed())
		return r;

	// Never copy a producer's live callback list, scope, or resolved addresses.
	next->slot = state->slot;
	next->metadata = state->metadata;
	next->metadata.preprocessors = state->metadata.preprocessors.clone();
	if (auto r = Helpers::bind(*next); r.failed())
		return r;
	destination.state = std::move(next);
	return Result::ok();
}

Result Runtime::load(const MemoryBlock& artifact, int channelCapacity)
{
	return load(artifact, channelCapacity, {});
}

Result Runtime::load(const MemoryBlock& artifact, int channelCapacity,
                                const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables)
{
	auto* capture = std::exchange(initialState, nullptr);
	auto next = std::make_unique<State>();
	auto& m = next->metadata;
	MemoryBlock payload;
	if (auto r = Artifact::read(artifact, m, payload); r.failed())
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
	StringArray libraries, definitions;
	if (auto r = prepared.specialize(values, specialized, libraries, &definitions); r.failed())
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
		next->scope.projectNodes = projectNodes;
		next->classes = next->scope.addRuntimeCallables(next->callbacks);

		// Dump and sequential replay requests need the compiler's own capture path. Even stripped
		// host declarations are conservative misses here; no host registrations enter a slot.
		std::unique_lock<std::mutex> publishing;
		if (reuseEnabled && !projectNodes && m.projectDependencies.isEmpty() && m.callbacks.empty()
		    && !capture && !astDump && !mirDump)
		{
			State::Key key;
			key.payload = std::move(payload);
			key.specialized = specialized;
			key.channels = channelCapacity;
			key.libraries = libraries;
			key.parameterEnums = m.parameterEnums;
			key.optimizations = next->scope.getOptimizationPassList();
			key.definitions = std::move(definitions);
			next->slot = State::acquire(std::move(key));
			// Serialize only misses for the same key. The slot stays unpublished on any failure.
			publishing = std::unique_lock<std::mutex>(next->slot->publication);
			if (auto program = next->slot->program)
			{
				publishing.unlock();
				if (auto r = instantiateProgram(program, next->object); r.failed())
					return r;
				if (auto r = Helpers::bind(*next); r.failed())
					return r;
				next->reused = true;
				state = std::move(next);
				return Result::ok();
			}
		}
		jit::Compiler compiler(next->scope);
		compiler.setUseInterpreter(false);
		compiler.setMirDumpTarget(mirDump);
		compiler.setInitialStateTarget(capture);
		auto resolved = Types::SnexObjectDatabase::resolveLibraries(compiler, channelCapacity, libraries);
		Types::SnexObjectDatabase::registerObjects(compiler, channelCapacity, resolved);
		compiler.getNamespaceHandler().parameterEnums = m.parameterEnums;
		next->object = compiler.compilePreprocessedCode(specialized);
		if (auto r = compiler.getCompileResult(); r.failed())
			return r;
		if (auto r = Helpers::bind(*next); r.failed())
			return r;
		if (astDump != nullptr)
			*astDump = compiler.getAST().toXmlString();
		if (next->slot)
		{
			auto program = shareableProgram(next->object);
			next->slot->program = program;
			publishing.unlock();
			if (!program)
				next->slot.reset();
		}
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

Runtime::BoundFunction Runtime::findFunction(const String& name) const
{
	if (state != nullptr)
	{
		const Artifact::ExportedFunction* match = nullptr;
		for (const auto& function : state->metadata.functions)
			if (function.id == name)
			{
				if (match != nullptr)
					return {}; // An overloaded entry needs an explicit signature API.
				match = &function;
			}

		if (match != nullptr)
		{
			auto it = state->functions.find(match->mirName);
			if (it != state->functions.end())
				return it->second;
		}
	}

	return {};
}

Runtime::BoundFunction Runtime::findFunction(const String& name, const String& abiSignature) const
{
	if (state == nullptr || abiSignature.isEmpty())
		return {};

	const Artifact::ExportedFunction* match = nullptr;
	for (const auto& function : state->metadata.functions)
		if (function.id == name && function.abiSignature == abiSignature)
		{
			if (match != nullptr)
				return {};
			match = &function;
		}

	if (match != nullptr)
	{
		auto it = state->functions.find(match->mirName);
		if (it != state->functions.end())
			return it->second;
	}

	return {};
}

const Artifact::Metadata* Runtime::getMetadata() const
{
	return state != nullptr ? &state->metadata : nullptr;
}



Expression::Expression(const MemoryBlock& snobData, const UriLocation& baseLocation, UriErrorLogger* logger) :
	ExpressionBase(baseLocation)
{
	auto ok = rt.validate(snobData, 1);

	if (!ok.wasOk() && logger != nullptr)
	{
		auto e = UriError::fromResult(ok, nullptr);
		e.fillLocation(baseLocation);
		logger->logUriError(UriError::SourceType::Compilation, e);
		return;
	}

	ok = rt.load(snobData, 1);

	if (!ok.wasOk() && logger != nullptr)
	{
		auto e = UriError::fromResult(ok, nullptr);
		e.fillLocation(baseLocation);
		logger->logUriError(UriError::SourceType::Compilation, e);
		return;
	}

	getFunction = rt.findFunction("get", "double(double)");
	if (getFunction)
	{
		valueType = Types::ID::Double;
		return;
	}

	getFunction = rt.findFunction("get", "float(float,float)");
	processFunction = rt.findFunction("process", "void(dyn<float>*,float)");
	if (getFunction && processFunction)
		valueType = Types::ID::Float;
	else
	{
		getFunction = {};
		processFunction = {};
	}
}

double Expression::getValueUnchecked(double input) const
{
	return getFunction.call<double>(input);
}

float Expression::getFloatValueWithInputUnchecked(float input, float value) const
{
	return getFunction.call<float>(input, value);
}

void Expression::processUnchecked(dyn<float>& data, float value) const
{
	processFunction.call<void>(static_cast<void*>(&data), value);
}

bool Expression::isValid() const { return getFunction != nullptr; }

#if !HISE_HEADLESS_SNEX_COMPILER
std::pair<Result, MemoryBlock> Expression::exportSnob(const String& expression, Types::ID valueType)
{
	juce::String code = wrapInFunctionCall(expression, valueType);

	GlobalScope memory;

	for (auto s : snex::jit::OptimizationIds::Helpers::getAllIds())
		memory.addOptimization(s);

	snex::jit::Compiler c(memory);
	c.setUseInterpreter(false);
	auto object = c.compileJitObject(code);

	auto r = c.getCompileResult();

	if (!r.wasOk())
		return { r, MemoryBlock() };

	const StringArray optimizations;
	const StringArray includedLibraries;
	int numChannels = 1;
	MemoryBlock artifact;
	const SnexCallableObjectBase::RuntimeCallableList runtimeCallables;

	auto ok = Exporter::write(c, object, code, optimizations, includedLibraries, numChannels, artifact, runtimeCallables);

	return { ok, artifact };
}
#endif

} // namespace snob
} // namespace snex
