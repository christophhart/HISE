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

struct Validator : public PassBase
{
	Validator(GraphAST::Ptr root_, const docs::Catalogue& catalogue_) :
	  root(root_),
	  catalogue(catalogue_)
	{}

	void validate()
	{
		if (root->graph == nullptr || root->graph->nodes.isEmpty())
			errors.push_back({ root->getCharIndex(), "Expected a non-empty graph" });
		else
			validateGraph(root->graph);
		processed = true;
	}

private:

	void validateNode(GraphAST::NodeItem::Ptr node)
	{
		auto path = node->getFactoryPath(GraphAST::NodeItem::PathFormat::DocScheme);

		if (auto n = catalogue.find(path))
		{
			node->scheme = *n;

			for (const auto& p : node->scheme.parameters)
			{
				bool present = false;
				for (auto existing : node->parameters)
					if (existing->getId().toString() == p.info.getId()) present = true;

				if (present) continue;
				auto np = new GraphAST::ParameterItem(node->index);
				np->scheme = p;
				node->parameters.add(np);
			}
		}
		else
			errors.push_back({ node->getCharIndex(), "Unknown node " + path});

		for (auto n : node->children)
		{
			validateNode(n);
		}
	}

	void validateGraph(GraphAST::GraphItem::Ptr g)
	{
		for (auto n : g->nodes)
			validateNode(n);
	}

	GraphAST::Ptr root;
	const docs::Catalogue& catalogue;
};

Compiler::Output Compiler::compile(const Input& input, const docs::Catalogue& catalogue)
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

	auto instance = parser.getAST();
	Validator validator(instance, catalogue);
	validator.validate();
	if (failed(validator)) return output;

	NetworkWriter writer(instance);
	auto network = writer.createDspNetwork();
	if (failed(writer)) return output;
	DBG(network.createXml()->createDocument(""));

	// Prototype round trip. Reconstructed DSL is not executable SNEX.
	NetworkReader reader(network);
	reader.processNetwork();
	if (failed(reader)) return output;

	Emitter emitter(reader.getAST());
	auto code = emitter.emitCode();
	if (failed(emitter)) return output;
	DBG(code);

	auto error = UriError::fail("sn_graph error: SNEX generation not implemented");
	error.fillLocation(input.locationAt(instance->getCharIndex()));
	error.sourceType = UriError::Compilation;
	output.errors.add(error);

	return output;
}

} // namespace dsl
} // namespace scriptnode
