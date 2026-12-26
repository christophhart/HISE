namespace scriptnode
{
namespace dsl
{

hise::UriLocation Compiler::Input::locationAt(int offset) const
{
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

static Compiler::Output processGraph(const Compiler::Input& input, const metadata::Catalogue& base, bool analyse)
{
	Compiler::Output output;
	Parser parser(input.source);
	parser.graphId = output.model.graphId = input.graphId;
	if (input.available)
		for (const auto& entry : *input.available) output.model.availableImports.add(entry.first);
	const std::map<int, GraphAST::Trace>* origins = nullptr;
	auto failed = [&](const PassBase& pass)
	{
		output.errors.addArray(pass.getErrors([&](UriError& error, int offset)
		{
			error.fillLocation(input.locationAt(offset));
			if (origins && origins->count(offset))
				for (const auto& frame : origins->at(offset))
					error.callstack.emplace_back(frame.first, input.locationAt(frame.second));
			if (error.callstack.empty())
				for (const auto& d : parser.ast.definitions)
					if (offset >= d.offset && offset < d.end)
						error.callstack.emplace_back(d.name, input.locationAt(d.offset));
		}));
		return !pass.wasOk();
	};

	parser.parse();
	ModelBuilder builder{ input, output.model, parser.ast };
	failed(parser);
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
	normalizer.recoverCables = analyse;
	auto instance = normalizer.normalize();
	origins = &normalizer.origins;
	if (failed(normalizer) && !normalizer.linked) return output;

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

	NetworkWriter writer(catalogue);
#if HISE_DSL_EXPERIMENTAL
	if (input.networkOnly)
	{
		writer.input = &input;
		writer.sourceMap = &output.sourceMap;
	}
#endif
	auto network = writer.createDspNetwork(instance);
	if (failed(writer)) return output;
	output.network = network;
	if (input.networkOnly) return output;
	DBG(network.createXml()->createDocument(""));

	// Prototype round trip. Reconstructed DSL is not executable SNEX.
	NetworkReader reader(catalogue);
	auto reconstructed = reader.read(network);
	if (failed(reader)) return output;

	Simplifier simplifier(catalogue);
	simplifier.simplify(reconstructed);
	if (failed(simplifier)) return output;

	Emitter emitter;
	for (const auto& name : output.model.instantiated)
		emitter.imports[output.model.imports.at(name).factoryPath] = name;
	auto code = emitter.emitCode(reconstructed);
	if (failed(emitter)) return output;
	DBG(code);

	auto error = UriError::fail("sn_graph error: SNEX generation not implemented");
	error.fillLocation(input.locationAt(instance.offset));
	output.errors.add(error);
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
	Emitter emitter;
	input.source = emitter.emitCode(ast);
	if (!emitter.wasOk()) return failure(emitter);
	input.networkOnly = true;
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
