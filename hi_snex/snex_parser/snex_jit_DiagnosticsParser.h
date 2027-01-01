/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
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
*   Commercial licenses for using HISE in an closed source project are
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

/** This class contains static methods to perform operations on a given SNEX source code snapshot. */
struct Diagnostics
{
	struct Source
	{
		operator bool() const { return code.isNotEmpty(); }

		String code;
		UriLocation baseLocation;
		int numChannels = 2;
		bool singleNetwork = false;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		SourceLibraries::Provider::Ptr sourceLibraries;
#endif
		// Diagnostics are mapped on output. Tree offsets must still index code.
		std::vector<hise::UriLocation> sourceLines;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		String libraryOwner; // Selected .snexlib release for this editor document only.
#endif
	};

	struct Report: public ReferenceCountedObject
	{
		enum class Status
		{
			Unprocessed = 0,
			RootTreeParsed,
			FunctionCallsAnnotated,
			RealtimeSafetyCheck,
			CustomDiagnosticsRun,
			numStatus
		};

		using Ptr = ReferenceCountedObjectPtr<Report>;

		operator bool() const { return rootScope != nullptr; }

		Source source;
		UriLocationTree::Ptr rootScope;
		ReferenceCountedArray<ComplexType> typeList;
		StringArray importedLibraries;
#if HISE_INCLUDE_SNEX_API_DOCS
		// Copy only presentation data. Template factories capture the temporary compiler.
		struct ImportedTemplate { String label, description; bool internal; };
		Array<ImportedTemplate> importedTemplates;

		/** Declaration identity and original spans for live help and subsequent diagnostics. */
		struct DocumentedDeclaration
		{
			UriLocationTree::Ptr declaration;
			hise::JavadocParser::Report comment;
		};
		std::vector<DocumentedDeclaration> documentation;
#endif
		// Only editor diagnostics consume these. Compilation checks use errors and blockIssues.
		Array<UriError> documentationWarnings;
		Array<UriError> errors;

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		using Graph = scriptnode::dsl::Compiler;
		std::vector<Graph::Model> graphs;
		StringArray libraryOwners; // Ambiguous direct opens must not silently pick a release.
		bool hasLibraryIncludes = false;
		std::vector<Range<int>> testRanges;
		/** Authored run and probe help, in original document coordinates. */
		std::pair<Range<int>, String> testHelpAt(int offset) const;
		ValueTree network;
		Graph::Definitions interfaces, embeddedNodes;
		std::map<String, StringArray> parameterEnums;
		Array<UriError> blockIssues;
		void resolveBlocks(const Preprocessor& pp, const String& processed, bool expand);
#endif
		Status status = Status::Unprocessed;
	};

	/** A definition found by the editor-only scope resolver. */
	struct Symbol
	{
		UriLocationTree::Ptr node;
		TypeInfo type;
		juce::String name;
		juce::String detail;
		bool isFunction = false;
		juce::String documentation;
		bool internalApi = false;

		NamespacedIdentifier toId() const;
		NamespacedIdentifier toClassMethodId() const;
		String toDebugString() const;
	};

	/** A item identified by the FunctionCallParser that can be fed to diagnostic checks. */
	struct CallItem : public ReferenceCountedObject
	{
		CallItem() = default;
		
		using Ptr = ReferenceCountedObjectPtr<CallItem>;
		using List = ReferenceCountedArray<CallItem>;

		// the object that the function is called upon
		Symbol object;

		// A list of (possibly) resolved function call parameters
		std::vector<Symbol> args;

