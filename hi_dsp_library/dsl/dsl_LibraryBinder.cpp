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
namespace scriptnode
{
namespace dsl
{
Compiler::Bindings::Bindings() = default;
Compiler::Bindings::~Bindings() = default;
Compiler::Bindings::Bindings(Bindings&&) noexcept = default;
Compiler::Bindings& Compiler::Bindings::operator=(Bindings&&) noexcept = default;

// Only bind names here. The defining block owns body references; never substitute caller names
// into imported declarations or walk a template's expansion to discover its public interface.
struct LibraryBinder
{
	using Symbol = Compiler::LibrarySymbol;
	using Scope = Symbol::Scope;
	using Ptr = Symbol::Ptr;
	using Directive = Parser::Directive;
	using Route = Symbol::Route;

	static Route descend(Ptr current, const StringArray& parts, Route route)
	{
		for (int i = 1; current && i < parts.size(); ++i)
		{
			const auto& name = parts[i];
			route.path << "::" << name;
			if (auto it = current->routes.find(name); it != current->routes.end())
			{
				if (it->second.path.isNotEmpty()) route.path << " -> " << it->second.path;
				if (route.comment.isEmpty()) route.comment = it->second.comment;
			}
			auto child = current->members.find(name);
			if (child == current->members.end()) break;
			current = child->second;
		}
		return route;
	}

	struct Candidates
	{
		Route route;
		void add(const Ptr& target, const String& spelling, Route via = {})
		{
			// An index supplies one object per declaration. Forwarding retains that object.
			if (first == nullptr)
			{
				first = target;
				route = std::move(via);
			}
			else if (first != target)
				ambiguous = true;

			paths.addIfNotAlreadyThere(spelling);
		}

		const Scope* privateLocals = nullptr;
		Ptr first;
		StringArray paths;
		bool ambiguous = false;
		int offset = 0;
	};

	Range<int> range(int start, int end) const
	{
		return { input.locationAt(start).charIndex, input.locationAt(end).charIndex };
	}

	void fail(int at, const String& message)
	{
		auto error = hise::UriError::fail("sn_graph error: " + message);
		error.fillLocation(input.locationAt(at));
		result.errors.add(error);
	}

	Ptr symbol(const String& name, int at, int end) const
	{
		Ptr item = new Symbol();
		item->name = name;
		item->block = input.graphId;
		item->version = input.version;
		item->location = input.locationAt(at);
		item->declaration = range(at, end);
		return item;
	}

	void use(const String& spelling, int at, int end, const Ptr& target)
	{
		result.uses.push_back({ spelling, range(at, end), target });
	}

	void record(const Directive& directive, const Ptr& target)
	{
		use(input.source.substring(directive.offset, directive.end), directive.offset, directive.end, target);

		if (directive.aliasOffset >= 0)
			use(directive.alias, directive.aliasOffset, directive.aliasOffset + directive.alias.length(), target);
	}

	Ptr members(Ptr current, const StringArray& parts, int offset, const Scope* privateLocals = nullptr)
	{
		for (int i = 1; i < parts.size(); ++i)
		{
			if (i == 1 && privateLocals && privateLocals->count(parts[i]))
			{
				current = privateLocals->at(parts[i]);
				continue;
			}

			const auto found = current->members.find(parts[i]);

			if (!current->isNamespace || found == current->members.end())
			{
				fail(offset, "No public member " + parts.joinIntoString("::"));
				return nullptr;
			}

			current = found->second;
		}

		return current;
	}

	bool factoryRoot(const String& name) const
	{
		const auto prefix = name + ".";
		const auto& entries = catalogue.entries();
		auto first = entries.lower_bound(prefix);
		return first != entries.end() && first->first.startsWith(prefix);
	}

	bool reserved(const String& name, int offset)
	{
		if (name != "hise" && name != "project" && !factoryRoot(name))
			return false;

		fail(offset, "Reserved namespace " + name + "; choose a different alias");
		return true;
	}

