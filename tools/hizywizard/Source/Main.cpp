#include "../JuceLibraryCode/JuceHeader.h"
#include <iostream>
#include "../../../hi_tools/hi_tools/JavadocBinding.h"

namespace hise
{
namespace hizywizard
{
using namespace juce;

// JSON objects are unordered, arrays are ordered. Never coerce scalar types for comparison.
static Result compare(const var& expected, const var& actual, const String& path)
{
	if (auto* object = expected.getDynamicObject())
	{
		if (auto* other = actual.getDynamicObject())
		{
			for (const auto& entry : object->getProperties())
			{
				auto key = path + "." + entry.name.toString();
				if (!other->hasProperty(entry.name))
					return Result::fail(key + ": missing");
				if (auto r = compare(entry.value, other->getProperty(entry.name), key); r.failed())
					return r;
			}
			for (const auto& entry : other->getProperties())
				if (!object->hasProperty(entry.name))
					return Result::fail(path + "." + entry.name.toString() + ": unexpected");
			return Result::ok();
		}
	}
	else if (expected.isArray())
	{
		if (actual.isArray() && expected.size() == actual.size())
		{
			for (int i = 0; i < expected.size(); ++i)
				if (auto r = compare(expected[i], actual[i], path + "[" + String(i) + "]"); r.failed())
					return r;
			return Result::ok();
		}
	}
	else if (expected.equalsWithSameType(actual))
		return Result::ok();

	return Result::fail(path + ": expected " + JSON::toString(expected, true)
	                    + ", got " + JSON::toString(actual, true));
}

static Result roundTrip(ValidatedJSON& schema, const var& input, ValueTree& restored)
{
	ValueTree tree;
	if (auto r = schema.writeValueTree(tree, input); r.failed())
		return Result::fail("writeValueTree: " + r.getErrorMessage());

	MemoryOutputStream bytes;
	tree.writeToStream(bytes);
	restored = ValueTree::readFromData(bytes.getData(), bytes.getDataSize());
	var output;
	if (auto r = schema.readValueTree(output, restored); r.failed())
		return Result::fail("readValueTree: " + r.getErrorMessage());

	return compare(input, output, "roundTrip");
}

static Result checkView(const var& expected, const ValueTree& restored)
{
	javadoc::Documentation doc(restored);
	if (doc.getDescription() != expected["description"].toString() || doc.getDetails() != expected["details"].toString()
	    || doc.getReturns() != expected["returns"].toString())
		return Result::fail("Documentation prose mismatch");

	auto members = doc.getMembers();
	auto notes = doc.getAdmonitions();
	auto examples = doc.getExamples();
	if (members.size() != expected["members"].size() || notes.size() != expected["admonitions"].size()
	    || examples.size() != expected["examples"].size())
		return Result::fail("Documentation collection size mismatch");
	for (int i = 0; i < members.size(); ++i)
	{
		const auto& m = expected["members"][i];
		javadoc::Documentation::Member found;
		if (!doc.findMember(m["kind"].toString(), m["id"].toString(), found)
		    || found.description != m["description"].toString() || found.details != m["details"].toString()
		    || found.id != members[i].id || found.kind != members[i].kind)
			return Result::fail("Member mismatch at " + String(i));
	}
	for (int i = 0; i < notes.size(); ++i)
	{
		const auto& n = expected["admonitions"][i];
		if (notes[i].kind != n["kind"].toString() || notes[i].title != n["title"].toString()
		    || notes[i].body != n["body"].toString())
			return Result::fail("Admonition mismatch at " + String(i));
	}
	for (int i = 0; i < examples.size(); ++i)
	{
		const auto& e = expected["examples"][i];
		if (examples[i].code != e["code"].toString() || examples[i].language != e["language"].toString())
			return Result::fail("Example mismatch at " + String(i));
	}
	return Result::ok();
}

static Result runParser(const File& file, ValidatedJSON& schema)
{
	var fixture;
	if (auto r = JSON::parse(file.loadFileAsString(), fixture); r.failed())
		return r;
	const auto* input = fixture["input"].getArray();
	const auto* warnings = fixture["warnings"].getArray();
	if (input == nullptr || input->isEmpty() || warnings == nullptr || !fixture["expected"].getDynamicObject())
		return Result::fail("Expected input lines, expected object and warnings array");

	StringArray lines;
	for (const auto& line : *input)
	{
		if (!line.isString() || line.toString().containsAnyOf("\r\n"))
			return Result::fail("Each input entry must be one line of text");
		lines.add(line.toString());
	}

	for (auto newline : { "\n", "\r\n" })
	{
		const auto comment = lines.joinIntoString(newline);
		const auto report = JavadocParser::parse(comment);
		if (auto r = compare(fixture["expected"], report.data, "parsed"); r.failed())
			return r;

		if (warnings->size() != report.findings.size())
			return Result::fail("Expected " + String(warnings->size()) + " warnings, got "
			                    + String(report.findings.size()));

		for (int i = 0; i < warnings->size(); ++i)
		{
			const auto& expected = warnings->getReference(i);
			const auto& finding = report.findings.getReference(i);
			const auto& start = finding.span.start;
			const auto& end = finding.span.end;
			auto token = expected["token"].toString();
			int line = (int)expected["line"];
			if (!expected["line"].isInt() || !expected["token"].isString() || token.isEmpty()
			    || line < 1 || line > lines.size())
				return Result::fail("Invalid warning expectation " + String(i));

			int column = lines[line - 1].indexOf(token) + 1;
			int index = column - 1;
			for (int n = 0; n < line - 1; ++n)
				index += lines[n].length() + String(newline).length();

			if (column == 0 || start.line != line || end.line != line || start.col != column
			    || end.col != column + token.length() || start.charIndex != index
			    || end.charIndex != index + token.length()
			    || finding.warning.charIndex != index || finding.warning.errorType != UriError::Warning
			    || finding.warning.sourceType != UriError::Diagnostics)
				return Result::fail("Expected warning at " + String(line) + ":" + String(column) + " on " + token
				                    + ", got " + String(start.line) + ":" + String(start.col)
				                    + " " + finding.warning.errorMessage);
		}

		ValueTree restored;
		if (auto r = roundTrip(schema, report.data, restored); r.failed())
			return r;
		if (auto r = checkView(fixture["expected"], restored); r.failed())
			return r;
	}
	return Result::ok();
}

#include "Discovery.cpp"
#include "Generate.cpp"
#include "NativeChecks.cpp"
#include "BindingChecks.cpp"
#include "IntegrationChecks.cpp"

static File findTests()
{
	for (auto dir : { File::getCurrentWorkingDirectory(),
	                  File::getSpecialLocation(File::currentExecutableFile).getParentDirectory() })
	{
		for (;;)
		{
			auto project = dir.getChildFile("tools/hizywizard");
			if (project.getChildFile("hizywizard.jucer").existsAsFile())
				return project.getChildFile("tests");
			if (dir.getChildFile("hizywizard.jucer").existsAsFile())
				return dir.getChildFile("tests");
			if (dir == dir.getParentDirectory())
				break;
			dir = dir.getParentDirectory();
		}
	}
	return {};
}

static int run(const String& command)
{
	auto selected = [&](const String& suite) { return command == "--test" || command == "--test:" + suite; };
	if (!selected("parser") && !selected("native") && !selected("discovery") && !selected("generation")
	    && !selected("binding"))
	{
		std::cerr << "Usage: hizywizard -g | Hizyfile [--output:path] [--validate | --check]\n"
		             "       hizywizard --test | --test:parser | --test:native"
		             " | --test:discovery | --test:generation | --test:binding\n";
		return 2;
	}

	int total = 0, failed = 0;
	auto record = [&](const String& name, const Result& result)
	{
		++total;
		if (result.failed())
		{
			++failed;
			std::cerr << "FAIL " << name << ": " << result.getErrorMessage() << std::endl;
		}
		else
			std::cout << "PASS " << name << std::endl;
	};

	const auto tests = findTests();
	if (selected("parser"))
	{
		Array<File> files;
		if (tests.isDirectory())
			tests.getChildFile("parser").findChildFiles(files, File::findFiles, true, "*.json");
		if (files.isEmpty())
		{
			std::cerr << "No parser fixtures found. Run from tools/hizywizard or the repository root.\n";
			return 2;
		}
		files.sort();
		auto schema = javadoc::createSchema();
		for (const auto& file : files)
			record(file.getRelativePathFrom(tests), runParser(file, schema));
	}
	if (selected("binding")) record("binding", runBinding());
	if (selected("native"))
		record("native", runNative());

	for (const String suite : { "discovery", "generation" })
	{
		if (!selected(suite))
			continue;

		Array<File> cases;
		if (tests.isDirectory())
			tests.getChildFile(suite).findChildFiles(cases, File::findDirectories, false);
		if (cases.isEmpty())
		{
			std::cerr << "No " << suite << " fixtures found.\n";
			return 2;
		}
		cases.sort();
		for (const auto& source : cases)
			record(source.getRelativePathFrom(tests), runIntegration(source, suite == "generation"));
	}

	std::cout << total - failed << "/" << total << " passed" << std::endl;
	return failed == 0 ? 0 : 1;
}
}
}

int main(int argc, char* argv[])
{
	juce::StringArray args;
	for (int i = 1; i < argc; ++i) args.add(juce::String::fromUTF8(argv[i]));
	if (args[0] == "-g" || (args.size() && !args[0].startsWithChar('-')))
		return hise::hizywizard::production(args);
	return hise::hizywizard::run(args.size() == 1 ? args[0] : juce::String());
}
