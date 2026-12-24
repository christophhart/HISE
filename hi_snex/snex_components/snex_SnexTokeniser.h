#pragma once

#include "../../hi_dsp_library/dsl/dsl_Tokens.h"

namespace snex::debug
{
using namespace juce;

/** MCL may start painting at any visible line, not necessarily at the opening directive. */
struct SnexTokeniser final : public CPlusPlusCodeTokeniser, private CodeDocument::Listener
{
	using Iterator = CodeDocument::Iterator;
	using Graph = scriptnode::dsl::GraphToken;

	enum
	{
		graphId = hise::JavascriptTokeniser::tokenType_deactivated + 1,
		graphUnit,
		graphConnection,
		secondaryKeyword,
		graphClass
	};

	explicit SnexTokeniser(CodeDocument& doc) : document(doc) { document.addListener(this); }
	~SnexTokeniser() override { document.removeListener(this); }

	CodeEditorComponent::ColourScheme getDefaultColourScheme() override
	{
		return SnexLanguageManager::createColourScheme();
	}

	static bool isGraphKeyword(const String& name)
	{
		if (name == "true" || name == "false") return true;
		for (auto keyword : Graph::keywords)
			if (keyword.text != nullptr && name == keyword.text) return true;
		return false;
	}

	int readNextToken(Iterator& source) override
	{
		if (dirty) rebuildBlocks();
		source.skipWhitespace();
		auto c = source.peekNextChar();
		if (!blocks.contains(source.getLine()))
		{
			auto start = source;
			auto type = CPlusPlusCodeTokeniser::readNextToken(source);
			if (type == tokenType_identifier)
			{
				const auto name = readName(start);
				if (name == "SNEX_NODE" || isSnexProperty(name) || builtinTypes.count(name))
					return secondaryKeyword;
			}
			return type;
		}

		if (c == '.' && classDots.contains(source.getPosition()))
		{
			source.skip();
			while (isNameChar(source.peekNextChar())) source.skip();
			return graphClass;
		}

		if (c == *Graph::at || c == *Graph::dollar)
		{
			source.skip();
			while (isNameChar(source.peekNextChar())) source.skip();
			return c == *Graph::at ? graphId : graphUnit;
		}

		if (CharacterFunctions::isLetter(c) || c == '_')
		{
			auto start = source;
			auto name = readName(source);
			if (isGraphKeyword(name)) return tokenType_keyword;
			if (constantKinds.contains(start.getPosition()))
				for (auto type : Graph::constantTypes)
					if (name == type) return secondaryKeyword;

			if (source.peekNextChar() == '.')
			{
				auto end = source;
				end.skip();
				if (metadata().factories.count(name + "." + readName(end)))
				{
					source = end;
					return secondaryKeyword;
				}
			}
			if (metadata().fields.count(name) || isSnexProperty(name)) return secondaryKeyword;
			return tokenType_identifier;
		}

		// Match multi-character DSL operators before C++ splits them (eg. |=> and ..).
		Graph::Entry op {};
		auto consider = [&](const auto& entries)
		{
			for (auto entry : entries)
				if (entry.size > op.size && *entry.text == c && matches(source, entry)) op = entry;
		};
		consider(Graph::common);
		consider(Graph::operators);
		const bool connection = op.text == Graph::arrow || op.text == Graph::matchRange ||
		                        op.text == Graph::cable || op.text == Graph::rawCable ||
		                        op.text == Graph::pipe || op.text == Graph::branch;
		if (connection || op.size > 1)
		{
			for (int i = 0; i < op.size; ++i) source.skip();
			if (connection) return graphConnection;
			return tokenType_operator;
		}

		// Keep the first dot of an unspaced range out of the preceding number.
		if (CharacterFunctions::isDigit(c) || c == '-')
		{
			auto end = source;
			if (c == '-') end.skip();
			const int digits = end.getPosition();
			while (CharacterFunctions::isDigit(end.peekNextChar())) end.skip();
			auto probe = end;
			if (end.getPosition() > digits && probe.nextChar() == '.' && probe.peekNextChar() == '.')
			{
				source = end;
				return tokenType_integer;
			}
		}

		return CPlusPlusCodeTokeniser::readNextToken(source);
	}

private:
	struct Vocabulary
	{
		std::set<String> factories;
		std::set<String> fields { "Graph", "Parameters", "Connections", "ExternalData", "AllowCompilation",
		                          "Name", "Comment", "Folded", "Locked", "NodeColour", "ShowParameters",
		                          "Bypassed", "IsVertical", "Range", "Interval", "DefaultValue", "Unit", "Inverted" };