	void bindImport(const Directive& d)
	{
		const auto name = d.parts[0];
		const Scope* privateLocals = nullptr;
		const auto local = d.alias.isEmpty() ? d.parts[d.parts.size() - 1] : d.alias;
		Ptr target;
		Route route { name, {} };

		if (d.parts.size() == 1 && d.pin.isEmpty() && d.alias.isEmpty()
		    && input.available && input.available->count(name))
		{
			auto& node = wrapped[name];

			if (!node)
			{
				node = symbol(name, d.offset, d.end);

				if (!input.blockDeclaration.isEmpty())
					node->wrappedId = input.available->at(name).factoryPath.fromLastOccurrenceOf(".", false, false);
			}

			target = node;
		}
		else
		{
			// An existing package may predate a newly registered factory. Only an explicit
			// alias of the whole package can bring it into scope under a different root.
			if ((d.alias.isEmpty() || d.parts.size() != 1 || name == "hise") && reserved(name, d.offset))
				return;

			Compiler::Import request { name, d.pin, d.relative, input.locationAt(d.offset), range(d.offset, d.end) };
			auto entry = resolve(request, result.errors);

			if (!entry.target)
				return;

			if (entry.target->version.isNotEmpty()) route.path << ":" << entry.target->version;
			route = descend(entry.target, d.parts, route);
			privateLocals = entry.privateLocals;
			target = members(entry.target, d.parts, d.offset, privateLocals);
		}

		if (!target)
			return;

		if (d.alias.isNotEmpty() && reserved(local, d.aliasOffset))
			return;

		if (d.alias.isEmpty() && d.parts.size() > 1 && target->isNamespace && reserved(local, d.offset))
			return;

		record(d, target);
		auto& slot = imports[local];
		slot.add(target, d.parts.joinIntoString("::"), route);

		if (privateLocals && d.parts.size() == 1)
		{
			slot.privateLocals = privateLocals;

			if (d.alias.isEmpty())
				for (const auto& member : *privateLocals)
					imports[member.first].add(member.second, name + "::" + member.first);
		}

		if (d.parts.size() == 1 && d.alias.isEmpty() && target->isNamespace)
			for (const auto& member : target->members)
				if (!member.second->isNamespace || !reserved(member.first, d.offset))
					imports[member.first].add(member.second, name + "::" + member.first,
						descend(target, { name, member.first }, route));
	}

	Ptr unique(Candidates& candidates, const String& name, int offset)
	{
		if (!candidates.ambiguous)
			return candidates.first;

		candidates.paths.sort(false);
		fail(offset, "Ambiguous " + name + ": " + candidates.paths.joinIntoString(", "));
		return nullptr;
	}

	Ptr lookup(const StringArray& parts, int offset, bool required)
	{
		const auto& name = parts[0];
		const auto local = result.locals.find(name);

		if (local != result.locals.end())
			return members(local->second, parts, offset);

		auto found = imports.find(name);

		if (found != imports.end())
		{
			if (auto target = unique(found->second, name, offset))
				return members(target, parts, offset, found->second.privateLocals);
		}
		else if (required || parts.size() > 1)
			fail(offset, "Unknown declaration " + parts.joinIntoString("::"));

		return nullptr;
	}

	void reference(const GraphAST::Name& n, const GraphAST& ast)
	{
		if (n.kind != "path" && n.kind != "@" && n.kind.isNotEmpty())
			return;

		const auto end = n.end < 0 ? n.offset + n.name.length() : n.end;

		for (const auto& def : ast.definitions)
		{
			if (n.offset < def.offset || n.offset >= def.end)
				continue;

			auto formal = def.formals.find(n.name);

			if (formal != def.formals.end())
			{
				const auto at = formal->second;
				auto& target = formals[at];

				if (!target)
					target = symbol(n.name, at, at + n.name.length());

				use(n.name, n.offset, end, target);
				return;
			}
		}

		auto parts = StringArray::fromTokens(n.name, ".:", "");
		parts.removeEmptyStrings();
		const auto& root = parts[0];
		const bool qualified = parts.size() > 1;

		// Select a domain by root, never by separator. Bare names prefer lexical bindings.
		const bool lexical = result.locals.count(root) || imports.count(root);
		if (n.kind == "path" && (!lexical || (qualified && (factoryRoot(root) || root == "project"))))
		{
			const auto path = parts.joinIntoString(".");

			if (path.startsWith("project."))
				fail(n.offset, "Use import " + path.substring(8) + "; and its unqualified name");
			else if (path != "empty")
				if (auto check = catalogue.validateGraphName(path); check.failed())
					fail(n.offset, check.getErrorMessage());

			return;
		}

		// Scalar expressions also contain native member calls such as Math.tanh(input).
		if (n.kind.isEmpty() && qualified && !lexical && !n.name.contains("::"))
			return;

		if (auto target = lookup(parts, n.offset, n.kind == "path"))
		{
			if (target->isNamespace && n.kind == "path")
				fail(n.offset, "Expected a declaration, not namespace " + n.name);
			else
			{
				use(n.name, n.offset, end, target);
				result.references.emplace(n.offset, target);
			}
		}
	}

