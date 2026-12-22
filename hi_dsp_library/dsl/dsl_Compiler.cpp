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
		if (failed(parser)) return output;
		metadata::Catalogue empty;
		Validator validator(parser.ast, empty);
		validator.validate();
		if (failed(validator)) return output;
		ModelBuilder{ input, output.model, parser.ast }.collect();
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

static Compiler::Output processGraph(const Compiler::Input& input, const metadata::Catalogue& catalogue, bool analyse)
{
	Compiler::Output output;
	Parser parser(input.source);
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
	if (failed(parser))
	{
		if (analyse) builder.collect();
		return output;
	}

	Validator validator(parser.ast, catalogue);
	validator.validate();
	if (analyse) builder.collect();
	if (failed(validator)) return output;

	Normalizer normalizer(parser.ast, catalogue);
	normalizer.recoverCables = analyse;
	auto instance = normalizer.normalize();
	origins = &normalizer.origins;
	if (failed(normalizer) && !normalizer.linked) return output;

	CableTypeResolver{ catalogue, output.findings }.resolve(instance, analyse ? &builder : nullptr);
	Autofixer::report(input, output);
	if (analyse)
	{
		output.node.factoryPath = instance.id;
		return output;
	}

	NetworkWriter writer(catalogue);
	auto network = writer.createDspNetwork(instance);
	if (failed(writer)) return output;
	DBG(network.createXml()->createDocument(""));

	// Prototype round trip. Reconstructed DSL is not executable SNEX.
	NetworkReader reader(catalogue);
	auto reconstructed = reader.read(network);
	if (failed(reader)) return output;

	Simplifier simplifier(catalogue);
	simplifier.simplify(reconstructed);
	if (failed(simplifier)) return output;

	Emitter emitter;
	auto code = emitter.emitCode(reconstructed);
	if (failed(emitter)) return output;
	DBG(code);

	auto error = UriError::fail("sn_graph error: SNEX generation not implemented");
	error.fillLocation(input.locationAt(instance.offset));
	error.sourceType = UriError::Compilation;
	output.errors.add(error);
	return output;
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
