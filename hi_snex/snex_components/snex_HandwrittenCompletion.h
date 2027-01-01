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
// Included privately by snex_DebugTools.cpp. Keep the editor tree in authored coordinates.
struct HandwrittenCompletion
{
	using Libraries = jit::SourceLibraries;
	using Graph = scriptnode::dsl::Compiler;
	using Symbol = Graph::LibrarySymbol;
	using Report = jit::Diagnostics::Report;
	using List = mcl::TokenCollection::List;

	struct Export
	{
		Symbol::Ptr target;
		String route, comment;
	};

	struct View
	{
		Report::Ptr report;
		std::map<String, Export> exports;
		std::map<String, String> spellings;
		StringArray namespaces;
		CodeDocument document;
		std::map<int, int> rows;

		bool expose(const String& name, Symbol::Ptr symbol, String route, String comment)
		{
			bool visible = symbol->wrappedId.isNotEmpty();
			if (visible) spellings.emplace(symbol->wrappedId, name);
			for (const auto& member : symbol->members)
			{
				auto path = route + "::" + member.first;
				auto help = comment;
				if (auto it = symbol->routes.find(member.first); it != symbol->routes.end())
				{
					if (it->second.path.isNotEmpty()) path << " -> " << it->second.path;
					if (help.isEmpty()) help = it->second.comment;
				}
				visible |= expose(name + "::" + member.first, member.second, path, help);
			}
			if (visible) exports.emplace(name, Export { symbol, route, comment.isEmpty() ? symbol->comment : comment });
			return visible;
		}

		void prepare(const Report& original, Libraries& libraries, bool suites)
		{
			auto source = original.source;
			const auto file = libraries.resolvePath(source.baseLocation.uri);
			if (source.libraryOwner.isNotEmpty())
			{
				auto root = libraries.libraryRoot(source.libraryOwner);
				auto text = libraries.read(root);
				if (!text) return;
				source.code = *text;
				source.baseLocation.uri = source.libraryOwner;
			}

			const auto defs = GlobalScope::getDefaultDefinitions();
			const auto builtins = Types::SnexObjectDatabase::getAvailableLibraryList();
			const auto provider = source.sourceLibraries;
			Symbol::Scope interfaces;
			source.sourceLines.clear();
			if (Libraries::prepareHandwritten(provider, source.code, source.baseLocation, defs,
			                                  &namespaces, suites, &source.sourceLines, &interfaces).failed()) return;

			for (const auto& item : interfaces)
				expose(item.first, item.second, item.first, {});

			// The diagnostic parser registers template declarations as plain structs. Erase only
			// their instance arguments in this private view, without changing line or column counts.
			for (const auto& item : spellings)
			{
				int start = 0;
				while ((start = source.code.indexOf(start, item.first + "<")) >= 0)
				{
					start += item.first.length();
					const int end = source.code.indexOfChar(start, '>');
					if (end < 0 || source.code.substring(start, end).containsAnyOf(";{}\n")) continue;
					const int size = end + 1 - start;
					source.code = source.code.replaceSection(start, size, String::repeatedString(" ", size));
				}
			}
			document.replaceAllContent(source.code);
			int index = 0;
			for (const auto& line : source.sourceLines)
			{
				if (line.uri == original.source.baseLocation.uri || (file.isNotEmpty() && line.uri == file))
					rows.emplace(line.line, index);
				++index;
			}
			Preprocessor pp(source.code);
			pp.compileLibrarySuites = suites;
			pp.setCurrentFileName(source.baseLocation.uri);
			pp.setIncludableLibraryNamespaces(builtins);
			pp.addDefinitionsFromScope(defs);
			String processed;
			report = jit::Diagnostics::prepare(source, pp, processed);
		}