	void publish(const std::vector<Directive>& exports)
	{
		auto& output = result.publicInterface->members;
		std::map<String, Candidates> forwarded;

		for (const auto& d : exports)
		{
			if (d.parts.isEmpty())
			{
				for (const auto& local : result.locals)
				{
					auto& slot = forwarded[local.first];
					slot.offset = d.offset;
					slot.add(local.second, local.first);
				}

				continue;
			}

			auto target = lookup(d.parts, d.offset, true);

			if (!target)
				continue;

			record(d, target);

			Route route;
			if (!result.locals.count(d.parts[0]))
			{
				const auto& root = imports.at(d.parts[0]);
				route = descend(root.first, d.parts, root.route);
			}
			else if (d.alias.isNotEmpty())
				route.path = d.parts[0];
			if (d.comment.isNotEmpty()) route.comment = d.comment;

			if (d.wildcard)
			{
				if (!target->isNamespace)
					fail(d.offset, "Wildcard export requires a namespace");

				for (const auto& member : target->members)
				{
					auto& slot = forwarded[member.first];
					slot.offset = d.offset;
					slot.add(member.second, d.parts.joinIntoString("::") + "::" + member.first,
						descend(target, { target->name, member.first }, route));
				}
			}
			else
			{
				const auto name = d.alias.isEmpty() ? d.parts[d.parts.size() - 1] : d.alias;

				if (target->isNamespace && reserved(name, d.aliasOffset >= 0 ? d.aliasOffset : d.offset))
					continue;

				result.publicInterface->routes.emplace(name, route);
				if (output.emplace(name, target).first->second != target)
					fail(d.offset, "Conflicting export " + name);
			}
		}

		for (auto& pair : forwarded)
			if (!output.count(pair.first))
				if (auto target = unique(pair.second, pair.first, pair.second.offset))
				{
					output.emplace(pair.first, target);
					result.publicInterface->routes.emplace(pair.first, pair.second.route);
				}
	}

	void bind(const Parser& parser)
	{
		const auto& ast = parser.ast;
		result.publicInterface = symbol(input.graphId, 0, 0);
		result.publicInterface->isNamespace = true;

		if (!input.blockDeclaration.isEmpty())
		{
			result.publicInterface->declaration = input.blockDeclaration;
			result.publicInterface->location.charIndex = input.blockDeclaration.getStart();
		}

		for (const auto& def : ast.definitions)
		{
			auto item = symbol(def.name, def.offset, def.offset + def.name.length());
			if (auto it = ast.declarationComments.find(def.offset); it != ast.declarationComments.end())
				item->comment = it->second.raw;
			result.locals.emplace(def.name, item);
		}

		for (const auto& item : parser.imports)
			bindImport(item);

		for (const auto& entry : imports)
		{
			const auto& slot = entry.second;
			if (slot.ambiguous || result.locals.count(entry.first)) continue;
			result.scope.visible.emplace(entry.first, slot.first);
			result.scope.routes.emplace(entry.first, slot.route);
			if (slot.privateLocals) result.scope.privateMembers.emplace(entry.first, *slot.privateLocals);
		}

		if (input.completion || !result.errors.isEmpty())
			return;

		for (const auto& name : ast.names)
			reference(name, ast);

		result.nativeExports = parser.nativeExports;
		publish(parser.exports);
	}

	const Compiler::Input& input;
	const Compiler::Resolver& resolve;
	const metadata::Catalogue& catalogue;
	Compiler::Bindings& result;
	Scope wrapped;
	std::map<String, Candidates> imports;
	std::map<int, Ptr> formals;
};

Compiler::Bindings Compiler::bind(const Input& input, const LibrarySymbol::Scope& available,
                                  const metadata::Catalogue& catalogue, bool library)
{
	auto resolve = [&](const Import& request, Array<hise::UriError>& errors) -> Interface
	{
		auto key = request.name;

		if (request.pin.isNotEmpty())
			key << ":" << request.pin;

		auto entry = available.find(key);

		if (!request.relative && entry != available.end() && entry->second)
			return { entry->second };

		auto error = hise::UriError::fail("sn_graph error: Unknown import " + key);
		error.fillLocation(request.location);
		errors.add(error);
		return {};
	};

	return bindImports(input, resolve, catalogue, library);
}

Compiler::Bindings Compiler::bindImports(const Input& input, const Resolver& resolve,
                                         const metadata::Catalogue& catalogue, bool library)
{
	Bindings result;

	try
	{
		Parser parser(input.source);
		parser.graphId = input.graphId;
		parser.binding = true;
		parser.library = library;
		parser.parse();
		result.errors = parser.getErrors([&](hise::UriError& e, int at) { e.fillLocation(input.locationAt(at)); });

		if (result.errors.isEmpty() || input.completion)
		{
			LibraryBinder binder { input, resolve, catalogue, result };
			binder.bind(parser);

			if (library)
			{
				result.definition = input;
				result.definition.available = nullptr;
			}

			for (const auto& d : parser.imports)
				if (d.pin.isEmpty() && d.alias.isEmpty() && d.parts.size() == 1 && binder.wrapped.count(d.parts[0]))
					parser.ast.imports.emplace(d.parts[0], d.offset);

			result.syntax = std::make_unique<GraphAST>(std::move(parser.ast));
		}
	}
	catch (const TokenLocation::Error& e)
	{
		auto error = hise::UriError::fail(e.errorMessage);
		error.fillLocation(input.locationAt(e.charIndex));
		result.errors.add(error);
	}

	if (!result.errors.isEmpty())
		result.publicInterface = nullptr;

	return result;
}
}
}
