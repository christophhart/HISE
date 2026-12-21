namespace scriptnode
{
namespace dsl
{

struct NetworkWriter : public PassBase
{
	NetworkWriter(GraphAST::Ptr root_):
	  root(root_)
	{}

	ValueTree createDspNetwork()
	{
		ValueTree n(PropertyIds::Network);
		n.setProperty(PropertyIds::ID, root->id.toString(), nullptr);

		ValueTree c(PropertyIds::Node);
		c.setProperty(PropertyIds::ID, root->id.toString(), nullptr);
		c.setProperty(PropertyIds::FactoryPath, "container.chain", nullptr);
		c.setProperty(PropertyIds::Comment, root->graph->comment, nullptr);

		c.addChild(createNodes(root->graph->nodes), -1, nullptr);
		c.setProperty(PropertyIds::Name, root->graph->id.toString(), nullptr);
		n.addChild(c, -1, nullptr);

		if (root->metadata != nullptr)
			writeProperties(n, root->metadata->properties);
		processed = true;
		return n;
	}

private:

	void writeProperties(ValueTree& v, const GraphAST::PropertyItem::List& properties,
	                     bool isWrapper = false) const
	{
		for (auto p : properties)
		{
			if (isWrapper && p->key.second == Identifier("factor")) continue;
			if (p->key.first == -1)
			{

				auto snProp = NetworkHelpers::convertPropertyId(false, p->key.second);

				if (snProp.isNodeProperty)
				{
					auto pid = snProp.id.toString();

					auto propTree = v.getOrCreateChildWithName(PropertyIds::Properties, nullptr);
					auto pt = propTree.getChildWithProperty(PropertyIds::ID, pid);

					if (pt.isValid())
						pt.setProperty(PropertyIds::Value, p->value, nullptr);
					else
					{
						ValueTree prop(PropertyIds::Property);
						prop.setProperty(PropertyIds::ID, pid, nullptr);
						prop.setProperty(PropertyIds::Value, p->value, nullptr);
						propTree.addChild(prop, -1, nullptr);
					}
				}
				else
				{
					v.setProperty(snProp.id, p->value, nullptr);
				}
			}
		}
	}

	ValueTree createParameters(const GraphAST::ParameterItem::List& pList)
	{
		ValueTree pTree(PropertyIds::Parameters);

		for (auto pp : pList)
		{
			ValueTree p(PropertyIds::Parameter);

			p.setProperty(PropertyIds::ID, pp->scheme.info.getId(), nullptr);
			p.setProperty(PropertyIds::Value, pp->scheme.info.defaultValue, nullptr);

			auto rng = pp->scheme.info.toRange();
			RangeHelpers::storeDoubleRange(p, rng, nullptr);

			p.setProperty(PropertyIds::DefaultValue, pp->scheme.info.defaultValue, nullptr);

			pTree.addChild(p, -1, nullptr);
		}

		return pTree;
	}

	ValueTree createNode(GraphAST::NodeItem::Ptr node)
	{
		ValueTree n(PropertyIds::Node);
		n.setProperty(PropertyIds::ID, node->nodeId.toString(), nullptr);
		n.setProperty(PropertyIds::FactoryPath, node->getFactoryPath(GraphAST::NodeItem::PathFormat::FactoryPath), nullptr);

		// The wrapper factor is already encoded in its factory path.
		writeProperties(n, node->properties, dynamic_cast<GraphAST::WrapNodeItem*>(node.get()) != nullptr);

		n.addChild(createNodes(node->children), -1, nullptr);

		n.addChild(createParameters(node->parameters), -1, nullptr);

		return n;
	}

	ValueTree createNodes(const GraphAST::NodeItem::List& list)
	{
		ValueTree gn(PropertyIds::Nodes);

		for (auto n : list)
		{
			gn.addChild(createNode(n), -1, nullptr);
		}

		return gn;
	}

	GraphAST::Ptr root;
};

} // namespace dsl
} // namespace scriptnode
