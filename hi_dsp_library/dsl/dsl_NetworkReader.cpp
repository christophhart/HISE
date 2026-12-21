namespace scriptnode
{
namespace dsl
{

struct NetworkReader : public PassBase
{
	NetworkReader(const ValueTree& v_):
	  v(v_)
	{}

	void processNetwork()
	{
		instance = new GraphAST(nodeIndex++);

		instance->id = v[PropertyIds::ID].toString();
		instance->metadata = createMetadata(v);
		instance->graph = createGraph(v.getChildWithName(PropertyIds::Node));

		processed = true;
	}

	GraphAST::Ptr getAST() const { return instance; }

private:

	int nodeIndex = 0;

	using NodePtr = GraphAST::NodeItem::Ptr;
	using NodeList = GraphAST::NodeItem::List;

	using PropertyPtr = GraphAST::PropertyItem::Ptr;
	using PropertyList = GraphAST::PropertyItem::List;

	using ContainerType = GraphAST::ContainerType;

	using MetadataPtr = GraphAST::MetadataItem::Ptr;
	using MetadataList = GraphAST::MetadataItem::List;

	using ParameterPtr = GraphAST::ParameterItem::Ptr;
	using ParameterList = GraphAST::ParameterItem::List;

	using GraphPtr = GraphAST::GraphItem::Ptr;

	NodeList createNodes(const ValueTree& nodes)
	{
		NodeList list;

		for (auto n : nodes)
		{
			NodePtr node;

			const int index = nodeIndex++;
			auto mt = createMetadata(n);

			auto p = n[PropertyIds::FactoryPath].toString();

			if (p.startsWith("container."))
			{
				GraphAST::ContainerType ct = GraphAST::ContainerType::Undefined;

				if (p == "container.split") ct = ContainerType::Split;
				if (p == "container.chain") ct = ContainerType::Chain;
				if (p == "container.multi") ct = ContainerType::Multi;

				if (ct != GraphAST::ContainerType::Undefined)
				{
					auto cn = new GraphAST::ContainerNodeItem(index);
					node = cn;
					cn->type = ct;
				}
				else
				{
					auto wn = new GraphAST::WrapNodeItem(index);
					node = wn;
					if (!wn->parseFactoryPath(p))
					{
						errors.push_back({ index, "Unsupported container: " + p });
						continue;
					}
				}
			}
			else
			{
				auto ln = new GraphAST::LibraryNodeItem(index);

				ln->factoryId = p.upToFirstOccurrenceOf(".", false, false);
				ln->nodeType = p.fromLastOccurrenceOf(".", false, false);

				node = ln;
			}

			node->properties.addArray(mt->properties);
			node->nodeId = n[PropertyIds::ID].toString();
			node->comment = n[PropertyIds::Comment].toString();
			node->parameters = createParameterList(n.getChildWithName(PropertyIds::Parameters));
			node->children = createNodes(n.getChildWithName(PropertyIds::Nodes));

			list.add(node);
		}

		return list;
	}

	GraphPtr createGraph(const ValueTree& rootNode)
	{
		GraphPtr g = new GraphAST::GraphItem(nodeIndex);

		g->nodes = createNodes(rootNode.getChildWithName(PropertyIds::Nodes));

		auto mt = createMetadata(rootNode);

		g->properties = mt->properties;
		g->id = rootNode[PropertyIds::Name].toString();
		if (!g->id.isValid()) g->id = "signal";
		g->comment = rootNode[PropertyIds::Comment].toString();
		return g;
	}

	ParameterList createParameterList(const ValueTree& pTree)
	{
		ParameterList l;

		for (auto p : pTree)
		{
			ParameterPtr pp = new GraphAST::ParameterItem(nodeIndex);
			pp->scheme.info = parameter::pod(p);
			l.add(pp);
		}

		return l;
	}

	MetadataPtr createMetadata(const ValueTree& v)
	{
		MetadataPtr mt = new GraphAST::MetadataItem(nodeIndex);

		static const Array<Identifier> noMetadataProperties({
			PropertyIds::ID,
			PropertyIds::Comment,
			PropertyIds::Name,
			PropertyIds::FactoryPath
		});

		for(int i = 0; i < v.getNumProperties(); i++)
		{
			auto id = v.getPropertyName(i);

			if (noMetadataProperties.contains(id))
				continue;

			PropertyPtr p = new GraphAST::PropertyItem(nodeIndex);
			p->value = v[id];

			id = NetworkHelpers::convertPropertyId(true, id).id;
			p->key = { -1, id };

			p->format = v.hasType(PropertyIds::Network) ? GraphAST::BracedList : GraphAST::Parenthesis;

			mt->properties.add(p);
		}

		return mt;
	}

	ValueTree v;
	GraphAST::Ptr instance;
};

} // namespace dsl
} // namespace scriptnode
