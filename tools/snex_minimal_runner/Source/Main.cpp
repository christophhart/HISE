#include "../JuceLibraryCode/JuceHeader.h"
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

#if HISE_INCLUDE_SNEX || !HISE_MINIMAL_SNEX_RUNTIME
#error This target must contain only the minimal SNEX runtime.
#endif

using namespace juce;

namespace
{
using Type = snex::Types::ID;

int fail(int status, const String& message)
{
	std::cerr << message << '\n';
	return status;
}

/** Dispatch only the scalar CLI ABI, without compiler-owned FunctionData. */
template <typename R, typename... Args>
void invoke(void* address, const Array<snex::VariableStorage>& values, Args... args)
{
	if (values.size() == sizeof...(Args))
	{
		auto function = reinterpret_cast<R (*)(Args...)>(address);
		if constexpr (std::is_void_v<R>)
		{
			function(args...);
			std::cout << "test() executed OK\n";
		}
		else
		{
			snex::VariableStorage result(function(args...));
			std::cout << "Result: " << snex::Types::Helpers::getCppValueString(result) << '\n';
		}
		return;
	}

	if constexpr (sizeof...(Args) < 3)
	{
		const auto& value = values[(int)sizeof...(Args)];
		switch (value.getType())
		{
		case Type::Integer: invoke<R>(address, values, args..., (int)value); break;
		case Type::Float: invoke<R>(address, values, args..., (float)value); break;
		case Type::Double: invoke<R>(address, values, args..., (double)value); break;
		default: jassertfalse; break;
		}
	}
}

bool parseArgument(String text, Type expected, snex::VariableStorage& value)
{
	text = text.trim();
	if (text.isEmpty())
		return false;

	auto type = snex::Types::Helpers::getTypeFromStringValue(text);
	if (type != expected)
		return false;

	if (type == Type::Float && text.endsWithIgnoreCase("f"))
		text = text.dropLastCharacters(1);

	const auto* start = text.toRawUTF8();
	char* end = nullptr;
	errno = 0;
	if (type == Type::Integer)
	{
		auto number = std::strtoll(start, &end, 10);
		if (errno != 0 || end == start || *end != 0
			|| number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max())
			return false;
		value = snex::VariableStorage((int)number);
	}
	else
	{
		auto number = std::strtod(start, &end);
		if (errno != 0 || end == start || *end != 0 || !std::isfinite(number))
			return false;
		if (type == Type::Float)
		{
			if (!std::isfinite((float)number))
				return false;
			value = snex::VariableStorage((float)number);
		}
		else
			value = snex::VariableStorage(number);
	}
	return true;
}

int run(const StringArray& tokens)
{
	String fileName, entry, arguments, sourceName, channelText, loweringName;
	StringArray seen;
	if (tokens.isEmpty() || tokens[0] != "--run")
		return fail(2, "Use --run --file:file.snob [--entry:test] [--args:4] [--channels:2] [--source:file]");

	for (int i = 1; i < tokens.size(); ++i)
	{
		auto key = tokens[i].upToFirstOccurrenceOf(":", false, false);
		auto value = tokens[i].fromFirstOccurrenceOf(":", false, false).trim();
		if (!tokens[i].containsChar(':') || seen.contains(key))
			return fail(2, "Invalid or repeated option: " + tokens[i]);
		seen.add(key);
		if (key == "--file") fileName = value;
		else if (key == "--entry") entry = value;
		else if (key == "--args") arguments = value;
		else if (key == "--source") sourceName = value;
		else if (key == "--channels") channelText = value;
		else if (key == "--lowering-input") loweringName = value;
		else return fail(2, "Unknown option: " + key);
		if (value.isEmpty() && key != "--args")
			return fail(2, "Missing value: " + key);
	}

	if (!fileName.endsWithIgnoreCase(".snob"))
		return fail(2, "--file must name a .snob artifact");

	auto file = File::getCurrentWorkingDirectory().getChildFile(fileName);
	using Artifact = snex::mir_runtime::PortableMirArtifact;
	if (file.getSize() > (int64)(52 + Artifact::maxMetadataBytes + Artifact::maxCompressedBytes))
		return fail(1, "SNOB file exceeds its size limit");
	MemoryBlock artifact;
	if (!file.existsAsFile() || !file.loadFileAsData(artifact))
		return fail(2, "Cannot read artifact: " + file.getFullPathName());

	using namespace snex::mir_runtime;
	PortableMirArtifact::Metadata header;
	MemoryBlock binary;
	if (auto result = PortableMirArtifact::read(artifact, header, binary); result.failed())
		return fail(1, result.getErrorMessage());

	int channels = (int)header.numChannels;
	if (seen.contains("--channels"))
	{
		if (!channelText.containsOnly("0123456789") || channelText.getLargeIntValue() < 1
			|| channelText.getLargeIntValue() > std::numeric_limits<int>::max())
			return fail(2, "Invalid channel capacity");
		channels = channelText.getIntValue();
	}
	if (seen.contains("--source"))
	{
		auto source = File::getCurrentWorkingDirectory().getChildFile(sourceName);
		if (!source.existsAsFile() || PortableMirArtifact::hashSource(source.loadFileAsString()) != header.sourceHash)
			return fail(1, "SNOB source hash mismatch: " + source.getFullPathName());
	}

	if (entry.isEmpty())
		for (const auto& function : header.functions)
			if (function.id == "test" || (function.id == "main" && entry.isEmpty()))
				entry = function.id;

	String signature;
	for (const auto& function : header.functions)
		if (function.id == entry)
			signature = function.signature;
	if (signature.isEmpty())
		return fail(1, "Cannot find SNOB entry: " + entry);

	// Reject malformed or non-scalar signatures before using the lightweight descriptor.
	auto scalarType = [](const String& name)
	{
		if (name == "int") return Type::Integer;
		if (name == "float") return Type::Float;
		if (name == "double") return Type::Double;
		return Type::Dynamic;
	};
	if (!signature.containsChar('(') || !signature.endsWithChar(')'))
		return fail(1, "Unsupported SNOB entry signature: " + signature);
	auto returnName = signature.upToFirstOccurrenceOf("(", false, false);
	snex::Callable::Signature callable;
	callable.returnType = returnName == "void" ? Type::Void : scalarType(returnName);
	auto argumentText = signature.fromFirstOccurrenceOf("(", false, false).dropLastCharacters(1);
	auto argumentTypes = StringArray::fromTokens(argumentText, ",", "");
	if (argumentText.isEmpty())
		argumentTypes.clear();
	if (!callable || argumentTypes.size() > snex::Callable::NumMaxArguments)
		return fail(1, "Unsupported SNOB entry signature: " + signature);
	for (int i = 0; i < argumentTypes.size(); ++i)
	{
		callable.args[i] = scalarType(argumentTypes[i]);
		if (callable.args[i] == Type::Dynamic)
			return fail(1, "Unsupported SNOB entry signature: " + signature);
	}

	auto strings = StringArray::fromTokens(arguments, ",", "");
	if (arguments.isEmpty())
		strings.clear();
	if (strings.size() != callable.getNumArgs())
		return fail(2, "SNOB argument count does not match " + signature);
	Array<snex::VariableStorage> values;
	for (int i = 0; i < strings.size(); ++i)
	{
		snex::VariableStorage value;
		if (!parseArgument(strings[i], callable.args[i], value))
			return fail(2, "SNOB argument type or value does not match " + signature);
		values.add(value);
	}

	PortableMirRuntime runtime;
	if (loweringName.isNotEmpty())
	{
		// Explicit trusted M1 test fixture. Never interpreted as a .snob v2 artifact.
		auto snapshotFile = File::getCurrentWorkingDirectory().getChildFile(loweringName);
		if (!snapshotFile.existsAsFile() || snapshotFile.getSize() > 32 * 1024 * 1024)
			return fail(2, "Cannot read bounded M1 test snapshot");
		MemoryBlock bytes;
		if (!snapshotFile.loadFileAsData(bytes)) return fail(2, "Cannot read M1 test snapshot");
		try
		{
			auto snapshot = ValueTree::readFromData(bytes.getData(), bytes.getSize());
			auto input = snex::mir::LoweringInput::fromTestSnapshot(snapshot);
			String actualMir;
			auto expectedMir = snapshot["ExpectedMir"].toString();
			if (expectedMir.isEmpty()) return fail(1, "M1 snapshot has no MIR comparison baseline");
			if (auto result = runtime.loadLoweringInputForTesting(input, header, channels, actualMir, expectedMir);
				result.failed()) return fail(1, result.getErrorMessage());
		}
		catch (const String& error)
		{
			return fail(1, error);
		}
	}
	else if (auto result = runtime.load(artifact, channels); result.failed())
		return fail(1, result.getErrorMessage());
	auto address = runtime.findFunction(entry);
	if (address == nullptr)
		return fail(1, "Cannot resolve SNOB entry: " + entry);

	switch (callable.returnType)
	{
	case Type::Integer: invoke<int>(address, values); break;
	case Type::Float: invoke<float>(address, values); break;
	case Type::Double: invoke<double>(address, values); break;
	case Type::Void: invoke<void>(address, values); break;
	default: return fail(1, "Unsupported SNOB return type");
	}
	return 0;
}
}

int main(int argc, char* argv[])
{
	StringArray tokens;
	for (int i = 1; i < argc; ++i)
		tokens.add(String::fromUTF8(argv[i]));
	return run(tokens);
}
