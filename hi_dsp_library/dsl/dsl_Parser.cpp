namespace scriptnode
{
namespace dsl
{

#define SCRIPTNODE_GRAPH_KEYWORDS(X) X(using_, "using") X(define_, "define") X(network, "network")
#define SCRIPTNODE_GRAPH_OPERATORS(X) X(at, "@") X(range, "..") X(cable, "=>") X(matchRange, "<=>")

struct GraphToken : public hise::BaseToken
{
	static constexpr bool hasRangeOperator = true;
	HISE_TOKEN_VOCABULARY(SCRIPTNODE_GRAPH_KEYWORDS, SCRIPTNODE_GRAPH_OPERATORS)
};

#undef SCRIPTNODE_GRAPH_KEYWORDS
#undef SCRIPTNODE_GRAPH_OPERATORS

struct Parser : public TokenIterator<GraphToken>, public PassBase
{
	using T = GraphToken;
	using Expression = GraphAST::Expression;
	using Property = GraphAST::Property;
	using Properties = GraphAST::Properties;
	using Outputs = GraphAST::Outputs;
	using Stage = GraphAST::Stage;
	using Row = GraphAST::Row;

	explicit Parser(const String& source) : TokenIterator<T>(source) {}

	void parse()
	{
		while (!isEOF())
		{
			try
			{
				parseDeclaration();
			}
			catch (const TokenLocation::Error& e)
			{
				errors.push_back(e);
				skipToStatementBoundary();
			}
		}
		if (errors.empty() && ast.id.isEmpty()) errors.push_back({ getOffset(), "Missing network declaration" });
		processed = true;
	}

	GraphAST ast;

private:
	String identifier() { return parseIdentifier().toString(); }

	void parseDeclaration()
	{
		const int start = getOffset();
		const auto keyword = currentType;
		const auto comment = lastComment;
		lastComment.clear();

		if (matchIf(T::using_) || matchIf(T::define_))
		{
			const bool instance = keyword == T::define_;
			if (instance) match(T::at);
			const auto name = identifier();
			if (ast.declarations.count(name)) location.throwError("Duplicate declaration: " + name);
			match(T::assign_);
			auto expression = parseExpression();
			attachComment(expression, comment);
			ast.declarations.emplace(name, GraphAST::Declaration{ instance, start, std::move(expression) });
		}
		else if (matchIf(T::dot) || matchIf(T::at))
		{
			auto& blocks = keyword == T::dot ? ast.classes : ast.selectors;
			const auto name = identifier();
			if (blocks.count(name)) location.throwError("Duplicate property block: " + name);
			parseProperties(blocks[name], false);
		}
		else if (matchIf(T::network))
		{
			if (ast.id.isNotEmpty()) location.throwError("Duplicate network declaration");
			ast.offset = start;
			ast.id = identifier();
			parseProperties(ast.properties, false, true);
			if (ast.graph.path.isEmpty()) location.throwError("Missing Graph property");
		}
		else
			location.throwError("Expected using, define, network, .class or @id");

		lastComment.clear();
		match(T::semicolon);
	}

	static void attachComment(Expression& node, const String& comment)
	{
		if (comment.isEmpty() || GraphAST::find(node.properties, "Comment")) return;
		const auto text = comment.substring(2);
		node.properties.push_back({ "Comment", text.trim(), node.offset });
	}

	void parseProperties(Properties& list, bool bracket, bool root = false)
	{
		match(bracket ? T::openBracket : T::openBrace);
		const auto end = bracket ? T::closeBracket : T::closeBrace;
		while (currentType != end)
		{
			Property item;
			item.offset = getOffset();
			if (matchIf(T::dot))
			{
				item.kind = Property::Import;
				item.key = "." + identifier();
			}
			else if (bracket && matchIf(T::at))
			{
				item.key = "ID";
				item.value = identifier();
			}
			else
			{
				item.key = identifier();
				if (item.key == "ID" || item.key == "FactoryPath")
					location.throwError("Use @id and the node type, not " + item.key);
				if (!matchIf(T::colon))
				{
					parseProperties(item.fields, true);
					if (item.fields.empty()) location.throwError("Expected parameter fields");
				}
				else if (root && item.key == "Graph")
				{
					if (ast.graph.path.isNotEmpty()) location.throwError("Duplicate Graph property");
					ast.graph = parseExpression();
					match(T::semicolon);
					continue;
				}
				else if (item.key == "Parameters" || item.key == "Connections" || item.key == "ExternalData")
					parseCollection(item);
				else if (item.key == "Range")
				{
					Array<var> values;
					do
					{
						Property v;
						parseValue(v);
						values.add(v.value);
					} while (matchIf(T::range));
					item.value = var(values);
				}
				else
					parseValue(item);
			}

			if (item.kind != Property::Collection && GraphAST::find(list, item.key) != nullptr)
				location.throwError("Duplicate property: " + item.key);
			list.push_back(item);
			if (!bracket) match(T::semicolon);
			else if (!matchIf(T::comma)) break;
		}
		match(end);
	}

	String path()
	{
		auto result = identifier();
		while (matchIf(T::dot)) result << "." << identifier();
		return result;
	}

	int parseIndex()
	{
		match(T::openBracket);
		if (currentType != T::literal || !(currentValue.isInt() || currentValue.isInt64())
		    || (int64)currentValue < 0 || (int64)currentValue > 0x7fffffff)
			location.throwError("Expected a non-negative integer slot index");
		const int index = currentValue;
		skip();
		match(T::closeBracket);
		return index;
	}

	Stage parseStage(bool data)
	{
		Stage stage;
		stage.offset = getOffset();
		stage.reference = matchIf(T::at);
		if (data && !stage.reference) location.throwError("Expected @instance for external data");
		stage.path = path();
		if (data)
		{
			if (currentType == T::openBracket) stage.localIndex = parseIndex();
		}
		else
		{
			if (!stage.reference && currentType == T::openBracket) parseProperties(stage.properties, true);
			if (matchIf(T::cable)) stage.next = parseCable();
		}
		return stage;
	}

	Outputs parseCable(bool data = false)
	{
		if (!matchIf(T::openParen)) return { { parseStage(data) } };
		Outputs outputs;
		do
		{
			auto& slot = outputs.emplace_back();
			if (!data && currentType == T::identifier && currentValue.toString() == "_")
			{
				skip();
				continue;
			}
			do
			{
				if (!data && currentType == T::openParen)
				{
					auto group = parseCable();
					if (group.size() != 1 || group.front().empty()) location.throwError("Expected a fan-out group");
					for (auto& target : group.front()) slot.push_back(std::move(target));
				}
				else slot.push_back(parseStage(data));
			} while (matchIf(T::comma));
		} while (!data && matchIf(T::pipe));
		match(T::closeParen);
		return outputs;
	}

	void parseCollection(Property& item)
	{
		item.kind = Property::Collection;
		item.collection = std::make_shared<std::vector<Row>>();
		match(T::openBrace);
		while (!matchIf(T::closeBrace))
		{
			auto& row = item.collection->emplace_back();
			row.offset = getOffset();
			if (item.key == "ExternalData")
			{
				row.kind = Row::External;
				row.name = identifier();
				row.publicIndex = parseIndex();
				match(T::cable);
				row.outputs = parseCable(true);
			}
			else if (item.key == "Connections")
			{
				row.kind = Row::Connection;
				match(T::at);
				row.name = path();
				match(T::cable);
				row.outputs = parseCable();
			}
			else
			{
				row.name = identifier();
				if (currentType == T::openBracket) parseProperties(row.properties, true);
				row.matchRange = matchIf(T::matchRange);
				if (row.matchRange || matchIf(T::cable)) row.outputs = parseCable();
			}
			match(T::semicolon);
		}
	}

	void parseValue(Property& item)
	{
		if (currentType == T::identifier)
		{
			const auto symbol = identifier();
			if (symbol == "true" || symbol == "false") item.value = symbol == "true";
			else
			{
				item.value = symbol;
				if (item.kind != Property::Positional) item.kind = Property::Symbol;
			}
			return;
		}
		const bool negative = matchIf(T::minus);
		item.value = currentValue;
		if (negative)
		{
			if (item.value.isString()) location.throwError("Expected a number after '-'");
			item.value = -(double)item.value;
		}
		match(T::literal);
	}

	Expression parseExpression(int level = 0)
	{
		if (level == 3) return parseTerm();
		const TokenType operators[] = { T::pipe, T::plus, T::arrow };
		const char* paths[] = { "container.multi", "container.split", "container.chain" };
		auto first = parseExpression(level + 1);
		if (currentType != operators[level]) return first;

		Expression group;
		group.offset = first.offset;
		group.path = paths[level];
		group.serialExpression = level == 2;
		group.children.push_back(std::move(first));
		while (matchIf(operators[level])) group.children.push_back(parseExpression(level + 1));
		return group;
	}

	Expression parseTerm()
	{
		Expression term;
		term.offset = getOffset();
		const auto comment = lastComment;
		lastComment.clear();
		if (matchIf(T::openParen))
		{
			term = parseExpression();
			match(T::closeParen);
			if (currentType == T::openBracket) parseProperties(term.properties, true);
		}
		else
		{
			term.path = path();
			if (matchIf(T::lessThan))
			{
				do
				{
					Property arg;
					arg.kind = Property::Positional;
					arg.offset = getOffset();
					parseValue(arg);
					term.properties.push_back(arg);
				} while (matchIf(T::comma));
				match(T::greaterThan);
			}
			if (currentType == T::openBracket) parseProperties(term.properties, true);
			if (matchIf(T::colon)) term.children.push_back(parseTerm());
		}
		if (matchIf(T::cable)) term.outputs = parseCable();
		attachComment(term, comment);
		return term;
	}
};

} // namespace dsl
} // namespace scriptnode
