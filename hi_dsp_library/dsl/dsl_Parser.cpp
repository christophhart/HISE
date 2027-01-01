namespace scriptnode
{
namespace dsl
{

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
			const auto count = ast.definitions.size();
			try
			{
				parseDeclaration();
			}
			catch (const TokenLocation::Error& e)
			{
				errors.push_back(e);
				skipToStatementBoundary();
			}
			// A recovered declaration must not leak its formals into the next statement.
			if (ast.definitions.size() > count) ast.definitions.back().end = getOffset();
		}
		for (const auto& symbol : unresolved)
			if (ast.constants.count(symbol.first))
				errors.push_back({ symbol.second, "Declare constant before use: " + symbol.first });
		for (auto& test : ast.tests)
		{
			if (test.suiteName.isNotEmpty() || test.description.isNotEmpty()) continue;
			StringArray names;
			auto collect = [&](auto& self, const Outputs& outputs) -> void
			{
				for (const auto& slot : outputs)
					for (const auto& stage : slot)
					{
						if (!stage.reference && ast.declarations.count(stage.path))
							names.addIfNotAlreadyThere(stage.path);
						self(self, stage.next);
					}
			};
			collect(collect, test.input.outputs);
			if (names.size() == 1)
			{
				const auto at = ast.declarations.at(names[0]).offset;
				if (auto it = ast.declarationComments.find(at); it != ast.declarationComments.end())
					test.description = description(it->second);
			}
		}
		if (!library && errors.empty() && ast.id.isEmpty() && ast.tests.empty())
			errors.push_back({ getOffset(), interfaceOnly ? "Missing parameter export" : "Missing graph export" });
		processed = true;
	}

	struct Directive
	{
		StringArray parts;
		String alias, pin, comment;
		int offset = 0, end = 0, aliasOffset = -1;
		bool wildcard = false, relative = false;
	};

	std::vector<Directive> imports, exports;
	std::map<String, int> nativeExports;
	bool binding = false, library = false;
	GraphAST ast;
	bool interfaceOnly = false, recoverMembers = false;
	String graphId;

