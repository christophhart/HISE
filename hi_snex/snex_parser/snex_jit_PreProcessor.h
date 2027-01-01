/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace snex {
namespace jit {
using namespace juce;

using String = juce::String;



#define HNODE_PREPROCESSOR_KEYWORDS(X) \
    

namespace PreprocessorTokens
{
#define DECLARE_HNODE_JIT_TOKEN(name, str)  static const char* const name = str;

DECLARE_HNODE_JIT_TOKEN(if_, "#if")      
DECLARE_HNODE_JIT_TOKEN(endif_, "#endif")
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
DECLARE_HNODE_JIT_TOKEN(parameters_, "#parameters")
DECLARE_HNODE_JIT_TOKEN(endParameters_, "#endparameters")
DECLARE_HNODE_JIT_TOKEN(test_, "#test")
DECLARE_HNODE_JIT_TOKEN(endTest_, "#endtest")
DECLARE_HNODE_JIT_TOKEN(lib_, "#lib")
DECLARE_HNODE_JIT_TOKEN(endLib_, "#endlib")
DECLARE_HNODE_JIT_TOKEN(graph_, "#graph")
DECLARE_HNODE_JIT_TOKEN(endGraph_, "#endgraph")
#endif 
DECLARE_HNODE_JIT_TOKEN(elif_, "#elif")		
DECLARE_HNODE_JIT_TOKEN(define_, "#define")  
DECLARE_HNODE_JIT_TOKEN(undef_, "#undef") 
DECLARE_HNODE_JIT_TOKEN(pragma_, "#pragma")
DECLARE_HNODE_JIT_TOKEN(include_, "#include") 
DECLARE_HNODE_JIT_TOKEN(else_, "#else")
DECLARE_HNODE_JIT_TOKEN(eof, "$eof")
DECLARE_HNODE_JIT_TOKEN(literal, "$literal")
DECLARE_HNODE_JIT_TOKEN(identifier, "$identifier")
DECLARE_HNODE_JIT_TOKEN(error_, "#error")
DECLARE_HNODE_JIT_TOKEN(code_, "code")
DECLARE_HNODE_JIT_TOKEN(on_, "#on");
DECLARE_HNODE_JIT_TOKEN(strict_, "#strict");
DECLARE_HNODE_JIT_TOKEN(warn_, "#warn");
DECLARE_HNODE_JIT_TOKEN(unsafe_, "#unsafe");
}

struct Preprocessor
{
	using Token = const char*;

	Preprocessor(const String& code_);

	juce::String process();
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	struct SourceBlock
	{
		String name, source;
		bool parameters = false;
		bool library = false;
		int header = 0;
		Array<int> originalIndices;
	};
	std::vector<SourceBlock> blocksFound;
	/** Enable only on the library under test, never on imported sources. */
	bool compileLibrarySuites = false;
	bool hasActiveTestBlock = false;
	/** Mask test sections before copying source into another library's compilation. */
	String sourceWithoutTests() const;
	const std::vector<Range<int>>& getTestRanges() const { return testRanges; }
	/** Inspect active SNEX outside DSL blocks before macro substitution, at original offsets. */
	std::function<void(int, const String&)> librarySource;
	/** Handle active project includes before builtin namespace validation. */
	std::function<bool(int, const String&, bool)> libraryInclude;
	/** Rewrite complete type tokens only, leaving comments, strings and graph bodies untouched. */
	String linkLibraryTypes(const std::map<String, String>& types, bool qualified);
	/** Complete DSL blocks including both directives, populated by getDeactivatedLines(). */
	Array<Range<int>> dslBlockLines;
	/** After process(), disable graph bodies with #if 0 while preserving offsets and #parameters. */
	String sourceWithoutGraphs() const;
	bool preserveDirectives = false;
	String authoringSource;
#endif
	bool isSnexExclusive() const { return snexExclusive; }

	/** Export-time source after removing authoring definitions and excluded branches. */
	struct PreparedSource
	{
		String code;
		StringArray runtimeIds;
		StringArray libraries;

		/** Resolve only numeric runtime definitions. Without dependencies this is a direct copy. */
		Result specialize(const var& values, String& source, StringArray& activeLibraries,
		                  StringArray* effectiveDefinitions = nullptr) const;
	};

	Result prepareForSnob(const ExternalPreprocessorDefinition::List& definitions, PreparedSource& output);
	static String stripComments(const String& source);
	/** Direct project type references in prepared SNEX, excluding directives, comments and literals. */
	StringArray projectNodeIds();
	Result obfuscateVariables(const NamespaceHandler& symbols, String& output);
	juce::String getOriginalCode() const { return code; }

	String processWithResult(ExternalPreprocessorDefinition::List& definitions, bool allowLibraryBlocks = false);

	SparseSet<int> getDeactivatedLines();

	struct AutocompleteData
	{
		explicit operator bool() const
		{
			return codeToInsert.isNotEmpty();
		}

		String name;
		String description;
		String codeToInsert;
		int lineNumber;
	};

	Array<AutocompleteData> getAutocompleteData() const;

	Array<std::pair<int, Identifier>> getIncludedLibraries() const { return includeLibraries; }

	void addDefinitionsFromScope(const ExternalPreprocessorDefinition::List& a);

	/** Return inherited definitions without leaking document-local macros to imported libraries. */
	ExternalPreprocessorDefinition::List getScopeDefinitions() const;

	Result getResult() const { return r; }

	void setCurrentFileName(String newFileName) { currentFileName = newFileName; }

	void setAvailableRuntimeMethods(const SnexCallableObjectBase::RuntimeCallableList& list);

	SnexCallableObjectBase::RuntimeCallableList getUsedRuntimeMethods() const;

	void setIncludableLibraryNamespaces(const Array<Identifier>& ids) { availableLibraryNamespaces = ids; }

private:
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	std::vector<Range<int>> graphRanges, testRanges;
#endif

	SnexCallableObjectBase::RuntimeCallableList availableRuntimeMethods;
	SnexCallableObjectBase::RuntimeCallableList usedRuntimeMethods;

	Array<Identifier> availableLibraryNamespaces;
	bool snexExclusive = false;
	Array<std::pair<int, Identifier>> includeLibraries;

	String currentFileName;

	Result r;
	
	void addNewDefinitions(ExternalPreprocessorDefinition::List& a, bool external = false) const;

	bool conditionMode = false;

	SparseSet<int> deactivatedLines;

	struct Item : public ReferenceCountedObject
	{
		using List = ReferenceCountedArray<Item>;
		using Ptr = ReferenceCountedObjectPtr<Item>;

		virtual ~Item() {};

		NamespacedIdentifier id;
		String body;
		String description;

		virtual AutocompleteData getAutocompleteData() const
		{
			AutocompleteData ad;
			ad.description = description.isEmpty() ? body : description;
			ad.codeToInsert = "";
			ad.name = id.toString();
			ad.lineNumber = lineNumber;
			return ad;
		}

		int lineNumber;
		int charNumber;
		bool externalDef = false;
	};

	struct Definition : public Item
	{
		bool evaluate(String& b, Result& r)
		{
			jassertfalse;
            return false;
		}

		AutocompleteData getAutocompleteData() const
		{
			auto ad = Item::getAutocompleteData();
			ad.codeToInsert = id.toString();

			ad.description = description;
			ad.description << (!description.isEmpty() ? "  \n" : "");
			ad.description << "Expands to\n> `" << body << "`";
			return ad;
		}
	};

	struct Macro: public Item
	{
		Macro(const Array<Identifier>& arguments_):
			arguments(arguments_)
		{}

		Array<Identifier> arguments;
	
		AutocompleteData getAutocompleteData() const
		{
			auto ad = Item::getAutocompleteData();
			ad.codeToInsert << id.toString() << "(";

			for (auto a : arguments)
			{
				ad.codeToInsert << a.toString();

				if (arguments.getLast() != a)
					ad.codeToInsert << ", ";
			}

			ad.codeToInsert << ")";
			ad.name = ad.codeToInsert;

			ad.description = description;
			ad.description << (!description.isEmpty() ? "  \n" : "");
			ad.description << "Expands to:  \n> `" + body + "`";

			return ad;
		}

		String evaluate(StringArray& parameters, Result& r);
	};

	template <class T> static T* as(Item::Ptr p)
	{
		return dynamic_cast<T*>(p.get());
	}

	struct TextBlock;
	
	using TextBlockList = OwnedArray<TextBlock>;

	juce::String toString(const TextBlockList& blocks) const;

	TextBlockList parseTextBlocks();

	void parsePragma(TextBlock& b);
	void parseInclude(TextBlock& b);

	void parseDefinition(TextBlock& b);

	bool parseCondition(TextBlock& b);

	void validateLibraryNamespaceInCode(TextBlock& b);

	void findRuntimeMethodCalls(TextBlock& b);

	bool hasDefinitions() const { return !entries.isEmpty(); }

	static bool isConditionToken(const TextBlock& b);

	bool evaluate(TextBlock& b);

	Item::List entries;

	String code;
};


}
}
