namespace scriptnode
{
namespace dsl
{

/** Emit canonical DSL, not generated SNEX. */
struct Emitter : public PassBase
{
	explicit Emitter(GraphAST::Ptr instance_) : instance(instance_) {}

	String emitCode()
	{
		String code;
		const auto graph = instance->graph;
		if (graph->comment.isNotEmpty())
			code << graph->comment << newLine;

		code << GraphToken::graph << " " << graph->id << " = ";
		code << emitNodes(graph->nodes, ContainerType::Chain) << ";" << newLine << newLine;
		code << GraphToken::node << " " << instance->id << newLine << "{" << newLine;
		code << "    " << GraphToken::graph << ": " << graph->id;

		if (instance->metadata != nullptr && !instance->metadata->properties.isEmpty())
		{
			code << "," << newLine << "    " << GraphToken::metadata << ": ";
			code << emitProperties(instance->metadata->properties);
		}

		code << newLine << "};" << newLine;
		processed = true;
		return code;
	}

private:
	using ContainerType = GraphAST::ContainerType;

	String emitProperties(const GraphAST::PropertyItem::List& properties) const
	{
		if (properties.isEmpty()) return {};

		const auto format = properties.getFirst()->format;
		StringArray values;
		for (auto p : properties)
		{
			String entry;
			if (p->key.first == -1)
				entry << p->key.second << ": ";
			entry << JSON::toString(p->value, true);
			values.add(entry);
		}

		const auto text = values.joinIntoString(", ");
		if (format == GraphAST::BracedList) return "{ " + text + " }";
		if (format == GraphAST::TemplateParameter) return "<" + text + ">";
		return "(" + text + ")";
	}

	String emitNodes(const GraphAST::NodeItem::List& nodes, ContainerType type) const
	{
		StringArray terms;
		for (auto node : nodes)
			terms.add(emitNode(node));

		const auto op = type == ContainerType::Multi ? GraphToken::pipe
			: type == ContainerType::Split ? GraphToken::plus : GraphToken::arrow;
		return terms.joinIntoString(String(" ") + op + " ");
	}

	String emitNode(GraphAST::NodeItem::Ptr node) const
	{
		String code;
		if (auto container = dynamic_cast<GraphAST::ContainerNodeItem*>(node.get()))
			code << "(" << emitNodes(node->children, container->type) << ")";
		else if (auto wrapper = dynamic_cast<GraphAST::WrapNodeItem*>(node.get()))
		{
			code << wrapper->wrapType << emitProperties(node->properties) << ":";
			const auto body = emitNodes(node->children, ContainerType::Chain);
			code << (node->children.size() == 1 ? body : "(" + body + ")");
		}
		else if (auto leaf = dynamic_cast<GraphAST::LibraryNodeItem*>(node.get()))
		{
			code << leaf->factoryId << "." << leaf->nodeType << emitProperties(node->properties);
			if (node->nodeId.isValid()) code << "[" << node->nodeId << "]";
		}

		return code;
	}

	GraphAST::Ptr instance;
};

} // namespace dsl
} // namespace scriptnode