		bool add(List& tokens, Libraries& libraries, UriLocation cursor, String expression)
		{
			if (!report || !report->rootScope) return false;
			const auto& source = report->source;
			if (!source.sourceLines.empty())
			{
				auto row = rows.find(cursor.line);
				if (row == rows.end()) return false;
				const auto column = cursor.charIndex - source.sourceLines[row->second].charIndex;
				cursor.fillLocation(source.baseLocation);
				cursor.fillLocation(CodeDocument::Position(document, row->second, jmax(0, column)));
			}
			else cursor.uri = source.baseLocation.uri;
			if (expression.contains("HiseLib_")) return true;
			for (const auto& item : exports)
			{
				const auto& name = item.first;
				const auto& entry = item.second;
				const auto& target = *entry.target;
				if (target.wrappedId.isNotEmpty() && expression.startsWith(name + "::"))
					expression = target.wrappedId + expression.substring(name.length());
				const int separator = name.lastIndexOf("::");
				if (name.substring(0, separator < 0 ? 0 : separator + 2) != expression) continue;
				auto help = entry.comment;
				if (help.isEmpty() && target.wrappedId.isNotEmpty())
					for (auto node : *report->rootScope)
						if (node->id.toString() == target.wrappedId)
							help = node->data->getProperty("documentation").toString();
				if (help.trimStart().startsWith("/**"))
				{
					auto doc = hise::JavadocParser::parse(help, [](int) { return hise::UriLocation(); });
					help = doc.data[hise::javadoc::Keys::description].toString();
				}
				auto markdown = formatCompletionMarkdown(entry.route, help);
				if (target.version.isNotEmpty()) markdown << "  \nRelease " << target.version;
				using Kind = BuiltinSymbol::CompletionItemKind;
				auto token = new BuiltinSymbol(name.fromLastOccurrenceOf("::", false, false), expression,
				                               target.isNamespace ? Kind::Namespace : Kind::Struct, markdown);
				token->location.fillLocation(target.location);
				token->declarationContext = target.implementationOwner;
				auto path = libraries.resolvePath(target.location.uri);
				if (path.isNotEmpty()) token->location.uri = path;
				tokens.add(token);
			}

			for (const auto& symbol : jit::Diagnostics::resolveDiagnosticSymbols(report->rootScope, cursor, expression))
			{
				if (symbol.name.startsWith("HiseLib_")) continue;
				auto top = symbol.node;
				while (top && top->getParent() && top->getParent().get() != report->rootScope.get())
					top = top->getParent().get();
				const auto id = top ? top->id.toString() : String();
				// An implementation can contain arbitrary helpers alongside its exported node.
				if (top && !namespaces.contains(id) && !spellings.count(id) && source.libraryOwner.isEmpty())
				{
					auto origin = top->getTokenLocation();
					UriLocationBuilder::mapSourceLine(origin, source.sourceLines);
					if (origin.uri != source.baseLocation.uri) continue;
				}
				auto token = new DiagnosticCompletionToken(symbol);
				tokens.add(token);
				for (const auto& item : spellings)
				{
					token->markdownDescription = token->markdownDescription.replace(item.first, item.second);
					token->codeToInsert = token->codeToInsert.replace(item.first, item.second);
				}
				if (token->markdownDescription.contains("HiseLib_")) token->markdownDescription = symbol.name;
				if (token->codeToInsert.contains("HiseLib_")) token->codeToInsert = symbol.name;
				if (!symbol.node) continue;
				UriLocationBuilder::mapSourceLine(token->location, source.sourceLines);
				if (auto it = spellings.find(id); it != spellings.end())
				{
					const auto& entry = exports.at(it->second);
					token->declarationContext = entry.target->implementationOwner;
					token->markdownDescription << "  \n" << entry.route;
					if (entry.target->version.isNotEmpty()) token->markdownDescription << ":" << entry.target->version;
				}
				else if (namespaces.contains(id))
				{
					auto origin = top->getTokenLocation();
					UriLocationBuilder::mapSourceLine(origin, source.sourceLines);
					token->declarationContext = libraries.resolvePath(origin.uri);
					const auto root = libraries.libraryRoot(origin.uri);
					token->markdownDescription << "  \n" << root.id;
					if (root.version.isNotEmpty()) token->markdownDescription << ":" << root.version;
				}
			}
			return true;
		}
	};

	bool add(List& tokens, const Report& original, const UriLocation& cursor, const String& expression)
	{
		const auto& source = original.source;
		if (!source.sourceLibraries || (!original.hasLibraryIncludes && source.libraryOwner.isEmpty())) return false;
		auto libraries = source.sourceLibraries->getOrCreate();
		if (!libraries) return false;
		if (snapshot != original.rootScope || provider != source.sourceLibraries || code != source.code)
		{
			snapshot = original.rootScope;
			provider = source.sourceLibraries;
			code = source.code;
			production.reset();
			tests.reset();
		}
		const bool suites = std::any_of(original.testRanges.begin(), original.testRanges.end(),
			[&](Range<int> range) { return range.contains(cursor.charIndex); });
		auto& view = suites ? tests : production;
		if (!view)
		{
			view = std::make_unique<View>();
			view->prepare(original, *libraries, suites);
		}
		return view->add(tokens, *libraries, cursor, expression);
	}

	UriLocationTree::Ptr snapshot;
	Libraries::Provider::Ptr provider;
	String code;
	std::unique_ptr<View> production, tests;
};
