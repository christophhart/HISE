namespace snex
{
namespace jit
{

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
namespace source_analysis
{
using Tree = hise::UriLocationTree;
using Node = scriptnode::metadata::Node;

static void checkGraphDocumentation(Diagnostics::Report& report, const scriptnode::metadata::Catalogue* catalogue)
{
	for (const auto& graph : report.graphs)
	{
		auto factory = [&](const String& name) -> const Node*
		{
			auto it = graph.imports.find(name);
			if (it != graph.imports.end()) return &it->second;
			return catalogue ? catalogue->find(name) : nullptr;
		};
		for (const auto& symbol : graph.symbols)
		{
			if (!symbol.documentation) continue;
			auto* owner = &symbol;
			std::set<const Diagnostics::Report::Graph::Model::Symbol*> seen;
			while (owner->factory.isNotEmpty() && seen.insert(owner).second)
			{
				auto alias = std::find_if(graph.symbols.begin(), graph.symbols.end(), [&](const auto& s)
				{
					return s.kind == "prototype" && s.name == owner->factory;
				});
				if (alias == graph.symbols.end()) break;
				owner = &*alias;
			}
			const auto* node = factory(owner->factory);
			live_docs::validate(report, *symbol.documentation, [&](const hise::JavadocParser::Annotation& a) -> int
			{
				if (a.tag == "see")
				{
					if (factory(a.name) || a.name == graph.graphId) return 1;
					int matches = 0;
					for (const auto& s : graph.symbols)
						if (s.name == a.name || (s.kind == "node" && "@" + s.name == a.name)) ++matches;
					return matches;
				}
				if (a.tag == "param" && (symbol.parameterIds.contains(a.name) || owner->parameterIds.contains(a.name)))
					return 1;
				if (!node) return 0;
				if (a.tag == "param") return node->findParameter(a.name) != nullptr;
				if (a.tag == "property") return node->findProperty(a.name) != nullptr;
				if (a.tag == "output") return node->outputNames.contains(a.name);
				if (a.tag == "callback")
					for (auto c : node->callbacks)
						if (c.name() == a.name) return 1;
				return 0;
			});
		}
	}
}

static bool singleIntegerTemplate(Tree& scope)
{
	int count = 0;
	for (auto c : scope)
		if (c->category == Identifier("template-parameter"))
		{
			if (!(bool)c->data->getProperty("isIntegerParameter")) return false;
			++count;
		}
	return count == 1;
}

static bool setter(Tree& fn, bool wrapped)
{
	if (fn.data->getProperty("typeInfo").toString() != "void" || (bool)fn.data->getProperty("isStatic"))
		return false;
	if (wrapped && !singleIntegerTemplate(fn)) return false;
	int arguments = 0;
	for (auto c : fn)
	{
		if (!wrapped && c->category == Identifier("template-parameter")) return false;
		if (c->category != Identifier("parameter")) continue;
		if (c->data->getProperty("typeInfo").toString() != "double" || (bool)c->data->getProperty("isRef"))
			return false;
		++arguments;
	}
	return arguments == 1;
}

static bool hasInheritedSetter(Compiler& compiler, const String& id)
{
	auto type = compiler.getComplexType(NamespacedIdentifier::fromString(id), { TemplateParameter(1) });
	auto receiver = dynamic_cast<StructType*>(type.get());
	if (receiver == nullptr)
		return false;

	Array<FunctionData> methods;
	ComplexType::Ptr base;
	int offset = 0;
	receiver->findMatchesFromBaseClasses(methods, receiver->id.getChildId("setParameter"), offset, base);

	for (const auto& method : methods)
	{
		if (method.templateParameters.size() == 1 &&
		    method.templateParameters[0].t == TemplateParameter::IntegerTemplateArgument &&
		    method.returnType == TypeInfo(Types::ID::Void) && method.args.size() == 1 &&
		    method.args[0].typeInfo == TypeInfo(Types::ID::Double) && !method.args[0].typeInfo.isRef())
			return true;
	}

	return false;
}

static void describe(Tree& scope, Node& node)
{
	for (auto c : scope)
	{
		if (!(bool)c->data->getProperty("isStatic") || !(bool)c->data->getProperty("isConst")) continue;
		const auto key = c->id.toString();
		const auto value = c->data->getProperty("Value");
		if (value.isVoid()) continue;
		if (c->category == Identifier("variable"))
		{
			ExternalData::forEachType([&](ExternalData::DataType type)
			{
				if (c->id == ExternalData::getNumIdentifier(type) && (int)value > 0)
					node.externalSlots[key.substring(3)] = (int)value;
			});
			continue;
		}
		if (c->category != Identifier("function")) continue;
		const auto support = (bool)value ? Node::Support::Yes : Node::Support::No;
		if (key == "getFixChannelAmount" && ((int)value == 1 || (int)value == 2)) node.snexChannels = (int)value;
		if (key == "isModNode") node.modulationOutput = (bool)value;
		if (key == "isPolyphonic") node.polyphonic = support;
		if (key == "isNormalisedModulation") node.normalizedOutput = support;
		if (key == "isProcessingHiseEvent") node.processesEvents = support;
	}
}
}

std::pair<Range<int>, String> Diagnostics::Report::testHelpAt(int offset) const
{
	for (const auto& graph : graphs)
	{
		for (const auto& test : graph.testHelp)
		{
			if (!test.range.contains(offset)) continue;
			auto label = test.description;
			if (label.isEmpty() && rootScope)
				for (auto* child : *rootScope)
					if (child->category == Identifier("function") && child->id.toString() == test.suiteName)
						label = child->data->getProperty("documentation").toString();
			if (label.isEmpty()) label = test.suiteName + "()";
			return { test.range, label };
		}
	}
	return {};
}

void Diagnostics::Report::resolveBlocks(const Preprocessor& pp, const String& processed, bool expand)
{
	using namespace source_analysis;
	auto issue = [&](int offset, const String& message, bool warning = false)
	{
		auto e = warning ? UriError::warn(message) : UriError::fail(message);
		e.fillLocation(source.baseLocation);
		e.charIndex = offset;
		blockIssues.add(e);
	};
	std::map<String, Tree*> markers;
	auto discover = [&](Tree& scope)
	{
		for (auto child : scope)
		{
			if (child->category != Identifier("node-marker")) continue;
			const auto name = child->id.toString();
			if (!markers.emplace(name, child).second) issue(child->charIndex, "Duplicate SNEX_NODE: " + name);
		}
	};
	discover(*rootScope);
	for (auto child : *rootScope) if (child->category == Identifier("struct")) discover(*child);

	auto makeInput = [&](const Preprocessor::SourceBlock& block)
	{
		Graph::Input input;
		input.source = block.source;
		input.originalIndices = block.originalIndices;
		input.origin = source.baseLocation;
		input.origin.charIndex = block.originalIndices.getFirst();
		input.graphId = block.name;
		if (input.graphId.isEmpty())
			input.graphId = source.baseLocation.uri.replaceCharacter('\\', '/').fromLastOccurrenceOf("/", false, false)
				.upToLastOccurrenceOf(".", false, false);
		return input;
	};
	auto collect = [&](Graph::Output& output)
	{
		if (!output.model.block.isEmpty()) graphs.push_back(std::move(output.model));
		blockIssues.addArray(output.errors);
		blockIssues.addArray(output.warnings);
	};
	const bool author = !expand && source.sourceLibraries && source.libraryOwner.endsWith(".snexlib") &&
	                    source.baseLocation.uri.endsWith(".snexlib");
	StringArray declared;
	for (const auto& block : pp.blocksFound)
	{
		if (block.library)
		{
			if (!author) issue(block.header, "Unresolved #lib block");
			continue;
		}
		if (!block.parameters) continue;
		auto input = makeInput(block);
		const auto& id = input.graphId;
		auto location = source.baseLocation;
		location.charIndex = block.header;
		if (auto inner = rootScope->getInnerTree(location); inner != nullptr && inner != rootScope)
		{
			if (inner->charIndex < location.charIndex && (int)inner->data->getProperty("declarationEnd") > location.charIndex)
				issue(block.header, "#parameters must be at file scope");
		}
		if (!declared.addIfNotAlreadyThere(id)) issue(block.header, "Duplicate #parameters for " + id);
		else if (!markers.count(id)) issue(block.header, "No SNEX_NODE for #parameters " + id);
		else
		{
			auto result = Graph::parameters(input);
			collect(result);
			if (result.errors.isEmpty()) interfaces.emplace(id, std::move(result.node));
		}
	}
	StringArray inheritedSetters;
	for (const auto& entry : markers)
	{
		const auto& id = entry.first;
		auto& scope = *entry.second->getParent();
		const bool wrapped = &scope != rootScope.get();
		const auto offset = entry.second->charIndex;
		if (wrapped && scope.id != Identifier(id))
		{
			issue(offset, "SNEX_NODE must match the enclosing struct: " + scope.id.toString());
			continue;
		}
		auto& node = interfaces[id];
		StringArray setters;
		bool hasSetter = false;
		for (auto child : scope)
		{
			if (child->category != Identifier("function")) continue;
			const auto name = child->id.toString();
			if (wrapped ? name != "setParameter" : !name.startsWith("setParameter")) continue;
			hasSetter = true;
			if (setter(*child, wrapped)) setters.add(name);
		}
		if (node.parameters.empty() && hasSetter && !declared.contains(id))
			issue(offset, "setParameter defined but no parameters declared", true);
		if (wrapped && !hasSetter && !node.parameters.empty() && singleIntegerTemplate(scope) &&
		    scope.data->getProperty("publicBases").toString().isNotEmpty())
			inheritedSetters.add(id);

		for (const auto& p : node.parameters)
		{
			const auto callback = wrapped ? String("setParameter") : "setParameter" + String(p.info.index);
			if (!setters.contains(callback) && !inheritedSetters.contains(id))
			{
				issue(offset, "Node " + id + " declares parameters but has no valid " + callback + " callback");
				break;
			}
			parameterEnums[wrapped ? id : String()].add(p.info.getId().removeCharacters(" \t\r\n"));
		}
		if (wrapped && singleIntegerTemplate(scope))
		{
			node.factoryPath = "project." + id;
			describe(scope, node);
			embeddedNodes.emplace(id, node);
		}
	}
	// Native base methods are absent from the source tree. Wait for all parameter enums before
	// inspecting declarations. The wrapper still compiles each indexed call for its actual NV.
	if (!inheritedSetters.isEmpty())
	{
		GlobalScope scope;
		scope.setUriClasses(nullptr, nullptr, source.baseLocation);
		Compiler inspection(scope);
		inspection.getNamespaceHandler().parameterEnums = parameterEnums;
		StringArray names;
		for (const auto& lib : pp.getIncludedLibraries())
			names.addIfNotAlreadyThere(lib.second.toString());

		auto libraries = SnexObjectDatabase::resolveLibraries(inspection, source.numChannels, names);
		SnexObjectDatabase::registerObjects(inspection, source.numChannels, libraries);
		auto result = inspection.parsePreparedDeclarations(processed);
		if (result.failed())
		{
			// One declaration error can prevent inspection of every node in the file.
			issue(markers.at(inheritedSetters[0])->charIndex,
			      "Cannot inspect inherited setParameter: " + result.getErrorMessage());
		}
		else
		{
			for (const auto& id : inheritedSetters)
				if (!hasInheritedSetter(inspection, id))
					issue(markers.at(id)->charIndex, "Node " + id + " declares parameters but has no valid setParameter callback");
		}
	}

	int graphCount = 0;
	if (source.singleNetwork)
	{
		for (const auto& block : pp.blocksFound)
			if (!block.parameters && !block.library && ++graphCount == 2)
				issue(block.header, "Multiple active #graph blocks; expected exactly one");
		if (graphCount == 0) issue(0, "No active #graph block");
	}

	StringArray ids;
	std::unique_ptr<scriptnode::metadata::Catalogue> catalogue;
	for (const auto& block : pp.blocksFound)
	{
		if (block.parameters || (block.library && !author) || (source.singleNetwork && graphCount != 1)) continue;
		auto input = makeInput(block);
		if (block.library && block.name.isEmpty())
			input.graphId = source.sourceLibraries->getOrCreate()->libraryRoot(source.libraryOwner).id;
		input.available = &embeddedNodes;
		if (!ids.addIfNotAlreadyThere(input.graphId)) issue(block.header, "Duplicate graph ID: " + input.graphId);
		if (!catalogue)
		{
			catalogue = std::make_unique<scriptnode::metadata::Catalogue>();
			if (auto r = scriptnode::metadata::Catalogue::createBuiltin(*catalogue); r.failed())
			{
				issue(block.header, r.getErrorMessage());
				break;
			}
		}
		if (block.library)
		{
			// Authoring only: bind declarations and imports without expanding a network or executing runs.
			auto libraries = source.sourceLibraries->getOrCreate();
			auto bound = libraries->bindAuthor(input, *catalogue, pp.getScopeDefinitions());
			blockIssues.addArray(bound.consumer.errors);
			auto model = Graph::authorModel(bound.consumer);
			model.block = { block.header, input.locationAt(input.source.length()).charIndex + 1 };
			graphs.push_back(std::move(model));
			continue;
		}
		auto result = SourceLibraries::processGraph(source.sourceLibraries, input, *catalogue,
		                                            !expand && !source.singleNetwork, &pp);

		if (source.singleNetwork)
			network = result.network;
		else if (expand && result.errors.isEmpty())
		{
			// Never pass graph-stripped source to the JIT in place of executable graph code.
			issue(block.header, "sn_graph error: SNEX generation not implemented");
		}
		collect(result);
	}
	if (!expand) source_analysis::checkGraphDocumentation(*this, catalogue.get());
	auto locate = [&](hise::UriLocation& location)
	{
		if (location.uri != source.baseLocation.uri && location.uri.isNotEmpty())
			return;

		const auto prefix = source.code.substring(0, location.charIndex);
		location.line = prefix.length() - prefix.removeCharacters("\n").length() + 1;
		location.col = prefix.length() - prefix.lastIndexOfChar('\n');
		UriLocationBuilder::mapSourceLine(location, source.sourceLines);
	};
	for (auto& e : blockIssues)
	{
		locate(e);
		for (auto& frame : e.callstack)
			locate(frame.second);
	}
	errors.addArray(blockIssues);
}
#endif

} // namespace jit
} // namespace snex
