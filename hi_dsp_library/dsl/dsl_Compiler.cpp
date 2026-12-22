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

Compiler::Output Compiler::compile(const Input& input, const metadata::Catalogue& catalogue)
{
	Output output;
	auto failed = [&](const PassBase& pass)
	{
		output.errors.addArray(pass.getErrors([&](int offset) { return input.locationAt(offset); }));
		return !pass.wasOk();
	};

	Parser parser(input.source);
	parser.parse();
	if (failed(parser)) return output;

	Validator validator(parser.ast, catalogue);
	validator.validate();
	if (failed(validator)) return output;

	Normalizer normalizer(parser.ast, catalogue);
	auto instance = normalizer.normalize();
	if (failed(normalizer)) return output;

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

} // namespace dsl
} // namespace scriptnode