		Vocabulary()
		{
			scriptnode::metadata::Catalogue catalogue;
			if (scriptnode::metadata::Catalogue::createBuiltin(catalogue).failed()) return;
			for (const auto& entry : catalogue.entries())
			{
				factories.insert(entry.first);
				for (const auto& p : entry.second.properties) fields.insert(p.id);
				for (const auto& p : entry.second.parameters)
					fields.insert(p.info.getId().removeCharacters(" \t\r\n"));
			}
		}
	};

	static const Vocabulary& metadata()
	{
		static const Vocabulary vocabulary;
		return vocabulary;
	}

	// Use the same registrations as ExternalTypeProvider and TemplateProvider, without requiring API docs.
	static const std::set<String>& getBuiltinTypes()
	{
		static const auto names = []
		{
			std::set<String> result;
			GlobalScope scope;
			jit::Compiler compiler(scope);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			auto& handler = compiler.getNamespaceHandler();
			for (auto* type : handler.getComplexTypeList())
				if (auto* st = dynamic_cast<jit::StructType*>(type))
					if (st->id.isValid() && st->getTemplateInstanceParameters().isEmpty())
						result.insert(st->id.getIdentifier().toString());
			for (const auto& t : handler.getTemplateClassTypes())
				result.insert(t.id.id.getIdentifier().toString());
			return result;
		}();
		return names;
	}

	static bool isSnexProperty(const String& name)
	{
		return name == "NumTables" || name == "NumSliderPacks" || name == "NumAudioFiles" ||
		       name == "NumFilters" || name == "NumDisplayBuffers" || name == "NumDisplayTables";
	}

	static String readName(Iterator& it)
	{
		String name;
		while (isNameChar(it.peekNextChar())) name << it.nextChar();
		return name;
	}

	static bool matches(Iterator it, Graph::Entry entry)
	{
		for (int i = 0; i < entry.size; ++i)
			if (it.nextChar() != entry.text[i]) return false;
		return true;
	}

	static bool isNameChar(juce_wchar c) { return c == '_' || CharacterFunctions::isLetterOrDigit(c); }

	void codeDocumentTextInserted(const String&, int) override { dirty = true; }
	void codeDocumentTextDeleted(int, int) override { dirty = true; }

	void rebuildBlocks()
	{
		using namespace jit::PreprocessorTokens;
		blocks.clear();
		classDots.clear();
		constantKinds.clear();
		bool classAllowed = true, afterConst = false;
		dirty = false;
		int start = 0;
		const char* closing = nullptr;
		Iterator it(document);
		while (!it.isEOF())
		{
			it.skipWhitespace();
			// A trailing empty line can still have a valid iterator but no next character.
			if (it.peekNextChar() == 0) break;
			if (it.peekNextChar() == '#' && document.getLine(it.getLine()).trimStart().startsWithChar('#'))
			{
				const auto line = it.getLine();
				auto probe = it;
				String directive("#");
				probe.skip();
				while (isNameChar(probe.peekNextChar())) directive << probe.nextChar();
				if (closing != nullptr && directive == closing)
				{
					if (start < line) blocks.addRange({ start, line });
					closing = nullptr;
				}
				else if (closing == nullptr && (directive == graph_ || directive == parameters_))
				{
					start = line + 1;
					closing = directive == graph_ ? endGraph_ : endParameters_;
				}
			}

			// Skip strings and comments, including multiline comments containing fake directives.
			auto before = it;
			auto type = CPlusPlusCodeTokeniser::readNextToken(it);
			if (closing == nullptr || type == tokenType_comment) continue;

			// Prefix dots introduce property classes at statement and annotation boundaries.
			// A member dot after an instance or factory name is never a class reference.
			const auto c = before.peekNextChar();
			const auto next = it.peekNextChar();
			if (classAllowed && c == '.' && (CharacterFunctions::isLetter(next) || next == '_'))
				classDots.addRange(Range<int>::withStartAndLength(before.getPosition(), 1));
			if (afterConst) constantKinds.addRange(Range<int>::withStartAndLength(before.getPosition(), 1));
			afterConst = c == 'c' && readName(before) == Graph::const_;
			classAllowed = type == tokenType_preprocessor || c == ';' || c == '[' || c == ',' || c == '{';
		}
		if (closing != nullptr && start < document.getNumLines())
			blocks.addRange({ start, document.getNumLines() });
	}

	CodeDocument& document;
	const std::set<String>& builtinTypes = getBuiltinTypes();
	SparseSet<int> blocks, classDots, constantKinds;
	bool dirty = true;
};
}
