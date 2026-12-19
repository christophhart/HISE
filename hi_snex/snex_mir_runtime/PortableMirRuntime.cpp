#include "PortableMirRuntime.h"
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

void* PortableMirRuntime::findFunction(const String& name) const
{
	if (state != nullptr)
	{
		const PortableMirArtifact::ExportedFunction* match = nullptr;
		for (const auto& function : state->metadata.functions)
			if (function.id == name)
			{
				if (match != nullptr)
					return nullptr; // An overloaded entry needs an explicit signature API.
				match = &function;
			}

		if (match != nullptr)
		{
			auto it = state->functions.find(match->mirName);
			if (it != state->functions.end())
				return it->second;
		}
	}

	return nullptr;
}

void* PortableMirRuntime::findFunction(const String& name, const String& abiSignature) const
{
	if (state == nullptr || abiSignature.isEmpty())
		return nullptr;

	const PortableMirArtifact::ExportedFunction* match = nullptr;
	for (const auto& function : state->metadata.functions)
		if (function.id == name && function.abiSignature == abiSignature)
		{
			if (match != nullptr)
				return nullptr;
			match = &function;
		}

	if (match != nullptr)
	{
		auto it = state->functions.find(match->mirName);
		if (it != state->functions.end())
			return it->second;
	}

	return nullptr;
}

const PortableMirArtifact::Metadata* PortableMirRuntime::getMetadata() const
{
	return state != nullptr ? &state->metadata : nullptr;
}



PortableMirExpression::PortableMirExpression(const MemoryBlock& snobData, const UriLocation& baseLocation, UriErrorLogger* logger) :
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

	functionPtr = rt.findFunction("get");

	if (auto mt = rt.getMetadata())
	{
		if (!mt->functions.empty())
		{
			auto fd = rt.getMetadata()->functions.front();
			auto sig = Callable::parseSignature(fd.abiSignature);
			valueType = sig.returnType;

			if (valueType == Types::ID::Float)
			{
				processFunctionPtr = rt.findFunction("process");

				if (processFunctionPtr == nullptr)
				{
					functionPtr = nullptr;
					valueType = Types::ID::Void;
				}
			}
		}
	}
}

double PortableMirExpression::getValueUnchecked(double input) const
{
	auto typed = reinterpret_cast<double(*)(double)>(functionPtr);
	return typed(input);
}

float PortableMirExpression::getFloatValueWithInputUnchecked(float input, float value) const
{
	auto typed = reinterpret_cast<float(*)(float, float)>(functionPtr);
	return typed(input, value);
}

void PortableMirExpression::processUnchecked(dyn<float>& data, float value) const
{
	auto typed = reinterpret_cast<void(*)(void*, float)>(processFunctionPtr);
	typed(&data, value);
}

bool PortableMirExpression::isValid() const { return functionPtr != nullptr; }

#if !HISE_HEADLESS_SNEX_COMPILER
std::pair<Result, MemoryBlock> PortableMirExpression::exportSnob(const String& expression, Types::ID valueType)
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

	auto ok = PortableMirExporter::write(c, object, code, optimizations, includedLibraries, numChannels, artifact, runtimeCallables);

	return { ok, artifact };
}
#endif

} // namespace mir_runtime
} // namespace snex
