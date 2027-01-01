/*  ===========================================================================
*   This file is part of HISE. Copyright 2026 Christoph Hart
*   HISE is free software: you can redistribute it and/or modify it under the
*   terms of the GNU General Public License as published by the Free Software
*   Foundation, either version 3 of the License, or (at your option) any later version.
*   HISE is distributed without any warranty, including the implied warranty of
*   merchantability or fitness for a particular purpose. See https://www.gnu.org/licenses/.
*   Commercial licences for using HISE in a closed source project are available
*   on request at https://www.hartinstruments.net/hise/.
*   HISE is based on JUCE, which must also be licensed for commercial applications.
*   ===========================================================================
*/
#pragma once

namespace snex
{
namespace jit
{
using namespace juce;

/** An immutable project view for authoring threads. Paths are relative to DspNetworks/Libraries.
    No source bodies are parsed. The caller supplies same-file bindings before asking for a file. */
class SourceLibraries : public ReferenceCountedObject
{
public:
	using Ptr = ReferenceCountedObjectPtr<SourceLibraries>;
	using Files = std::map<String, String>;
	/** One entry per composed line, holding the original URI, one-based line and start offset.
	    Synthetic lines have no URI. Identifier rewrites do not preserve columns. */
	using SourceLines = std::vector<hise::UriLocation>;

	/** One authoring request owns a lazy capture. Standalone documents use a null Provider::Ptr. */
	class Provider : public ReferenceCountedObject
	{
	public:
		using Ptr = ReferenceCountedObjectPtr<Provider>;

		/** Defer disk access until the first request. An empty root remains standalone. */
		/** Compilation providers can report resolved files before parsing, including failed attempts. */
		explicit Provider(const File& projectRoot, std::function<void(const File&)> onDependency = {});

		/** Use only the supplied library-relative files, without probing disk. */
		Provider(const String& projectKey, Files sources);

		/** Call on the owning authoring thread only. Share the returned snapshot, not lazy
		    initialization, with parallel readers. An empty disk root returns null. */
		SourceLibraries::Ptr getOrCreate();

	private:
		friend class SourceLibraries;
		File root;
		std::function<void(const File&)> onDependency;
		SourceLibraries::Ptr snapshot;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Provider)
	};

	/** List valid public library IDs, excluding private siblings and implementation files. */
	StringArray getPublicIds() const;
	/** Include private siblings only for a block being edited in its own family. */
	StringArray getImportIds(const String& from) const;
	StringArray getVersions(const String& from, const String& id) const;

	struct Target
	{
		String path, id, version, error, family;
	};

	/** Active declaration blocks keyed by explicit ID or the selected entry's version-free ID. */
	struct Document
	{
		std::map<String, scriptnode::dsl::Compiler::Input> blocks;
		struct NativeBlock
		{
			String name;
			Range<int> range;
			std::map<int, String> includes;
		};

		std::vector<NativeBlock> namespaces;
		String productionSource; // Same offsets as the original, with #test sections masked.
		std::map<int, String> dependencies;
		StringArray includes, implementationDependencies;
		scriptnode::dsl::Compiler::Definitions nodes;
		Array<hise::UriError> errors;
	};

	/** Extract a selected library's blocks without building a compiler or following imports.
	    Invalid or missing entry blocks leave the document empty. */
	Document readBlocks(const Target& target, const ExternalPreprocessorDefinition::List& definitions = {}) const;

	/** Collect all lookups for one consumer, including requests made by its dependencies. */
	struct Dependencies
	{
		struct Edge
		{
			String from, name, pin;
			bool quoted;
			Target target;
		};

		std::vector<Edge> edges;
	};

	/** Bindings and source selections for one consumer and all reachable blocks. */
	struct Composition
	{
		using Graph = scriptnode::dsl::Compiler;
		using Key = std::pair<String, String>; // Snapshot-relative document and block ID.

		struct Edge
		{
			Graph::Import request;
			Key target;
		};

		Graph::Bindings consumer;
		std::map<Key, Graph::Bindings> blocks;
		std::vector<Edge> imports;
		Dependencies dependencies;
		Graph::Definitions nodes;
		Files implementations;
		std::map<String, SourceLines> implementationLines;
	};

