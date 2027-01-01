namespace scriptnode
{
namespace dsl
{

hise::UriLocation Compiler::Input::locationAt(int offset) const
{
	auto segment = origins.upper_bound(offset);

	if (segment != origins.begin())
	{
		--segment;
		return segment->second->locationAt(offset - segment->first);
	}

	auto result = origin;
	result.line = result.col = -1;
	result.charIndex = originalIndices.isEmpty() ? jmax(0, origin.charIndex) + offset
		: originalIndices[jlimit(0, originalIndices.size() - 1, offset)];
	return result;
}

Compiler::Output Compiler::parameters(const Input& input)
{
	Output output;
	auto failed = [&](const PassBase& pass)
	{
		output.errors.addArray(pass.getErrors([&](UriError& e, int offset)
		{
			e.fillLocation(input.locationAt(offset));
		}));
		return !pass.wasOk();
	};
	try
	{
		Parser parser(input.source);
		parser.interfaceOnly = true;
		parser.parse();
		ModelBuilder builder{ input, output.model, parser.ast };
		if (failed(parser))
		{
			builder.collect();
			return output;
		}
		metadata::Catalogue empty;
		Validator validator(parser.ast, empty);
		validator.validate();
		builder.collect();
		if (failed(validator)) return output;
		StringArray ids, names;
		for (auto row : *parser.ast.properties.front().collection)
		{
			const auto name = NetworkHelpers::spelling(row.name);
			if (name == "NumParameters" || !names.addIfNotAlreadyThere(name) || !ids.addIfNotAlreadyThere(row.name))
				throw TokenLocation::Error{ row.offset, "Duplicate or reserved parameter: " + name };
			auto& fields = row.properties;
			fields.erase(std::remove_if(fields.begin(), fields.end(), [](const auto& p) { return p.key == "ID"; }),
			             fields.end());
			row.range = InvertableParameterRange(0, 1);
			Linker::applyFields(row, false);
			if (!GraphAST::find(fields, "DefaultValue"))
			{
				row.defaultValue = row.range.snapToLegalValue(row.range.convertFrom0to1(0.5, true));
				auto warning = UriError::warn("Missing default value for parameter " + name);
				warning.fillLocation(input.locationAt(row.offset));
				output.warnings.add(warning);
			}
			metadata::Parameter p;
			auto& info = p.info;
			info.ok = info.setId(row.name);
			if (!info.ok) throw TokenLocation::Error{ row.offset, "Invalid parameter ID: " + row.name };
			info.index = (int)output.node.parameters.size();
			info.setRange(row.range);
			info.defaultValue = (float)row.defaultValue;
			p.unit = row.nativeUnit;
			const auto display = NetworkHelpers::converter(row.unit);
			if (display.isNotEmpty())
				info.textConverter = (parameter::pod::TextValueConverters)info.getTextValueConverterNames().indexOf(display);
			output.node.parameters.push_back(p);
		}
	}
	catch (const TokenLocation::Error& e)
	{
		auto error = UriError::fail(e.errorMessage);
		error.fillLocation(input.locationAt(e.charIndex));
		output.errors.add(error);
	}
	return output;
}

static Compiler::Output processGraph(const Compiler::Input& input, const metadata::Catalogue& base, bool analyse,
                                     GraphAST* bound = nullptr)
{
	Compiler::Output output;
	Parser parser(input.source);
	parser.graphId = output.model.graphId = input.graphId;
	parser.recoverMembers = analyse;
	if (input.available)
		for (const auto& entry : *input.available) output.model.availableImports.add(entry.first);
	auto failed = [&](const PassBase& pass, const std::map<size_t, GraphAST::Trace>* origins = nullptr)
	{
		size_t index = 0;
		output.errors.addArray(pass.getErrors([&](UriError& error, int offset)
		{
			const auto diagnostic = index++;
			error.fillLocation(input.locationAt(offset));
			if (origins && origins->count(diagnostic))
				for (const auto& frame : origins->at(diagnostic))
					error.callstack.emplace_back(frame.first, input.locationAt(frame.second));
			if (error.callstack.empty())
				for (const auto& d : parser.ast.definitions)
					if (offset >= d.offset && offset < d.end)
						error.callstack.emplace_back(d.name, input.locationAt(d.offset));
		}));
		return !pass.wasOk();
	};

	if (bound)
		parser.ast = std::move(*bound);
	else
	{
		parser.parse();
		failed(parser);
	}

	if (input.compileCableTests && !analyse && output.errors.isEmpty())
	{
		for (const auto& test : parser.ast.tests)
		{
			if (test.suiteName.isNotEmpty())
			{
				auto& result = output.cableTests.emplace_back();
				result.suiteName = test.suiteName;
				result.description = test.description;
				result.location = input.locationAt(test.offset);
				continue;
			}

			auto request = input;
			request.compileCableTests = false;
			request.enableCableProbes = true;
			request.graphId = "CableTest" + String((int)output.cableTests.size());
			auto graph = parser.ast;
			graph.tests.clear();
			graph.id = request.graphId;
			graph.offset = test.offset;
			graph.directExport = false;
			graph.graph = {};
			graph.graph.path = "empty";
			graph.cableTestRoot = true;
			graph.selectors.clear();
			for (auto it = graph.declarations.begin(); it != graph.declarations.end();)
			{
				if (it->second.isInstance) it = graph.declarations.erase(it);
				else ++it;
			}
			using Property = GraphAST::Property;
			graph.properties = { Property{ "AllowCompilation", true, test.offset },
			                     Property{ "Parameters", {}, test.offset, Property::Collection } };
			graph.properties.back().collection = std::make_shared<std::vector<GraphAST::Row>>();
			graph.properties.back().collection->push_back(test.input);
			auto compiled = processGraph(request, base, false, &graph);
			output.errors.addArray(compiled.errors);
			output.warnings.addArray(compiled.warnings);
			if (!compiled.errors.isEmpty()) continue;
			if (compiled.probes.empty())
			{
				auto error = UriError::fail("Cable test requires an observation or assertion");
				error.fillLocation(input.locationAt(test.offset));
				output.errors.add(error);
				continue;
			}
			auto& result = output.cableTests.emplace_back();
			result.location = input.locationAt(test.offset);
			result.sampleRate = test.sampleRate;
			result.inputs = test.values;
			result.description = test.description.isNotEmpty() ? test.description
				: input.source.substring(test.offset, test.end);
			result.probes = std::move(compiled.probes);
			result.network = compiled.network;
			result.network.removeProperty("AllowCompilation", nullptr);
		}
		return output;
	}

	ModelBuilder builder{ input, output.model, parser.ast };
	// Never publish imported factories to sibling graphs or the shared builtin catalogue.
	std::unique_ptr<metadata::Catalogue> local;
	for (const auto& entry : parser.ast.imports)
	{
		const auto& name = entry.first;
		auto reject = [&](String message)
		{
			auto error = UriError::fail("sn_graph error: " + message);
			error.fillLocation(input.locationAt(entry.second));
			output.errors.add(error);
		};
		if (parser.ast.constants.count(name) || parser.ast.declarations.count(name))
			reject("Conflicting declaration: " + name);
		else if (!input.available || !input.available->count(name))
			reject("Unknown import " + name + ": expected a wrapped SNEX_NODE in this source");
		else
		{
			const auto& node = input.available->at(name);
			if (!local) local = std::make_unique<metadata::Catalogue>(base);
			if (auto r = local->add(node); r.failed()) reject(r.getErrorMessage());
			else output.model.imports.emplace(name, node);
		}
	}
	if (!output.errors.isEmpty())
	{
		if (analyse) builder.collect();
		return output;
	}
	const auto& catalogue = local ? *local : base;
	Validator validator(parser.ast, catalogue);
	validator.imports = &output.model.imports;
	validator.validate();
	if (analyse) builder.collect();
	if (failed(validator)) return output;

	Normalizer normalizer(parser.ast, catalogue);
	normalizer.analysis = analyse ? &builder : nullptr;
	auto instance = normalizer.normalize();
	output.templateExpansions = normalizer.templateExpansions;
	if (failed(normalizer, &normalizer.origins) && !normalizer.linked) return output;

	for (const auto& entry : output.model.imports)
	{
		const auto& name = entry.first;
		auto used = [&](auto& self, const GraphAST::Expression& e) -> bool
		{
			if (e.path == entry.second.factoryPath) return true;
			for (const auto& child : e.children) if (self(self, child)) return true;
			return false;
		};
		if (used(used, instance.graph)) output.model.instantiated.add(name);
		else
		{
			auto warning = UriError::warn("unused import " + name);
			warning.fillLocation(input.locationAt(parser.ast.imports.at(name)));
			output.warnings.add(warning);
		}
	}
	CableTypeResolver{ catalogue, output.findings }.resolve(instance, analyse ? &builder : nullptr);
	Autofixer::report(input, output);
	if (analyse)
	{
		output.node.factoryPath = instance.id;
		return output;
	}

	if (input.enableCableProbes)
	{
		try { normalizer.attachProbes(instance, input, output); }
		catch (const TokenLocation::Error& e)
		{
			auto error = UriError::fail(e.errorMessage);
			error.fillLocation(input.locationAt(e.charIndex));
			output.errors.add(error);
			return output;
		}
	}
	NetworkWriter writer(catalogue);
	writer.input = &input;
	writer.sourceMap = &output.sourceMap;
	auto network = writer.createDspNetwork(instance);
	if (failed(writer)) return output;
	output.network = network;
	return output;
}

Compiler::Output Compiler::expand(Input input, const metadata::Catalogue& catalogue, Bindings consumer,
                                  Blocks blocks, bool analyse)
{
	if (!consumer.errors.isEmpty() || !consumer.syntax)
	{
		Output output;
		output.errors = consumer.errors;

		if (output.errors.isEmpty())
			output.errors.add(UriError::fail("Missing bound graph"));

		return output;
	}

	auto graph = std::move(consumer.syntax);
	LibraryExpansion expansion { input, *graph, catalogue };
	expansion.link(consumer, blocks);
	auto output = processGraph(input, catalogue, analyse, graph.get());
	output.model.libraryUses = std::move(consumer.uses);
	output.model.libraryScope = std::move(consumer.scope);
	return output;
}

Result Compiler::convert(const ValueTree& network, String& source)
{
	Input input;
	input.graphId = network[PropertyIds::ID].toString();
	if (!network.hasType(PropertyIds::Network)) return Result::fail("Expected a Network element");
	if (input.graphId.isEmpty() || CharacterFunctions::isDigit(input.graphId[0])
	    || !input.graphId.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"))
		return Result::fail("Expected a valid graph ID: " + input.graphId);

	metadata::Catalogue catalogue;
	if (auto r = metadata::Catalogue::createBuiltin(catalogue); r.failed()) return r;
	auto failure = [](const PassBase& pass)
	{
		return Result::fail(pass.getErrors([](UriError&, int) {}).getFirst().errorMessage);
	};
	NetworkReader reader(catalogue);
	auto ast = reader.read(network, true);
	if (!reader.wasOk()) return failure(reader);
	Simplifier simplifier(catalogue, true);
	simplifier.simplify(ast);
	if (!simplifier.wasOk()) return failure(simplifier);
	Emitter emitter(catalogue);
	input.source = emitter.emitCode(ast);
	if (!emitter.wasOk()) return failure(emitter);
	auto output = compile(input, catalogue);
	if (!output.errors.isEmpty()) return Result::fail(output.errors.getFirst().errorMessage);
	source = "#graph <" + input.graphId + ">\n" + input.source + "#endgraph\n";
	return Result::ok();
}

Compiler::Output Compiler::compile(const Input& input, const metadata::Catalogue& catalogue)
{
	return processGraph(input, catalogue, false);
}

Compiler::Output Compiler::analyse(const Input& input, const metadata::Catalogue& catalogue)
{
	return processGraph(input, catalogue, true);
}

} // namespace dsl
} // namespace scriptnode