private:
	String identifier() { return parseIdentifier().toString(); }

	static String qualifiedName(TokenIterator<T>& tokens, int& end)
	{
		end = tokens.getOffset() + tokens.currentValue.toString().length();
		auto name = tokens.parseIdentifier().toString();

		while (tokens.currentType == T::doubleColon || tokens.currentType == T::dot)
		{
			name << (tokens.currentType == T::dot ? "." : "::");
			tokens.skip();
			end = tokens.getOffset() + tokens.currentValue.toString().length();
			name << tokens.parseIdentifier().toString();
		}

		return name;
	}

	Directive directive(bool exporting)
	{
		Directive result;
		result.offset = getOffset();

		if (exporting && matchIf(T::mul))
		{
			result.wildcard = true;
			return result;
		}

		result.end = getOffset() + currentValue.toString().length();
		result.relative = !exporting && currentType == T::colon;
		result.parts.add(result.relative ? graphId : identifier());

		if (!exporting && currentType == T::colon)
		{
			// Read the tuple as text before the scalar lexer combines components into a float.
			const auto start = p;

			for (int i = 0; i < 3; ++i)
			{
				if (i != 0 && *p == '.') ++p;
				else if (i != 0) location.throwError("Expected an exact version, e.g. :1.5.0");

				if (*p < '0' || *p > '9') location.throwError("Expected an exact version, e.g. :1.5.0");
				while (*p >= '0' && *p <= '9') ++p;
			}

			result.pin = String(start, p);
			result.end = getOffset() + 1 + result.pin.length();
			skip();
		}

		while (matchIf(T::doubleColon) || matchIf(T::dot))
		{
			if (exporting && currentType == T::mul)
			{
				result.wildcard = true;
				skip();
				return result;
			}

			result.end = getOffset() + currentValue.toString().length();
			result.parts.add(identifier());
		}

		if (currentType == T::identifier && currentValue.toString() == "as")
		{
			skip();
			result.aliasOffset = getOffset();
			result.alias = identifier();
		}

		return result;
	}

	std::map<String, int> unresolved;
	using Constant = GraphAST::Constant;
	using Transform = GraphAST::Transform;

	const Constant* constant() const
	{
		if (currentType != T::identifier) return nullptr;
		auto it = ast.constants.find(currentValue.toString());
		return it == ast.constants.end() ? nullptr : &it->second;
	}

	void capture(Constant& body, bool braces)
	{
		const auto start = braces ? p : location.location;
		body.braced = braces;
		body.offset = getOffset() + (braces ? 1 : 0);
		if (braces) match(T::openBrace);
		const auto end = braces ? T::closeBrace : T::semicolon;
		skipToBoundary({ end });
		if (currentType != end) location.throwError("Unterminated constant or inline expression");
		body.content = String(start, location.location);
		auto tokens = TokenIterator<T>(body.content);
		while (!tokens.isEOF())
		{
			if (binding && tokens.currentType == T::identifier)
			{
				const int at = tokens.getOffset();
				int last = at;
				const auto name = qualifiedName(tokens, last);
				ast.names.push_back({ name, "", {}, body.offset + at, -1, body.offset + last });
				continue;
			}

			if (tokens.currentType == T::identifier)
				ast.names.push_back({ tokens.currentValue.toString(), "", {}, body.offset + tokens.getOffset() });
			tokens.skip();
		}
		if (body.content.trim().isEmpty()) location.throwError("Empty expression");
		if (braces) skip();
	}

	using Comment = GraphAST::Comment;

	Comment leadingComment() const
	{
		if (leadingCommentStart.getAddress() == nullptr) return {};
		const auto distance = CharacterFunctions::lengthUpTo(leadingCommentStart, location.location);
		return { lastComment, getOffset() - (int)distance };
	}

	void document(int at, const Comment& comment)
	{
		if (comment.raw.isNotEmpty()) ast.declarationComments.emplace(at, comment);
	}

	void parseConstant(const Comment& comment)
	{
		Constant body;
		body.declaredAt = getOffset();
		const auto type = identifier();
		if (interfaceOnly && type != "range" && type != "value")
			location.throwError("Only value and range constants are allowed in #parameters");
		if (type == "sweep")
		{
			const int at = getOffset();
			const auto name = identifier();
			if (nameTaken(name) || name == "true" || name == "false")
				throw TokenLocation::Error{ at, "Invalid or duplicate constant: " + name };
			ast.definitions.push_back({ name, at });
			document(at, comment);
			ast.sweeps.emplace(name, parseSweepList());
			return;
		}
		if (type == "value") body.kind = Constant::Value;
		else if (type == "range") body.kind = Constant::Range;
		else if (type == "expr") body.kind = Constant::Formula;
		else if (type == "convert") body.kind = Constant::Convert;
		else if (type == "operator") body.kind = Constant::Operator;
		else location.throwError("Expected value, sweep, range, expr, convert or operator after const");
		const auto at = getOffset();
		const auto name = identifier();
		ast.definitions.push_back({ name, at });
		document(at, comment);
		body.trace.emplace_back(name, at);
		if (nameTaken(name) || name == "true" || name == "false")
			location.throwError("Invalid or duplicate constant: " + name);
		if (matchIf(T::lessThan))
		{
			if (body.kind == Constant::Value) location.throwError("const value cannot take arguments");
			do
			{
				document(getOffset(), leadingComment());
				ast.definitions.back().formals[currentValue.toString()] = getOffset();
				if (!body.formals.addIfNotAlreadyThere(identifier())) location.throwError("Duplicate scalar argument");
			} while (matchIf(T::comma));
			match(T::greaterThan);
		}
		const bool braces = currentType == T::openBrace;
		if (!braces && body.kind != Constant::Range && body.kind != Constant::Value)
			location.throwError("Use a braced body for const " + type);
		if (!braces) match(T::assign_);
		if (body.kind == Constant::Value)
		{
			if (braces) skip();
			body.offset = getOffset();
			Property item;
			parseValue(item, true);
			body.literal = item.value;
			if (braces) match(T::closeBrace);
		}
		else capture(body, braces);
		ast.constants.emplace(name, std::move(body));
	}

	Transform transform()
	{
		Transform use;
		if (currentType == T::openBrace) capture(use.body, true);
		else
		{
			ast.names.push_back({ currentValue.toString(), "", {}, getOffset() });
			use.body = *constant();
			const auto name = identifier();
			if (matchIf(T::lessThan))
			{
				do
				{
					if (use.body.kind == Constant::Convert && constant() && constant()->kind == Constant::Formula)
					{
						auto formula = transform();
						use.formulas[use.arguments.size()] = Evaluator(ast, formula).formula();
						use.arguments.add(var());
						continue;
					}
					Property arg;
					parseValue(arg);
					if (arg.kind == Property::Symbol) location.throwError("Expected a scalar argument");
					use.arguments.add(arg.value);
				} while (matchIf(T::comma));
				match(T::greaterThan);
			}
			if (use.arguments.size() != use.body.formals.size())
				location.throwError(name + " expects " + String(use.body.formals.size()) + " scalar arguments");
		}
		return use;
	}

	template <class Term> void parseTransform(Term& term)
	{
		term.path = "$transform";
		term.transform = std::make_shared<Transform>(transform());
	}

	void parseDeclaration()
	{
		const int start = getOffset();
		const auto keyword = currentType;
		const auto comment = leadingComment();

		if (interfaceOnly && currentType == T::export_)
		{
			if (ast.id.isNotEmpty()) location.throwError("Duplicate parameter export");
			skip();
			ast.id = "Parameters";
			ast.graph.path = "empty";
			Property parameters{ "Parameters", {}, start };
			parseCollection(parameters);
			ast.properties.push_back(std::move(parameters));
			matchIf(T::semicolon);
			return;
		}
		if (interfaceOnly && currentType != T::const_ && currentType != T::using_)
			location.throwError("Expected const, using or export in #parameters");
		if (currentType == T::identifier && currentValue.toString() == "run")
		{
			parseTest(comment);
			return;
		}
		if (binding && matchIf(T::import_))
			imports.push_back(directive(false));
		else if (library && matchIf(T::export_))
		{
			if (currentType == T::identifier && currentValue.toString() == "namespace")
			{
				skip();
				const int at = getOffset();
				const auto name = identifier();

				if (!nativeExports.emplace(name, at).second)
					throw TokenLocation::Error{ at, "Duplicate namespace export " + name };
			}
			else
			{
				exports.push_back(directive(true));
				exports.back().comment = comment.raw;
			}
		}
		else if (matchIf(T::import_))
		{
			const auto at = getOffset();
			const auto name = identifier();
			if (!ast.imports.emplace(name, at).second)
				throw TokenLocation::Error{ at, "Duplicate import " + name };
			document(at, comment);
		}
		else if (matchIf(T::const_)) parseConstant(comment);
		else if (matchIf(T::using_) || matchIf(T::define_) || matchIf(T::template_))
		{
			const bool instance = keyword == T::define_;
			if (instance && library)
				location.throwError("Define instances in the consuming graph, not in a library");

			if (instance) match(T::at);
			const auto at = getOffset();
			const auto name = identifier();
			ast.definitions.push_back({ name, at });
			document(at, comment);
			if (nameTaken(name)) location.throwError("Duplicate declaration: " + name);
			auto& declaration = ast.declarations[name];
			declaration.isInstance = instance;
			declaration.offset = at;
			if (keyword == T::template_)
			{
				match(T::lessThan);
				do
				{
					document(getOffset(), leadingComment());
					ast.definitions.back().formals[currentValue.toString()] = getOffset();
					if (!declaration.formals.addIfNotAlreadyThere(identifier()))
						location.throwError("Duplicate template parameter");
				} while (matchIf(T::comma));
				match(T::greaterThan);
			}
			if (matchIf(T::assign_))
			{
				if (keyword == T::using_ && constant())
				{
					auto look = static_cast<const TokenIterator<T>&>(*this);
					look.skip();
					if (look.currentType == T::semicolon)
					{
						ast.names.push_back({ currentValue.toString(), "", {}, getOffset() });
						auto alias = *constant();
						alias.declaredAt = start;
						alias.trace.insert(alias.trace.begin(), { name, at });
						ast.constants.emplace(name, std::move(alias));
						ast.declarations.erase(name);
						skip();
						match(T::semicolon);
						return;
					}
				}
				if (interfaceOnly) location.throwError("Expected a value or range alias");
				declaration.expression = parseExpression();
			}
			else
			{
				if (interfaceOnly) location.throwError("Expected a value or range alias");
				declaration.structured = true;
				parseProperties(declaration.properties, false, &declaration.expression);
				if (declaration.expression.path.isEmpty()) location.throwError("Missing Graph property");
			}
			attachComment(declaration.expression, comment.raw);
		}
		else if (matchIf(T::dot) || matchIf(T::at))
		{
			const auto at = getOffset();
			const auto name = identifier();
			// A lone dot has no identifier yet. Never publish the previous token's value.
			ast.names.push_back({ name, keyword == T::dot ? "class" : "@", {}, at });
			if (keyword == T::dot) document(at, comment);
			auto& blocks = keyword == T::dot ? ast.classes : ast.selectors;
			if (blocks.count(name)) location.throwError("Duplicate property block: " + name);
			parseProperties(blocks[name], false);
		}
		else if (matchIf(T::export_))
		{
			if (ast.id.isNotEmpty()) location.throwError("Duplicate graph export");
			if (graphId.isEmpty()) location.throwError("Missing graph ID: use #graph <Name>");
			ast.offset = start;
			ast.id = graphId;
			ast.directExport = currentType != T::openBrace;
			if (ast.directExport) ast.graph = parseExpression();
			else
			{
				parseProperties(ast.properties, false, &ast.graph);
				if (ast.graph.path.isEmpty()) location.throwError("Missing Graph property");
			}
		}
		else
			location.throwError("Expected const, using, define, template, import, export, run, .class or @id");

		match(T::semicolon);
	}

	static void attachComment(Expression& node, const String& comment)
	{
		if (comment.isEmpty() || GraphAST::find(node.properties, "Comment")) return;
		const auto text = comment.substring(3);
		node.properties.push_back({ "Comment", text.trim(), node.offset });
	}

	bool positionalRange() const
	{
		if (currentType == T::openBrace) return true;
		if (!constant() || constant()->kind != Constant::Range) return false;
		auto look = static_cast<const TokenIterator<T>&>(*this);
		look.skip();
		return look.currentType != T::colon && look.currentType != T::openBracket;
	}

	int parseProperties(Properties& list, bool bracket, Expression* graph = nullptr,
	                     bool parameter = false, String factory = {}, const Comment& termComment = {})
	{
		match(bracket ? T::openBracket : T::openBrace);
		const auto end = bracket ? T::closeBracket : T::closeBrace;
		while (currentType != end)
		{
			Property item;
			item.offset = getOffset();
			if (bracket && matchIf(T::dollar))
			{
				item.key = "Unit";
				item.value = identifier();
				item.kind = Property::Symbol;
			}
			else if (bracket && parameter && (currentType == T::literal || currentType == T::minus
			         || currentType == T::plus || (constant() && constant()->kind == Constant::Value)))
			{
				item.key = "Range";
				item.rangeUse = std::make_shared<Transform>();
				auto& body = item.rangeUse->body;
				body.kind = Constant::Range;
				body.offset = getOffset();
				const auto begin = location.location;
				while (!isEOF() && currentType != T::comma && currentType != T::closeBracket) skip();
				body.content = String(begin, location.location);
			}
			else if (bracket && positionalRange())
			{
				item.key = "Range";
				item.rangeUse = std::make_shared<Transform>(transform());
			}
			else if (matchIf(T::dot))
			{
				ast.names.push_back({ currentValue.toString(), ".", {}, getOffset() });
				item.kind = Property::Import;
				item.key = "." + identifier();
			}
			else if (bracket && !parameter && currentType == T::at)
			{
				const auto local = leadingComment();
				skip();
				const auto at = getOffset();
				item.key = "ID";
				item.value = identifier();
				ast.names.push_back({ item.value.toString(), "node", factory, at, item.offset });
				document(at, local.raw.isNotEmpty() ? local : termComment);
			}
			else
			{
				item.key = identifier();
				if ((!parameter && item.key == "ID") || item.key == "FactoryPath")
					location.throwError("Use @id and the node type, not " + item.key);
				if (!matchIf(T::colon))
				{
					parseProperties(item.fields, true);
					if (item.fields.empty()) location.throwError("Expected parameter fields");
				}
				else if (graph && item.key == "Graph")
				{
					if (graph->path.isNotEmpty()) location.throwError("Duplicate Graph property");
					*graph = parseExpression();
					match(T::semicolon);
					continue;
				}
				else if (item.key == "Parameters" || item.key == "Connections" || item.key == "ExternalData")
					parseCollection(item);
				else if (item.key == "Range" && positionalRange())
					item.rangeUse = std::make_shared<Transform>(transform());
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
		const int close = getOffset();
		match(end);
		return close;
	}

	void captureInvocation(GraphAST::Invocation& site, int start, int close)
	{
		auto text = program.substring(start, getOffset()).trimEnd();
		site.range = Range<int>::withStartAndLength(start, text.length());
		site.bracket = close >= 0;
		site.insert = site.bracket ? close : site.range.getEnd();
		if (text.contains("//") || text.contains("/*")) site.insert = -1;
	}

	String path(bool reference = false)
	{
		const auto offset = getOffset();
		const bool formal = !ast.definitions.empty() && !ast.definitions.back().end
		                 && ast.definitions.back().formals.count(currentValue.toString());

		if (binding && !reference && !formal)
		{
			int end = -1;
			auto name = qualifiedName(*this, end);
			ast.names.push_back({ name, "path", {}, offset, -1, end });
			return name;
		}

		// Instance and formal endpoints are member access, never namespace qualification.
		auto result = identifier();
		ast.names.push_back({ result, reference ? "@" : "", {}, offset });
		while (matchIf(T::dot) || (!reference && !formal && matchIf(T::doubleColon)))
		{
			// Keep the receiver at @node.; for analysis. The linker will reject the empty input.
			if (recoverMembers && reference && currentType == T::semicolon) return result + ".";
			if (reference) ast.names.push_back({ currentValue.toString(), "member", result, getOffset() });
			result << "." << identifier();
		}

		return result;
	}

	int parseIndex()
	{
		match(T::openBracket);
		Property slot;
		parseValue(slot);
		if (!(slot.value.isInt() || slot.value.isInt64()) || (int64)slot.value < 0 || (int64)slot.value > 0x7fffffff)
			location.throwError("Expected a non-negative integer slot index");
		const int index = slot.value;
		match(T::closeBracket);
		return index;
	}

	bool nameTaken(const String& name) const
	{
		return ast.declarations.count(name) || ast.constants.count(name) || ast.sweeps.count(name);
	}

	static String description(const Comment& comment)
	{
		if (comment.raw.isEmpty()) return {};
		auto report = hise::JavadocParser::parse(comment.raw + "*/");
		return report.data[hise::javadoc::Keys::description].toString().trim();
	}

	static double testNumber(const Property& item)
	{
		const auto& v = item.value;
		if (!(v.isInt() || v.isInt64() || v.isDouble()) || !std::isfinite((double)v))
			throw TokenLocation::Error{ item.offset, "Expected a finite number or earlier numeric constant" };
		return (double)v;
	}

	double parseNumber()
	{
		Property item;
		item.offset = getOffset();
		parseValue(item);
		return testNumber(item);
	}

	std::vector<double> parseSweepList()
	{
		match(T::openBrace);
		if (currentType == T::closeBrace) location.throwError("Empty sweep");
		std::vector<double> values;
		do values.push_back(parseNumber()); while (matchIf(T::comma));
		match(T::closeBrace);
		return values;
	}

	std::vector<double> parseSweep()
	{
		if (currentType == T::openBrace) return parseSweepList();
		if (currentType == T::identifier)
		{
			auto it = ast.sweeps.find(currentValue.toString());
			if (it != ast.sweeps.end())
			{
				ast.names.push_back({ it->first, "", {}, getOffset() });
				skip();
				return it->second;
			}
		}
		return { parseNumber() };
	}

	size_t testLength = 0;
	int observationIndex = 0;

	void parseTest(const Comment& comment)
	{
		GraphAST::Test test;
		test.offset = getOffset();
		document(test.offset, comment);
		test.description = description(comment);
		skip();
		if (currentType == T::identifier)
		{
			auto look = static_cast<const TokenIterator<T>&>(*this);
			look.skip();
			if (look.currentType == T::openParen)
			{
				if (!library) location.throwError("SNEX suite calls are only allowed in #lib");
				test.suiteName = identifier();
				match(T::openParen);
				if (!matchIf(T::closeParen)) location.throwError("SNEX suite calls take no arguments");
				test.end = getOffset() + 1;
				match(T::semicolon);
				ast.tests.push_back(std::move(test));
				return;
			}
		}
		auto& input = test.input;
		input.name = "Input";
		input.offset = getOffset();
		test.values = parseSweep();
		if (currentType == T::openBracket)
		{
			parseProperties(input.properties, true, nullptr, true);
			for (auto it = input.properties.begin(); it != input.properties.end(); ++it)
			{
				if (it->key != "sampleRate") continue;
				test.sampleRate = testNumber(*it);
				if (test.sampleRate <= 0.0) throw TokenLocation::Error{ it->offset, "Expected a positive sampleRate" };
				input.properties.erase(it);
				break;
			}
		}
		ScopedValueSetter<size_t> scope(testLength, test.values.size());
		parseArrow(input.outputs, true);
		test.end = getOffset() + 1;
		match(T::semicolon);
		ast.tests.push_back(std::move(test));
	}

	bool startsProbe() const
	{
		if (currentType == T::branch) return true;
		if (!testLength) return false;
		if (currentType == T::identifier)
			return ast.sweeps.count(currentValue.toString()) || (constant() && constant()->kind == Constant::Value);
		if (currentType != T::openBrace)
			return currentType == T::literal || currentType == T::minus || currentType == T::plus;

		// Braces also introduce ordinary inline transforms. Only the assertion suffix distinguishes a list.
		auto look = static_cast<const TokenIterator<T>&>(*this);
		look.skip();
		look.skipToBoundary({ T::closeBrace, T::semicolon });
		if (!look.matchIf(T::closeBrace)) return false;
		return look.currentType == T::tilde || look.currentType == T::branch;
	}

	Stage parseProbe()
	{
		Stage stage;
		stage.offset = getOffset();
		stage.reference = false;
		stage.path = "$probe";
		stage.probe = std::make_shared<GraphAST::Probe>();
		auto& probe = *stage.probe;
		const auto comment = leadingComment();
		if (currentType != T::branch)
		{
			probe.expected = parseSweep();
			if (probe.expected.size() != testLength)
				throw TokenLocation::Error{ stage.offset, "Expected sweep length must match input sweep length" };
			if (matchIf(T::tilde))
			{
				const int at = getOffset();
				probe.tolerance = parseNumber();
				if (probe.tolerance < 0.0) throw TokenLocation::Error{ at, "Expected a non-negative tolerance" };
			}
		}
		probe.offset = getOffset();
		match(T::branch);
		stage.end = probe.offset + 1;
		document(probe.offset, comment);
		probe.label = description(comment);
		if (probe.label.isEmpty()) probe.label = program.substring(stage.offset, stage.end);
		if (probe.label == "?") probe.label << " (probe " << ++observationIndex << ")";
		parseArrow(stage.next);
		return stage;
	}

	Stage parseStage(bool data)
	{
		if (!data && startsProbe()) return parseProbe();
		Stage stage;
		stage.offset = getOffset();
		stage.reference = matchIf(T::at);
		if (data && !stage.reference) location.throwError("Expected @instance for external data");
		if (!stage.reference && (constant() || currentType == T::openBrace)) parseTransform(stage);
		else stage.path = path(stage.reference);
		stage.end = getOffset();
		if (data)
		{
			if (currentType == T::openBracket) stage.localIndex = parseIndex();
		}
		else
		{
			if (!stage.reference && matchIf(T::lessThan)) parseArguments(stage.arguments);
			if (!stage.reference)
			{
				const int close = currentType == T::openBracket
					? parseProperties(stage.properties, true, nullptr, false, stage.path) : -1;
				captureInvocation(stage.invocation, stage.offset, close);
			}
			parseArrow(stage.next);
		}
		return stage;
	}

	void parseArrow(Outputs& outputs, bool required = false)
	{
		const int offset = getOffset();
		const bool raw = matchIf(T::rawCable);
		const bool matching = !raw && matchIf(T::matchRange);
		if (!raw && !matching && !required && currentType != T::cable) return;
		if (!raw && !matching) match(T::cable);
		outputs = parseCable();
		for (auto& slot : outputs)
		{
			if (raw && !slot.empty())
			{
				Stage adapter;
				adapter.reference = false;
				adapter.path = "control.unscaler";
				adapter.offset = adapter.arrow = offset;
				for (auto& target : slot) target.arrow = offset;
				adapter.next.push_back(std::move(slot));
				slot.clear();
				slot.push_back(std::move(adapter));
			}
			else for (auto& stage : slot)
			{
				stage.arrow = offset;
				stage.matchInput = matching;
			}
		}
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
				row.formalSource = !matchIf(T::at);
				if (row.formalSource && (ast.definitions.empty() || ast.definitions.back().end != 0
				    || !ast.definitions.back().formals.count(currentValue.toString()))) match(T::at);
				row.name = path(!row.formalSource);
				parseArrow(row.outputs, true);
			}
			else
			{
				const auto comment = leadingComment();
				row.name = identifier();
				ast.names.push_back({ row.name, "parameter", {}, row.offset });
				document(row.offset, comment);
				if (currentType == T::openBracket) parseProperties(row.properties, true, nullptr, true);
				if (const auto* id = GraphAST::find(row.properties, "ID"))
				{
					const auto original = id->value.toString();
					if (!id->value.isString() || NetworkHelpers::spelling(original) != row.name)
						location.throwError("Parameter ID must match its whitespace-free spelling");
					row.name = original;
				}
				if (interfaceOnly)
				{
					if (currentType != T::semicolon) location.throwError("Connections are not allowed in #parameters");
					for (const auto& field : row.properties)
						if (field.key == "Value" || field.collection || !field.fields.empty() || field.kind == Property::Import)
							throw TokenLocation::Error{ field.offset, "Invalid parameter attribute: " + field.key };
				}
				else parseArrow(row.outputs);
			}
			match(T::semicolon);
		}
	}

	void parseValue(Property& item, bool literalOnly = false)
	{
		const int start = getOffset();
		const bool negative = matchIf(T::minus);
		const bool sign = negative || matchIf(T::plus);
		// Capture the token end before skip() eats any comments or whitespace.
		if (currentType == T::literal || (currentType == T::identifier &&
		    (currentValue.toString() == "true" || currentValue.toString() == "false")))
			item.literalRange = { start, getOffset() + (int)CharacterFunctions::lengthUpTo(location.location, p) };
		if (currentType == T::identifier && !literalOnly && constant())
		{
			if (constant()->kind != Constant::Value) location.throwError("Expected a value constant");
			ast.names.push_back({ currentValue.toString(), "", {}, getOffset() });
			item.value = constant()->literal;
			skip();
		}
		else if (currentType == T::identifier)
		{
			const int symbolOffset = getOffset();
			int end = -1;
			const auto symbol = binding ? qualifiedName(*this, end) : identifier();
			if (binding && symbol != "true" && symbol != "false")
				ast.names.push_back({ symbol, "", {}, symbolOffset, -1, end });
			if (symbol == "true" || symbol == "false") item.value = symbol == "true";
			else
			{
				if (literalOnly) location.throwError("const value requires a literal; use using for aliases");
				unresolved.emplace(symbol, symbolOffset);
				item.value = symbol;
				if (item.kind != Property::Positional) item.kind = Property::Symbol;
			}
		}
		else
		{
			item.value = currentValue;
			match(T::literal);
		}
		if (sign && !(item.value.isInt() || item.value.isInt64() || item.value.isDouble()))
			location.throwError("Expected a signed number");
		if (negative) item.value = -(double)item.value;
	}

	bool startsCableArgument() const
	{
		if (currentType == T::branch) return true;
		if (currentType == T::at)
		{
			auto look = static_cast<const TokenIterator<T>&>(*this);
			look.skip();
			look.skip();
			return look.currentType == T::dot || look.currentType == T::cable || look.currentType == T::rawCable
			    || look.currentType == T::matchRange || look.currentType == T::comma || look.currentType == T::greaterThan;
		}
		if (currentType == T::identifier && !ast.definitions.empty() && !ast.definitions.back().end
		    && ast.definitions.back().formals.count(currentValue.toString()))
		{
			auto next = static_cast<const TokenIterator<T>&>(*this);
			next.skip();
			return next.currentType == T::dot;
		}
		if (currentType != T::openParen) return false;
		auto look = static_cast<const TokenIterator<T>&>(*this);
		look.skip();
		if (look.currentType == T::branch) return true;
		if (look.currentType == T::at)
		{
			look.skipToBoundary({ T::arrow, T::plus, T::branch, T::comma, T::pipe, T::closeParen }, AnglePolicy::Templates);
			return look.currentType != T::arrow && look.currentType != T::plus && look.currentType != T::branch;
		}
		look.skipToBoundary({ T::comma, T::closeParen }, AnglePolicy::Templates);
		return look.currentType == T::comma;
	}

	void parseArguments(std::vector<Expression>& args)
	{
		do
		{
			if (startsCableArgument())
			{
				auto& arg = args.emplace_back();
				arg.offset = getOffset();
				arg.cableArgument = true;
				arg.outputs = parseCable();
			}
			else args.push_back(parseExpression());
		} while (matchIf(T::comma));
		match(T::greaterThan);
	}

	Expression parseExpression(int level = 0)
	{
		if (level == 4) return parseTerm();
		const TokenType operators[] = { T::branch, T::pipe, T::plus, T::arrow };
		const char* paths[] = { "container.branch", "container.multi", "container.split", "container.chain" };
		auto first = parseExpression(level + 1);
		if (currentType != operators[level]) return first;

		Expression group;
		group.offset = first.offset;
		group.path = paths[level];
		group.serialExpression = operators[level] == T::arrow;
		group.children.push_back(std::move(first));
		while (matchIf(operators[level])) group.children.push_back(parseExpression(level + 1));
		return group;
	}

	Expression parseTerm()
	{
		Expression term;
		term.offset = getOffset();
		const int start = term.offset;
		const auto comment = leadingComment();
		if (matchIf(T::openParen))
		{
			term = parseExpression();
			match(T::closeParen);
			const int close = currentType == T::openBracket
				? parseProperties(term.properties, true, nullptr, false, {}, comment) : -1;
			captureInvocation(term.invocation, start, close);
		}
		else
		{
			if (matchIf(T::at))
			{
				term.instanceReference = true;
				term.path = path(true);
			}
			else if (constant() || currentType == T::openBrace) parseTransform(term);
			else term.path = path();
			if (matchIf(T::lessThan))
			{
				if (currentType != T::literal && currentType != T::minus && currentType != T::plus
				    && !(constant() && constant()->kind == Constant::Value)) parseArguments(term.arguments);
				else
				{
					Property arg;
					arg.kind = Property::Positional;
					arg.offset = getOffset();
					parseValue(arg);
					term.properties.push_back(arg);
					match(T::greaterThan);
				}
			}
			const int close = currentType == T::openBracket
				? parseProperties(term.properties, true, nullptr, false, term.path, comment) : -1;
			captureInvocation(term.invocation, start, close);
			if (matchIf(T::colon)) term.children.push_back(parseTerm());
		}
		parseArrow(term.outputs);
		term.invocation.range.setEnd(start + program.substring(start, getOffset()).trimEnd().length());
		attachComment(term, comment.raw);
		return term;
	}
};

} // namespace dsl
} // namespace scriptnode