		// the inner scope where the function was called
		UriLocationTree::Ptr callScope;
		UriLocation callSite;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CallItem);
	};

	/** The base lambda that performs diagnostics. */
	using CheckFunction = std::function<UriError(CallItem::Ptr, UriLocationTree::Ptr)>;

	/** A collection of checks that are performed on every function call. */
	struct Checks
	{
		enum class Scope
		{
			Undefined,
			Root,
			Class,
			Function,
			Inner
		};

		/** The base class for the diagnostics checks. Create and keep a ref counted object through Checks::Ptr,
			then call the createCheck() method to create a lightweight lambda that you can pass into performDiagnostics().
		*/
		struct Base : public ReferenceCountedObject
		{
			Base() = default;
			virtual ~Base() {};

			CheckFunction createCheck();

			// TODO: rewrite this system to optionally take in the callTree - can be used to traverse and find other calls without
			// relying on the serial top-down execution of the check algorithm!
			virtual UriError check(const CallItem::Ptr p, UriLocationTree::Ptr callTree) = 0;

			JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Base);
		};

		using Ptr = ReferenceCountedObjectPtr<Base>;
		using List = ReferenceCountedArray<Base>;

		/** This checks whether each method defined in requiredMethods using the `Class::methodName` syntax 
			has been called.
			
			It either looks in the current function scope or the complete root scope depending on the withingFunction flag.
		*/
		struct MethodTouchedCheck : public Base
		{
			MethodTouchedCheck(const String& fid, const StringArray& requiredMethods_, Scope scopeToCheck);
			UriError check(const CallItem::Ptr p, UriLocationTree::Ptr callTree) override;

		private:

			NamespacedIdentifier functionToCheck;
			Array<NamespacedIdentifier> requiredMethods;
			Scope scope;
		};

		struct UsedByOtherFunctionCall : public Base
		{
			UsedByOtherFunctionCall(const String& fid, const String& otherCall, int argIndex, Scope scopeToCheck):
				functionToLookFor(NamespacedIdentifier::fromString(fid)),
				requiredFunctionCall(NamespacedIdentifier::fromString(otherCall)),
				argumentIndex(argIndex),
				scope(scopeToCheck)
			{}

			UriError check(const CallItem::Ptr p, UriLocationTree::Ptr callTree) override;

		private:

			const NamespacedIdentifier functionToLookFor;
			const NamespacedIdentifier requiredFunctionCall;

			std::map<UriLocationTree*, std::vector<Symbol>> calledSymbols;

			const int argumentIndex;
			Scope scope;
		};

		/** This searches all root functions for RuntimeCallable calls and annotates their tree with realtime safety. 
		
			It also works with nested functions so if a function calls an unsafe function it will be tainted too.
		*/
		struct RealtimeChecker : public Checks::Base
		{
			RealtimeChecker(const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables_);
			UriError check(CallItem::Ptr p, UriLocationTree::Ptr callTree);

		private:

			SnexCallableObjectBase::RuntimeCallableList unsafeCallables;
		};
	};

	/** Scan a SNEX source snapshot for editor-visible scopes and typed definitions.
	 *  This does not compile or execute the source. A new tree is returned for each call.
	 */
	static Report::Ptr createReport(const Source& source);
	static Report::Ptr prepare(const Source& source, Preprocessor& pp, String& code, bool expand = false);

	/** Shortcut to ditch the error list and the type list and just return the root node. */
	static UriLocationTree::Ptr buildDiagnosticTree(const Source& source);
	/** Discover declarations before resolving any extracted blocks. Never run CodeTransformers here. */
	static Report::Ptr inspect(const Source& source, const String& processed, const Preprocessor& pp,
	                           bool expand = false);

	/** Resolve visible definitions for an expression ending in an optional partial name.
	 *  Examples: "va", "other.va", "Other::va", "Namespace::Other::va".
	 */
	static Array<Symbol> resolveDiagnosticSymbols(const UriLocationTree::Ptr& tree, const UriLocation& cursor, const String& expression);

	/** Runs a list of check functions and appends it to the error list. */
	static void performDiagnostics(Report::Ptr r, const Array<CheckFunction>& checks);

	/** Runs a list of checks and appends it to the error list of the report. */
	static void performDiagnostics(Report::Ptr r, const Checks::List& checklist);

	static void performDiagnostics(Report::Ptr r, Checks::Ptr singleCheck);

	/** Annotates a diagnostic report with realtime safety diagnostics using the provided runtime callable list. */
	static void checkRealtimeSafety(Report::Ptr report, const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables);

	/** Call this to parse the function body and append UriLocationTrees for each function call. */
	static void annotateFunctionCalls(Report::Ptr report);

private:

	static void resolveAutoTypes(const hise::UriLocationTree::Ptr& tree, const String& source);

	struct Helpers;
	class Parser;
	class FunctionCallParser;
	struct AutoExpression;
};





} // namespace jit
} // namespace snex
