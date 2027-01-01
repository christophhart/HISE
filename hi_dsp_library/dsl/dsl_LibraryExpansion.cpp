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
// Link parsed prototypes, not expanded instances. The normalizer still owns argument substitution,
// recursion checks and placement. Each defining block gets a disjoint offset range and private keys.
struct LibraryExpansion
{
	using Symbol = Compiler::LibrarySymbol;
	using Property = GraphAST::Property;

	struct Block
	{
		Compiler::Bindings& bindings;
		int base;
		String prefix;
	};

	void link(Compiler::Bindings& consumer, Compiler::Blocks& blocks)
	{
		int base = input.source.length() + 1;
		scopes.reserve(blocks.size());

		for (auto& pair : blocks)
		{
			auto& bindings = pair.second;
			input.origins.emplace(base, &bindings.definition);
			auto& block = scopes.emplace_back(Block { bindings, base, "$lib" + String(base) + ":" });

			for (const auto& local : bindings.locals)
				owners.emplace(local.second.get(), &block);

			for (auto& item : bindings.syntax->constants)
			{
				if (item.second.kind != GraphAST::Constant::Value)
					continue;

				auto value = item.second;
				value.declaredAt += base;
				value.offset += base;
				graph.constants.emplace(block.prefix + item.first, std::move(value));
			}

			base += bindings.definition.source.length() + 1;
		}

		Block root { consumer, 0, {} };
		properties(graph.properties, root);
		if (graph.graph.path.isNotEmpty()) expression(graph.graph, root);
		if (input.compileCableTests)
			for (auto& test : graph.tests)
			{
				if (test.suiteName.isNotEmpty()) continue;
				properties(test.input.properties, root);
				outputs(test.input.outputs, root);
			}

		for (auto& item : graph.declarations)
			declaration(item.second, root);

		// Use a work list so recursive references do not recursively materialize prototypes.
		while (!pending.empty())
		{
			auto symbol = pending.back();
			pending.pop_back();
			auto& block = *owners.at(symbol);
			auto& ast = *block.bindings.syntax;
			const auto key = block.prefix + symbol->name;

			if (graph.declarations.count(key))
				continue;

			auto& d = graph.declarations[key];

			if (auto it = ast.declarations.find(symbol->name); it != ast.declarations.end())
				d = std::move(it->second);
			else
			{
				const auto& constant = ast.constants.at(symbol->name);
				d.offset = d.expression.offset = constant.declaredAt;
				d.expression.path = "$transform";
				d.expression.transform = std::make_shared<GraphAST::Transform>();
				d.expression.transform->body = constant;
			}

			d.originalName = symbol->name;
			declaration(d, block);
		}
	}

	void declaration(GraphAST::Declaration& d, const Block& block)
	{
		d.offset += block.base;
		properties(d.properties, block);
		expression(d.expression, block);
	}

	void transform(GraphAST::Transform& use, const Block& block)
	{
		use.body.scopePrefix = block.prefix;
		use.body.offset += block.base;
		use.body.declaredAt += block.base;

		for (auto& frame : use.body.trace)
			frame.second += block.base;
	}

	void properties(GraphAST::Properties& list, const Block& block)
	{
		for (auto& p : list)
		{
			p.offset += block.base;

			if (block.base != 0)
			{
				// Shared declarations are never edit targets in the consumer document.
				p.literalRange = {};

				if (p.rangeUse)
					transform(*p.rangeUse, block);

				if (p.kind == Property::Import)
				{
					const auto name = p.key.substring(1);
					const auto key = block.prefix + name;
					p.key = "." + key;
					auto& classes = block.bindings.syntax->classes;

					if (classes.count(name) && !graph.classes.count(key))
					{
						graph.classes[key] = std::move(classes.at(name));
						properties(graph.classes.at(key), block);
					}
				}
			}

			properties(p.fields, block);

			if (p.collection)
				for (auto& row : *p.collection)
				{
					row.offset += block.base;
					properties(row.properties, block);
					outputs(row.outputs, block);
				}
		}
	}

	template <class Term> void term(Term& t, const Block& block, bool reference)
	{
		if (!reference && !t.transform)
		{
			const auto& refs = block.bindings.references;
			auto it = refs.find(t.offset);

			if (it != refs.end() && it->second->wrappedId.isNotEmpty())
			{
				t.path = it->second->wrappedId;
				graph.imports.emplace(t.path, t.offset + block.base);
			}
			else if (it != refs.end() && owners.count(it->second.get()))
			{
				auto* symbol = it->second.get();
				t.path = owners.at(symbol)->prefix + symbol->name;
				pending.push_back(symbol);
			}
			else
			{
				t.path = t.path.replace("::", ".");

				if (block.base && it == refs.end() && !t.path.containsChar('.'))
					if (auto wrapper = NetworkHelpers::wrapperPath(t.path, catalogue); wrapper.isNotEmpty())
						t.path = wrapper;
			}
		}

		if (block.base)
		{
			t.invocation = {};

			if (t.transform)
				transform(*t.transform, block);
		}

		t.offset += block.base;
		properties(t.properties, block);

		for (auto& argument : t.arguments)
			expression(argument, block);
	}

	void expression(GraphAST::Expression& e, const Block& block)
	{
		term(e, block, e.instanceReference || e.cableArgument || e.children.size() > 1);
		outputs(e.outputs, block);

		for (auto& child : e.children)
			expression(child, block);
	}

	void outputs(GraphAST::Outputs& list, const Block& block)
	{
		for (auto& slot : list)
			for (auto& stage : slot)
			{
				if (stage.probe && block.base)
				{
					stage.probe = std::make_shared<GraphAST::Probe>(*stage.probe);
					stage.probe->offset += block.base;
				}
				term(stage, block, stage.reference || stage.probe != nullptr);

				if (stage.arrow >= 0)
					stage.arrow += block.base;

				if (stage.end >= 0)
					stage.end += block.base;

				outputs(stage.next, block);
			}
	}

	Compiler::Input& input;
	GraphAST& graph;
	const metadata::Catalogue& catalogue;
	std::vector<Block> scopes;
	std::map<const Symbol*, Block*> owners;
	std::vector<const Symbol*> pending;
};
}
}