	/** Bind reachable declarations without expanding templates or generating DSP. */
	Composition bind(const scriptnode::dsl::Compiler::Input& input, const scriptnode::metadata::Catalogue& catalogue,
	                 const ExternalPreprocessorDefinition::List& definitions = {}) const;

	/** Bind an editor block in its own release, without generating a network or running tests. */
	Composition bindAuthor(const scriptnode::dsl::Compiler::Input& input,
	                       const scriptnode::metadata::Catalogue& catalogue,
	                       const ExternalPreprocessorDefinition::List& definitions = {}) const;

	/** Compile or analyse a graph with the current project, preserving standalone node imports. */
	static scriptnode::dsl::Compiler::Output processGraph(const Provider::Ptr& provider,
		const scriptnode::dsl::Compiler::Input& input, const scriptnode::metadata::Catalogue& catalogue,
		bool analyse, const Preprocessor* preprocessor = nullptr);

	/** Bind an explicitly authored library test root, retaining sibling and release context. */
	static scriptnode::dsl::Compiler::Output compileLibraryTests(const Provider::Ptr& provider,
		const scriptnode::dsl::Compiler::Input& input, const Document& document,
		const scriptnode::metadata::Catalogue& catalogue, const Preprocessor& preprocessor);

	/** Resolve active project includes. Enable suites only for the standalone library under test. */
	static hise::UriError prepareHandwritten(const Provider::Ptr& provider, String& code,
		const hise::UriLocation& origin, const ExternalPreprocessorDefinition::List& definitions,
		StringArray* linkedNamespaces = nullptr, bool compileLibrarySuites = false, SourceLines* lines = nullptr,
		scriptnode::dsl::Compiler::LibrarySymbol::Scope* interfaces = nullptr);

	/** Capture saved sources from an explicit project root. Never searches parent directories. */
	explicit SourceLibraries(const File& projectRoot);

	/** Index a complete set of library-relative sources, for example an editor snapshot. */
	SourceLibraries(const String& projectKey, Files sources);

	/** Select a private sibling before a project entry. Pass empty from for a root consumer.
	    Empty pin selects the latest release. Failures are recorded too, so adding a file can repair them. */
	Target select(Dependencies& deps, const String& from, const String& id, const String& pin = {}) const;

	/** Resolve a quoted source path relative to a library document, without leaving the library tree. */
	Target include(Dependencies& deps, const String& from, const String& path) const;

	/** Return the selected document text, or null on failure. Valid for this snapshot's lifetime. */
	const String* read(const Target& target) const;

	/** Replay this snapshot's lookups against a replacement and compare the selected source contents. */
	bool isStale(const Dependencies& deps, const SourceLibraries& replacement) const;

	/** Editor discovery also depends on new files and previously unresolved imports. */
	bool sameSnapshot(const SourceLibraries& other) const
	{
		return project == other.project && files == other.files && rejected == other.rejected;
	}

	/** Return discovery problems, including families not requested by this consumer. */
	const StringArray& getIssues() const { return issues; }

	/** Resolve a snapshot-relative name, local file URI or absolute path within this library tree. */
	String resolvePath(const String& path) const;
	Target libraryRoot(const String& uri) const;
	/** Find releases that own the implementation through active quoted includes. */
	StringArray getOwners(const String& path) const;
	/** Overlay only the active editor buffer. Other documents keep their saved contents. */
	Provider::Ptr withDocument(const String& path, const String& code) const;

private:
	void recordDependency(const Target& target) const;
	std::function<void(const File&)> onDependency;
	String relativePath(const String& path) const;
	struct Helpers;
	struct Traversal;
	bool hasFamily(const String& from, const String& id) const;
	struct Family
	{
		std::map<String, String> releases;
		String latest, error;
	};

	/** Fill line and column only for locations owned by this snapshot. */
	void locate(hise::UriLocation& location) const;

	/** Build family records after capturing all paths and reading source text. */
	void index();

	/** Resolve one recorded edge without touching the filesystem or modifying its owner. */
	Target resolve(const Dependencies::Edge& edge) const;

	String project;
	Files files;
	StringArray issues;
	std::map<String, Family> families;
	std::map<String, String> rejected;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SourceLibraries)
};
}
}
