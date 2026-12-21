namespace scriptnode
{
namespace dsl
{

#define SCRIPTNODE_GRAPH_KEYWORDS(X) \
	X(using_, "using") X(graph, "graph") X(parameters, "parameters") X(connections, "connections") \
	X(metadata, "metadata") X(externalData, "external_data") X(node, "node")
#define SCRIPTNODE_GRAPH_OPERATORS(X)

struct GraphToken : public hise::BaseToken
{
	HISE_TOKEN_VOCABULARY(SCRIPTNODE_GRAPH_KEYWORDS, SCRIPTNODE_GRAPH_OPERATORS)
};

#undef SCRIPTNODE_GRAPH_KEYWORDS
#undef SCRIPTNODE_GRAPH_OPERATORS

struct Parser : public TokenIterator<GraphToken>,
				public PassBase
{
	Parser(const String& source) :
		TokenIterator<GraphToken>(source)
	{};

	void parse()
	{
		try
		{
			while (!isEOF())
			{
				if (matchIf(GraphToken::graph))
					graphItems.add(parseGraphDefinition(false));
				else if (matchIf(GraphToken::metadata))
				{
					metadataItems.add(parseMetadata(false));
					matchIf(GraphToken::semicolon);
				}
				else if (matchIf(GraphToken::node))
				{
					if (instance != nullptr) location.throwError("Duplicate node declaration");
					instance = parseGraphASTNode();
				}
				else
					location.throwError("Expected a graph, metadata or node declaration");
			}

			if (instance == nullptr) location.throwError("Missing node declaration");

			processed = true;
		}
		catch (TokenLocation::Error& e)
		{
			errors.push_back(e);
		}
	}

	GraphAST::Ptr getAST() const
	{
		return instance;
	}

private:

	void attachComment(Base& p)
	{
		p.comment = lastComment;
		lastComment = {};
	}

	StringArray ids;

	Identifier getAnonymousId(const Identifier& nodeType)
	{
		auto nid = nodeType.toString();

		int idx = 1;

		auto candidate = nid + String(idx);

		while (ids.contains(candidate))
		{
			idx++;
			candidate = nid + String(idx);
		}

		ids.add(candidate);
		return Identifier(candidate);
	}

	using NodePtr =  GraphAST::NodeItem::Ptr;
	using NodeList = GraphAST::NodeItem::List;

	using PropertyPtr  = GraphAST::PropertyItem::Ptr;
	using PropertyList = GraphAST::PropertyItem::List;

	using ContainerType = GraphAST::ContainerType;

	using MetadataPtr  = GraphAST::MetadataItem::Ptr;
	using MetadataList = GraphAST::MetadataItem::List;

	using GraphPtr = GraphAST::GraphItem::Ptr;

	GraphAST::Ptr instance;

	NodePtr parseNodeObject()
	{
		auto loc = location;
		NodePtr node;

		if (matchIf(GraphToken::openParen))
		{
			auto list = parseNodeList();

			match(GraphToken::closeParen);
			return list.getFirst();
		}

		auto baseId = parseIdentifier();

		if (matchIf(GraphToken::dot))
		{
			auto l = new GraphAST::LibraryNodeItem(loc);
			attachComment(*l);
			node = l;

			l->factoryId = baseId;
			l->nodeType = parseIdentifier();
			l->properties = parseProperties(GraphAST::PropertyFormat::TemplateOrParen);

			if (matchIf(GraphToken::openBracket))
			{
				l->nodeId = parseIdentifier();
				match(GraphToken::closeBracket);
			}
			else
			{
				l->nodeId = getAnonymousId(l->nodeType);
			}
		}
		else
		{
			auto wn = new GraphAST::WrapNodeItem(loc);
			attachComment(*wn);
			node = wn;
			wn->wrapType = baseId;

			wn->nodeId = getAnonymousId(baseId);

			wn->properties = parseProperties(GraphAST::PropertyFormat::TemplateOrParen);
			match(GraphToken::colon);

			auto cn = parseNodeObject();

			// scriptnode needs all wrappers to wrap a container.chain
			if (auto container = dynamic_cast<GraphAST::ContainerNodeItem*>(cn.get()))
			{
				if (container->type == ContainerType::Chain)
				{
					wn->children = container->children;
					return node;
				}
			}

			wn->children.add(cn);
		}

		return node;
	}

	ContainerType parseContainerType()
	{
		if (matchIf(GraphToken::arrow))
			return ContainerType::Chain;
		if (matchIf(GraphToken::pipe))
			return ContainerType::Multi;
		if (matchIf(GraphToken::plus))
			return ContainerType::Split;

		return ContainerType::Undefined;
	}

	NodeList parseNodeList()
	{
		auto loc = location;
		NodeList nodes;
		nodes.add(parseNodeObject());
		const auto type = parseContainerType();
		if (type == ContainerType::Undefined) return nodes;

		// Until precedence is settled, require parentheses instead of dropping a mixed operand.
		for (;;)
		{
			nodes.add(parseNodeObject());
			const auto opLocation = location;
			const auto next = parseContainerType();
			if (next == ContainerType::Undefined) break;
			if (next != type) opLocation.throwError("Group mixed graph operators with parentheses");
		}

		auto container = new GraphAST::ContainerNodeItem(loc);
		container->type = type;
		container->children = nodes;
		nodes.clear();
		nodes.add(container);
		return nodes;
	}

	PropertyList parseProperties(GraphAST::PropertyFormat expectedFormat)
	{
		PropertyList properties;

		if (expectedFormat == GraphAST::PropertyFormat::BracedList)
		{
			match(GraphToken::openBrace);

			while (true)
			{
				if (matchesAny(GraphToken::closeBrace, GraphToken::eof, GraphToken::semicolon))
					break;

				PropertyPtr newItem = new GraphAST::PropertyItem(location);
				attachComment(*newItem);
				newItem->format = expectedFormat;
				newItem->key = { -1, parseIdentifier() };
				match(GraphToken::colon);
				newItem->value = currentValue;
				properties.add(newItem);
				match(GraphToken::literal);

				if (!matchIf(GraphToken::comma))
					break;
			}

			match(GraphToken::closeBrace);
			return properties;
		}
		else
		{
			if (matchIf(GraphToken::openParen))
			{
				while (true)
				{
					if (matchesAny(GraphToken::closeParen, GraphToken::eof, GraphToken::semicolon))
						break;

					PropertyPtr newItem = new GraphAST::PropertyItem(location);
					attachComment(*newItem);
					newItem->key = { -1, parseIdentifier() };
					newItem->format = GraphAST::PropertyFormat::Parenthesis;
					match(GraphToken::colon);
					newItem->value = currentValue;
					match(GraphToken::literal);
					properties.add(newItem);

					if (!matchIf(GraphToken::comma))
						break;
				}

				match(GraphToken::closeParen);
				return properties;
			}

			if (matchIf(GraphToken::lessThan))
			{
				int idx = 0;

				while (true)
				{
					if (matchesAny(GraphToken::greaterThan, GraphToken::eof, GraphToken::semicolon))
						break;

					PropertyPtr newItem = new GraphAST::PropertyItem(location);
					attachComment(*newItem);
					newItem->key = { idx++, Identifier() };
					newItem->format = GraphAST::PropertyFormat::TemplateParameter;

					newItem->value = currentValue;
					match(GraphToken::literal);
					properties.add(newItem);
					if (!matchIf(GraphToken::comma)) break;
				}

				match(GraphToken::greaterThan);
			}
		}

		return properties;
	}

	MetadataPtr parseMetadata(bool allowExisting)
	{
		Identifier id;

		auto loc = location;

		if (currentType == GraphToken::identifier)
		{
			id = parseIdentifier();

			for (auto existing : metadataItems)
			{
				if (existing->id == id)
				{
					if (allowExisting)
						return existing;
					else
						location.throwError("Duplicate metadata definition");
				}
			}
		}

		MetadataPtr p = new GraphAST::MetadataItem(loc);
		attachComment(*p);
		p->id = id;
		p->properties = parseProperties(GraphAST::PropertyFormat::BracedList);
		return p;
	}

	GraphPtr parseGraphDefinition(bool allowExisting)
	{

		auto loc = location;

		auto id = parseIdentifier();

		for (auto existing : graphItems)
		{
			if (existing->id == id)
			{
				if (allowExisting)
					return existing;
				else
					location.throwError("Duplicate graph definition");
			}
		}

		GraphPtr gi = new GraphAST::GraphItem(loc);

		attachComment(*gi);

		gi->id = id;
		gi->properties = parseProperties(GraphAST::PropertyFormat::TemplateOrParen);

		if (matchIf(GraphToken::assign_))
		{
			gi->nodes = parseNodeList();

			match(GraphToken::semicolon);
		}
		else if (matchIf(GraphToken::openBrace))
		{
			gi->nodes = parseNodeList();

			match(GraphToken::closeBrace);
			matchIf(GraphToken::semicolon);
		}

		return gi;
	}

	GraphAST::Ptr parseGraphASTNode()
	{
		GraphAST::Ptr g = new GraphAST(location);

		attachComment(*g);

		g->id = parseIdentifier();

		match(GraphToken::openBrace);

		while (true)
		{
			if (matchesAny(GraphToken::eof, GraphToken::closeBrace))
				break;

			if (matchIf(GraphToken::graph))
			{
				match(GraphToken::colon);
				g->graph = parseGraphDefinition(true);
				continue;
			}
			if (matchIf(GraphToken::metadata))
			{
				match(GraphToken::colon);
				g->metadata = parseMetadata(true);
				continue;
			}

			if (!matchIf(GraphToken::comma))
				break;
		}

		match(GraphToken::closeBrace);
		match(GraphToken::semicolon);

		return g;
	}

	GraphAST::GraphItem::List graphItems;
	GraphAST::MetadataItem::List metadataItems;
};

} // namespace dsl
} // namespace scriptnode
