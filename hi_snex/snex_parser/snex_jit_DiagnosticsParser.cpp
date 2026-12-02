namespace snex {
namespace jit {

namespace
{

/** Definition-only scan, modeled on HiseJavascriptEngine::RootObject::IncludeParser. */
class DiagnosticsParser : private ParserHelpers::TokenIterator
{
public:
	DiagnosticsParser(UriLocationBuilder::Ptr uriLocationBuilder_, const String& code_, int numChannels) :
		TokenIterator(code_),
		compiler(scope),
		uriLocationBuilder(uriLocationBuilder_),
		handler(compiler.getNamespaceHandlerReference()),
		source(code_),
		locations(source, source),
		scopeRoot(new hise::UriLocationTree(nullptr))
	{
		auto libraries = SnexObjectDatabase::parseIncludes(compiler, numChannels, source, false);
		Types::SnexObjectDatabase::registerObjects(compiler, numChannels, libraries);
		
		locations.baseLocation = uriLocationBuilder->baseLocation;
		scopeRoot->fillLocation(uriLocationBuilder->createLocation(0));
		scopeRoot->category = "scope";
		currentScope = scopeRoot.get();
	}

	hise::UriLocationTree::Ptr parseDefinitions()
	{
		while (!isEOF())
		{
			try
			{
				if (currentType == JitTokens::template_)
					skipTemplateHeader();
				else if (currentType == JitTokens::struct_ || currentType == JitTokens::class_)
					parseNamedScope("struct");
				else if (currentType == JitTokens::namespace_)
					parseNamedScope("namespace");
				else if (currentType == JitTokens::using_)
					parseUsingAlias();
				else if (currentType == JitTokens::openBrace || currentType == JitTokens::closeBrace)
					parseScope();
				else if (parseVisibility())
					continue;
				else
					parseDefinition();
			}
			catch (const ParserHelpers::Error&)
			{
				// Retain definitions preceding a malformed declaration.
				skipToStatementBoundary();
			}
		}

		const auto end = uriLocationBuilder->createLocation(source.length());
		while (currentScope != nullptr && currentScope != scopeRoot.get())
		{
			currentScope->closeLocation = end;
			if (currentScope->category == Identifier("struct") || currentScope->category == Identifier("namespace"))
				namespaceScopes.removeLast();
			if (currentScope->category == Identifier("struct"))
				visibilityStack.removeLast();
			currentScope = currentScope->getParent();
		}

		scopeRoot->closeLocation = end;
		return scopeRoot;
	}

private:
	int getOffset() const { return (int)(location.location - location.program); }

	UriLocationBuilder::Ptr uriLocationBuilder;

	hise::UriLocation getLocation() const { return uriLocationBuilder->createLocation(getOffset()); }

	void skipTemplateHeader()
	{
		skip();
		if (!matchIf(JitTokens::lessThan))
			return;

		int depth = 1;
		while (depth > 0 && !isEOF())
		{
			if (depth == 1 && currentType == JitTokens::int_)
			{
				skip();
				if (currentType == JitTokens::identifier)
				{
					auto id = handler->getCurrentNamespaceIdentifier().getChildId(parseIdentifier());
					if (handler->getSymbolType(id) == NamespaceHandler::Unknown)
					{
						// Editor-only fallback; do not instantiate the enclosing template.
						handler->addSymbol(id, TypeInfo(Types::ID::Integer), NamespaceHandler::Constant, {});
						handler->addConstant(id, VariableStorage(Types::ID::Integer, 1));
					}
					continue;
				}
			}
			if (currentType == JitTokens::lessThan)
				++depth;
			else if (currentType == JitTokens::greaterThan)
				--depth;
			skip();
		}
	}

	void parseUsingAlias()
	{
		const auto start = getLocation();
		skip();
		if (currentType != JitTokens::identifier)
			return;

		const auto nameLocation = getLocation();
		const auto id = parseIdentifier();
		if (!matchIf(JitTokens::assign_))
			return;

		TypeInfo type;
		if (!tryParseType(type))
			return;

		auto alias = new hise::UriLocationTree(currentScope);
		alias->fillLocation(start);
		alias->setTokenLocation(nameLocation);
		alias->category = "alias";
		alias->id = id;
		setTypeInfo(*alias, type, false);
		if (currentScope->category == Identifier("struct") && !visibilityStack.isEmpty())
			alias->data->setProperty("visibility", (int)visibilityStack.getLast());

		auto fullId = handler->getCurrentNamespaceIdentifier().getChildId(id);
		handler->addSymbol(fullId, type, NamespaceHandler::UsingAlias, {});
		matchIf(JitTokens::semicolon);
	}

	void parseNamedScope(const Identifier& category)
	{
		const auto start = getLocation();
		const bool isClass = currentType == JitTokens::class_;
		skip();
		if (currentType != JitTokens::identifier)
			return;

		const auto nameLocation = getLocation();
		const auto name = parseIdentifier();
		StringArray publicBases;
		if (category == Identifier("struct") && matchIf(JitTokens::colon))
		{
			const auto defaultVisibility = isClass ? NamespaceHandler::Visibility::Private :
				NamespaceHandler::Visibility::Public;
			while (!isEOF() && currentType != JitTokens::openBrace)
			{
				auto visibility = defaultVisibility;
				if (currentType == JitTokens::public_)
				{
					visibility = NamespaceHandler::Visibility::Public;
					skip();
				}
				else if (currentType == JitTokens::private_ || currentType == JitTokens::protected_)
				{
					visibility = NamespaceHandler::Visibility::Private;
					skip();
				}

				if (currentType == JitTokens::identifier)
				{
					String base = parseIdentifier().toString();
					while (matchIf(JitTokens::double_colon) && currentType == JitTokens::identifier)
						base << "::" << parseIdentifier().toString();
					if (visibility == NamespaceHandler::Visibility::Public)
						publicBases.add(base);
				}
				else
					skip();

				while (!isEOF() && currentType != JitTokens::openBrace && currentType != JitTokens::comma)
					skip();
				matchIf(JitTokens::comma);
			}
		}
		if (currentType != JitTokens::openBrace)
			return;

		if (category == Identifier("struct"))
		{
			auto classId = handler->getCurrentNamespaceIdentifier().getChildId(name);
			ComplexType::Ptr type = new StructType(classId);
			handler->addSymbol(classId, TypeInfo(type), NamespaceHandler::Struct, {});
			handler->registerComplexTypeOrReturnExisting(type);
		}

		skip();
		const bool nestedInStruct = currentScope->category == Identifier("struct") && !visibilityStack.isEmpty();
		const auto visibility = nestedInStruct ? visibilityStack.getLast() : NamespaceHandler::Visibility::Public;
		currentScope = new hise::UriLocationTree(currentScope);
		currentScope->fillLocation(start);
		currentScope->setTokenLocation(nameLocation);
		if (nestedInStruct)
			currentScope->data->setProperty("visibility", (int)visibility);
		currentScope->category = category;
		currentScope->id = name;
		if (!publicBases.isEmpty())
			currentScope->data->setProperty("publicBases", publicBases.joinIntoString("|"));
		if (category == Identifier("struct"))
			visibilityStack.add(isClass ? NamespaceHandler::Visibility::Private :
				NamespaceHandler::Visibility::Public);
		namespaceScopes.add(new NamespaceHandler::ScopedNamespaceSetter(*handler, name));
	}

	void parseScope()
	{
		if (currentType == JitTokens::openBrace)
		{
			const auto start = getLocation();
			skip();
			currentScope = new hise::UriLocationTree(currentScope);
			currentScope->fillLocation(start);
			currentScope->category = "scope";
		}
		else
		{
			skip();
			if (currentScope != scopeRoot.get())
			{
				currentScope->closeLocation = getLocation();
				if (currentScope->category == Identifier("struct") || currentScope->category == Identifier("namespace"))
					namespaceScopes.removeLast();
				if (currentScope->category == Identifier("struct"))
					visibilityStack.removeLast();
				currentScope = currentScope->getParent();
			}
		}
	}

	bool parseVisibility()
	{
		if (currentScope->category != Identifier("struct") || visibilityStack.isEmpty())
			return false;

		NamespaceHandler::Visibility visibility;
		if (currentType == JitTokens::public_)
			visibility = NamespaceHandler::Visibility::Public;
		else if (currentType == JitTokens::protected_)
			visibility = NamespaceHandler::Visibility::Protected;
		else if (currentType == JitTokens::private_)
			visibility = NamespaceHandler::Visibility::Private;
		else
			return false;

		skip();
		matchIf(JitTokens::colon);
		visibilityStack.getReference(visibilityStack.size() - 1) = visibility;
		return true;
	}

	bool tryParseType(TypeInfo& result)
	{
		result = {};
		try
		{
			TypeParser parser(*this, *handler, {});
			if (parser.matchIfType())
			{
				result = parser.currentTypeInfo;
				return true;
			}
		}
		catch (const ParserHelpers::Error&)
		{
			// Unknown template parameters must not hide later declarations.
		}

		return false;
	}

	static void setTypeInfo(hise::UriLocationTree& node, const TypeInfo& type, bool allowVoidAsType)
	{
		if (type.isComplexType())
		{
			auto complexType = type.getComplexType();
			node.data->setProperty("typeInfo", var(complexType.get()));
		}
		else if (type.isValid())
			node.data->setProperty("typeInfo", Types::Helpers::getTypeName(type.getType()));

		if (allowVoidAsType && type.getType() == Types::ID::Void)
		{
			node.data->setProperty("typeInfo", "void");
		}


		node.data->setProperty("isConst", type.isConst());
		node.data->setProperty("isRef", type.isRef());
	}

	void parseParameter(hise::UriLocationTree::Ptr functionScope)
	{
		const auto start = getLocation();
		TypeInfo type;
		if (!tryParseType(type) || currentType != JitTokens::identifier)
		{
			skipToParameterBoundary();
			return;
		}

		const auto tokenLocation = getLocation();
		const auto id = parseIdentifier();
		auto parameter = new hise::UriLocationTree(functionScope.get());
		parameter->fillLocation(start);
		parameter->setTokenLocation(tokenLocation);
		parameter->category = "parameter";
		parameter->id = id;
		setTypeInfo(*parameter, type, false);
		matchIf(JitTokens::comma);
	}

	void parseDefinition()
	{
		const auto start = getLocation();
		const bool isStatic = currentType == JitTokens::static_;
		const bool isAuto = currentType == JitTokens::auto_;
		TypeInfo type;
		if (!tryParseType(type))
		{
			skip();
			return;
		}

		if (currentType != JitTokens::identifier)
			return;

		const auto tokenLocation = getLocation();
		const auto id = parseIdentifier();

		if (currentType == JitTokens::openParen)
		{
			match(JitTokens::openParen);
			// Like IncludeParser, collect parameters before entering the body scope.
			auto functionScope = new hise::UriLocationTree(currentScope);
			functionScope->fillLocation(start);
			functionScope->setTokenLocation(tokenLocation);
			functionScope->id = id;
			functionScope->category = "function";
			setTypeInfo(*functionScope, type, true);
			functionScope->data->setProperty("isStatic", isStatic);
			if (currentScope->category == Identifier("struct") && !visibilityStack.isEmpty())
				functionScope->data->setProperty("visibility", (int)visibilityStack.getLast());

			while (!isEOF() && currentType != JitTokens::closeParen)
				parseParameter(functionScope);

			matchIf(JitTokens::closeParen);
			if (currentType == JitTokens::openBrace)
			{
				skip();
				currentScope = functionScope;
			}
			else
			{
				functionScope->closeLocation = getLocation();
				matchIf(JitTokens::semicolon);
			}
			return;
		}

		auto declaration = new hise::UriLocationTree(currentScope);
		declaration->fillLocation(start);
		declaration->setTokenLocation(tokenLocation);
		declaration->id = id;
		declaration->category = "variable";
		setTypeInfo(*declaration, type, false);
		declaration->data->setProperty("isStatic", isStatic);
		if (currentScope->category == Identifier("struct") && !visibilityStack.isEmpty())
			declaration->data->setProperty("visibility", (int)visibilityStack.getLast());
		if (isAuto && matchIf(JitTokens::assign_))
		{
			declaration->data->setProperty("initializerStart", getOffset());
			int end = getOffset();
			skipToStatementBoundary(&end);
			declaration->data->setProperty("initializerEnd", end);
			return;
		}

		skipToStatementBoundary();
	}

	void skipToParameterBoundary()
	{
		while (!isEOF() && currentType != JitTokens::comma && currentType != JitTokens::closeParen)
			skip();
		matchIf(JitTokens::comma);
	}

	void skipToStatementBoundary(int* initializerEnd = nullptr)
	{
		int parens = 0;
		int brackets = 0;
		int braces = 0;

		while (!isEOF())
		{
			if (currentType == JitTokens::semicolon && parens == 0 && brackets == 0 && braces == 0)
			{
				if (initializerEnd != nullptr)
					*initializerEnd = getOffset();
				skip();
				return;
			}

			if (currentType == JitTokens::closeBrace && braces == 0)
			{
				if (initializerEnd != nullptr)
					*initializerEnd = getOffset();
				return;
			}

			if (currentType == JitTokens::openParen) ++parens;
			else if (currentType == JitTokens::closeParen) parens = jmax(0, parens - 1);
			else if (currentType == JitTokens::openBracket) ++brackets;
			else if (currentType == JitTokens::closeBracket) brackets = jmax(0, brackets - 1);
			else if (currentType == JitTokens::openBrace) ++braces;
			else if (currentType == JitTokens::closeBrace) --braces;
			skip();
		}

		if (initializerEnd != nullptr)
			*initializerEnd = getOffset();
	}

	// Compiler and GlobalScope provide the existing type-registration entry point.
	GlobalScope scope;
	Compiler compiler;
	NamespaceHandler::Ptr handler;
	OwnedArray<NamespaceHandler::ScopedNamespaceSetter> namespaceScopes;
	Array<NamespaceHandler::Visibility> visibilityStack;
	// TokenIterator points into the ref-counted String buffer retained here.
	String source;
	UriLocationBuilder locations;
	hise::UriLocationTree::Ptr scopeRoot;
	hise::UriLocationTree::WeakPtr currentScope;
};

bool isNamedScope(const hise::UriLocationTree& node)
{
	return node.category == Identifier("struct") || node.category == Identifier("namespace");
}

hise::UriLocationTree::Ptr findDirectChild(const hise::UriLocationTree::Ptr& scope,
	const Identifier& id, bool namedScopeOnly)
{
	if (scope == nullptr)
		return nullptr;

	for (auto child : *scope)
		if (child->id == id && (!namedScopeOnly || isNamedScope(*child)) &&
			(!child->data->hasProperty("visibility") || (int)child->data->getProperty("visibility") ==
				(int)NamespaceHandler::Visibility::Public))
			return child;

	return nullptr;
}

hise::UriLocationTree::Ptr findVisible(const hise::UriLocationTree::Ptr& inner,
	const Identifier& id, int cursorIndex, bool namedScopeOnly)
{
	bool passedStruct = false;
	for (auto scope = inner; scope != nullptr; scope = scope->getParent())
	{
		if (scope->category == Identifier("struct"))
		{
			if (passedStruct)
				continue;
			passedStruct = true;
		}

		if (auto child = findDirectChild(scope, id, namedScopeOnly))
		{
			if (child->category == Identifier("variable") && child->charIndex > cursorIndex)
				continue;
			return child;
		}
	}

	return nullptr;
}

TypeInfo typeFromNode(const hise::UriLocationTree& node)
{
	const auto value = node.data->getProperty("typeInfo");
	const bool isConst = (bool)node.data->getProperty("isConst");
	const bool isRef = (bool)node.data->getProperty("isRef");

	if (auto* complex = dynamic_cast<ComplexType*>(value.getObject()))
		return TypeInfo(ComplexType::Ptr(complex), isConst, isRef);

	if (value.isString())
	{
		auto id = Types::Helpers::getTypeFromTypeName(value.toString());
		if (id != Types::ID::Dynamic)
			return TypeInfo(id, isConst, isRef);
	}

	return {};
}

hise::UriLocationTree::Ptr findBaseScope(const hise::UriLocationTree::Ptr& scope, const String& name)
{
	StringArray parts;
	parts.addTokens(name, ":", "");
	parts.removeEmptyStrings();
	if (parts.isEmpty())
		return nullptr;

	if (parts.size() == 1)
	{
		const hise::UriLocationTree::Ptr parent(scope->getParent().get());
		return findVisible(parent, Identifier(parts[0]), scope->charIndex, true);
	}

	const hise::UriLocationTree::Ptr root(const_cast<hise::UriLocationTree*>(scope->getRoot()));
	auto base = findDirectChild(root, Identifier(parts[0]), true);
	for (int i = 1; base != nullptr && i < parts.size(); ++i)
		base = findDirectChild(base, Identifier(parts[i]), true);
	return base;
}

hise::UriLocationTree::Ptr findPublicMember(const hise::UriLocationTree::Ptr& scope,
	const Identifier& name, Array<const hise::UriLocationTree*>& visited)
{
	if (scope == nullptr || visited.contains(scope.get()) || visited.size() >= 32)
		return nullptr;
	visited.add(scope.get());
	for (auto child : *scope)
		if (child->id == name)
			return findDirectChild(scope, name, false);

	StringArray bases;
	bases.addTokens(scope->data->getProperty("publicBases").toString(), "|", "");
	for (const auto& base : bases)
		if (auto member = findPublicMember(findBaseScope(scope, base), name, visited))
			return member;
	return nullptr;
}

String signatureFromNode(const hise::UriLocationTree& node)
{
	String signature = typeFromNode(node).toString(false) + " " + node.id.toString() + "(";
	bool first = true;
	for (auto parameter : node)
	{
		if (parameter->category != Identifier("parameter"))
			continue;

		if (!first)
			signature << ", ";
		first = false;
		signature << typeFromNode(*parameter).toString(false) << " " << parameter->id.toString();
	}

	return signature + ")";
}

void addMembersFromScope(juce::Array<DiagnosticSymbol>& symbols,
	const hise::UriLocationTree::Ptr& scope, const String& prefix, bool staticOnly, int cursorIndex,
	Array<const hise::UriLocationTree*>& visited, StringArray& declaredNames)
{
	if (scope == nullptr || visited.contains(scope.get()) || visited.size() >= 32)
		return;
	visited.add(scope.get());
	const auto namesFromDerived = declaredNames;
	StringArray namesInThisScope;

	for (auto child : *scope)
	{
		if (!child->id.isValid() || !child->id.toString().startsWithIgnoreCase(prefix))
			continue;

		if (child->category == Identifier("scope"))
			continue;

		if (visited.size() > 1 && namesFromDerived.contains(child->id.toString()))
			continue;
		declaredNames.addIfNotAlreadyThere(child->id.toString());

		if (child->data->hasProperty("visibility") &&
			(int)child->data->getProperty("visibility") != (int)NamespaceHandler::Visibility::Public)
			continue;

		if (staticOnly && !isNamedScope(*child) && !(bool)child->data->getProperty("isStatic"))
			continue;

		if (child->category == Identifier("variable") && child->charIndex > cursorIndex)
			continue;

		const bool isFunction = child->category == Identifier("function");
		bool alreadyPresent = false;
		for (const auto& symbol : symbols)
			alreadyPresent |= symbol.name == child->id.toString();
		if (visited.size() == 1 || namesInThisScope.contains(child->id.toString()) || !alreadyPresent)
			symbols.add({ child, typeFromNode(*child), child->id.toString(),
				isFunction ? signatureFromNode(*child) : String(), isFunction });
		namesInThisScope.addIfNotAlreadyThere(child->id.toString());
	}

	if (scope->category == Identifier("struct"))
	{
		StringArray bases;
		bases.addTokens(scope->data->getProperty("publicBases").toString(), "|", "");
		for (const auto& base : bases)
			addMembersFromScope(symbols, findBaseScope(scope, base), prefix, staticOnly, cursorIndex,
				visited, declaredNames);
	}
}

void addMembers(juce::Array<DiagnosticSymbol>& symbols,
	const hise::UriLocationTree::Ptr& scope, const String& prefix, bool staticOnly, int cursorIndex)
{
	Array<const hise::UriLocationTree*> visited;
	StringArray declaredNames;
	addMembersFromScope(symbols, scope, prefix, staticOnly, cursorIndex, visited, declaredNames);
}

void addBuiltInMembers(Array<DiagnosticSymbol>& symbols, const TypeInfo& type, const String& prefix)
{
	auto* st = type.getTypedIfComplexType<StructType>();
	if (st == nullptr)
		return;

	for (int i = 0; i < st->getNumMembers(); ++i)
	{
		auto id = st->getMemberName(i);
		if (id.toString().startsWithIgnoreCase(prefix) &&
			st->getMemberVisibility(id) == NamespaceHandler::Visibility::Public)
			symbols.add({ nullptr, st->getMemberTypeInfo(id), id.toString(), {}, false });
	}

	FunctionClass::Ptr functions = st->getFunctionClass();
	if (functions == nullptr)
		return;

	StringArray names;
	for (const auto& id : functions->getFunctionIds())
	{
		auto name = id.getIdentifier().toString();
		if (!name.startsWithIgnoreCase(prefix) || names.contains(name))
			continue;

		names.add(name);
		Array<FunctionData> matches;
		functions->addMatchingFunctions(matches, id);
		for (const auto& f : matches)
			symbols.add({ nullptr, f.returnType, name, f.getSignature({}, false), true });
	}
}

hise::UriLocationTree::Ptr findStructForType(const hise::UriLocationTree::Ptr& root, const TypeInfo& type)
{
	auto* st = type.getTypedIfComplexType<StructType>();
	if (st == nullptr)
		return nullptr;

	StringArray parts;
	parts.addTokens(st->id.toString(), ":", "");
	parts.removeEmptyStrings();

	auto scope = root;
	for (auto part : parts)
		scope = findDirectChild(scope, Identifier(part), true);

	return scope != nullptr && scope->category == Identifier("struct") ? scope : nullptr;
}

// Resolve only expressions whose type follows directly from recorded definitions.
// In particular, call arguments are counted, never evaluated or type-converted.
class AutoExpression
{
public:
	AutoExpression(const hise::UriLocationTree::Ptr& root_, const hise::UriLocationTree::Ptr& declaration_,
		const String& text_) : root(root_), declaration(declaration_), text(text_) {}

	TypeInfo resolve()
	{
		const auto id = readIdentifier();
		if (id.isEmpty())
			return {};

		const hise::UriLocationTree::Ptr scope(declaration->getParent().get());
		const auto definition = findVisible(scope, Identifier(id), declaration->charIndex, false);
		TypeInfo type;
		if (peek() == '(')
		{
			const int arguments = readArguments('(', ')');
			type = arguments >= 0 ? callSource(definition, arguments) : TypeInfo();
		}
		else if (definition != nullptr &&
			(definition->category == Identifier("variable") || definition->category == Identifier("parameter")))
			type = typeFromNode(*definition);

		while (type.isValid())
		{
			if (consume('.'))
			{
				const auto member = readIdentifier();
				if (member.isEmpty())
					return {};

				if (peek() == '(')
				{
					const int arguments = readArguments('(', ')');
					type = arguments >= 0 ? callMember(type, member, arguments) : TypeInfo();
				}
				else
					type = fieldType(type, member);
			}
			else if (peek() == '[')
			{
				if (readArguments('[', ']') != 1)
					return {};

				if (auto* array = type.getTypedIfComplexType<ArrayTypeBase>())
					type = array->getElementType();
				else if (auto* st = type.getTypedIfComplexType<StructType>())
				{
					Array<FunctionData> matches;

					FunctionClass::Ptr fc = st->getFunctionClass();

					if(fc != nullptr)
						fc->addMatchingFunctions(matches, st->id.getChildId(
							FunctionClass::getSpecialSymbol(st->id, FunctionClass::Subscript)));
					type = matches.size() == 1 ? matches[0].returnType : TypeInfo();
				}
				else
					return {};
			}
			else
				break;
		}

		return peek() == 0 ? type : TypeInfo();
	}

private:
	juce_wchar peek()
	{
		while (position < text.length() && CharacterFunctions::isWhitespace(text[position]))
			++position;
		return position < text.length() ? text[position] : 0;
	}

	bool consume(juce_wchar c)
	{
		if (peek() != c)
			return false;
		++position;
		return true;
	}

	String readIdentifier()
	{
		if (!CharacterFunctions::isLetter(peek()) && peek() != '_')
			return {};
		const int start = position++;
		while (position < text.length() &&
			(CharacterFunctions::isLetterOrDigit(text[position]) || text[position] == '_'))
			++position;
		return text.substring(start, position);
	}

	int readArguments(juce_wchar opening, juce_wchar closing)
	{
		if (!consume(opening))
			return -1;
		int count = 0;
		int start = position;
		String stack;
		juce_wchar quote = 0;
		for (; position < text.length(); ++position)
		{
			const auto c = text[position];
			if (quote != 0)
			{
				if (c == '\\')
					++position;
				else if (c == quote)
					quote = 0;
				continue;
			}
			if (c == '"' || c == '\'')
			{
				quote = c;
				continue;
			}
			if (c == '(' || c == '[')
				stack += String::charToString(c);
			else if (!stack.isEmpty() && (c == ')' || c == ']'))
			{
				if (stack.getLastCharacter() != (juce_wchar)(c == ')' ? '(' : '['))
					return -1;
				stack = stack.dropLastCharacters(1);
			}
			else if (stack.isEmpty() && c == closing)
			{
				if (text.substring(start, position).trim().isNotEmpty())
					++count;
				else if (count != 0 || opening == '[')
					return -1;
				++position;
				return count;
			}
			else if (stack.isEmpty() && c == ',')
			{
				if (text.substring(start, position).trim().isEmpty())
					return -1;
				++count;
				start = position + 1;
			}
		}
		return -1;
	}

	TypeInfo callSource(const hise::UriLocationTree::Ptr& node, int arguments) const
	{
		if (node == nullptr || node->category != Identifier("function"))
			return {};

		TypeInfo result;
		if (auto scope = node->getParent())
		{
			for (auto sibling : *scope.get())
			{
				if (sibling->id != node->id || sibling->category != Identifier("function"))
					continue;
				if (sibling->data->hasProperty("visibility") &&
					(int)sibling->data->getProperty("visibility") != (int)NamespaceHandler::Visibility::Public)
					continue;

				int parameters = 0;
				for (auto child : *sibling)
					parameters += child->category == Identifier("parameter") ? 1 : 0;
				if (parameters != arguments)
					continue;
				if (result.isValid())
					return {}; // Matching overloads require argument-type inference.
				result = typeFromNode(*sibling);
			}
		}
		return result;
	}

	TypeInfo fieldType(const TypeInfo& receiver, const String& name) const
	{
		if (auto scope = findStructForType(root, receiver))
		{
			Array<const hise::UriLocationTree*> visited;
			if (auto child = findPublicMember(scope, Identifier(name), visited))
				return child->category == Identifier("variable") ? typeFromNode(*child) : TypeInfo();
			return {};
		}
		if (auto* st = receiver.getTypedIfComplexType<StructType>())
			if (st->getMemberVisibility(Identifier(name)) == NamespaceHandler::Visibility::Public)
				return st->getMemberTypeInfo(Identifier(name));
		return {};
	}

	TypeInfo callMember(const TypeInfo& receiver, const String& name, int arguments) const
	{
		if (auto scope = findStructForType(root, receiver))
		{
			Array<const hise::UriLocationTree*> visited;
			return callSource(findPublicMember(scope, Identifier(name), visited), arguments);
		}

		if (auto* st = receiver.getTypedIfComplexType<StructType>())
		{
			Array<FunctionData> matches;
			if (FunctionClass::Ptr fc = st->getFunctionClass())
				fc->addMatchingFunctions(matches, st->id.getChildId(Identifier(name)));
			TypeInfo result;
			for (const auto& match : matches)
			{
				if (match.args.size() != arguments)
					continue;
				if (result.isValid())
					return {}; // Argument count cannot distinguish these overloads.
				result = match.returnType;
			}
			return result;
		}
		return {};
	}

	hise::UriLocationTree::Ptr root, declaration;
	String text;
	int position = 0;
};

void resolveAutoTypes(const hise::UriLocationTree::Ptr& tree, const String& source)
{
	tree->forEach([&](const hise::UriLocationTree& node)
	{
		if (!node.data->hasProperty("initializerStart") || !node.data->hasProperty("initializerEnd"))
			return false;

		const int start = (int)node.data->getProperty("initializerStart");
		const int end = (int)node.data->getProperty("initializerEnd");
		if (start < 0 || end <= start || end > source.length())
			return false;

		auto declaration = hise::UriLocationTree::Ptr(const_cast<hise::UriLocationTree*>(&node));
		auto type = AutoExpression(tree, declaration, source.substring(start, end)).resolve();
		if (type.isValid())
		{
			if (type.isComplexType())
				node.data->setProperty("typeInfo", var(type.getComplexType().get()));
			else
				node.data->setProperty("typeInfo", Types::Helpers::getTypeName(type.getType()));
			node.data->setProperty("isConst", type.isConst());
			node.data->setProperty("isRef", type.isRef());
		}
		return false;
	});
}

} // namespace

hise::UriLocationTree::Ptr buildDiagnosticTree(const String& source,
	const hise::UriLocation& baseLocation, int numChannels)
{
	String code;

	try
	{
		jit::Preprocessor pp(source);
		pp.setIncludableLibraryNamespaces(SnexObjectDatabase::getAvailableLibraryList());
		code = pp.process();
	}
	catch (ParserHelpers::Error& e)
	{

	}
	catch (UriError& e)
	{
		// ignore
	}
	
	UriLocationBuilder::Ptr uriBuilder = new UriLocationBuilder(source, code);
	uriBuilder->baseLocation = baseLocation;

	auto content = uriBuilder->getContent();

	DiagnosticsParser parser(uriBuilder, content, numChannels);
	auto tree = parser.parseDefinitions();
	resolveAutoTypes(tree, code);
	return tree;
}

Array<DiagnosticSymbol> resolveDiagnosticSymbols(const hise::UriLocationTree::Ptr& tree,
	const hise::UriLocation& cursor, const String& expression)
{
	Array<DiagnosticSymbol> symbols;
	if (tree == nullptr || !tree->sameUriAndProcessorId(cursor))
		return symbols;

	// At EOF, the cursor is just beyond the half-open source range.
	auto lookupLocation = cursor;
	lookupLocation.charIndex = jmax(0, cursor.charIndex - 1);
	auto inner = tree->getInnerTree(lookupLocation);
	if (inner == nullptr)
		return symbols;

	if (expression.contains("::"))
	{
		const auto qualifier = expression.upToLastOccurrenceOf("::", false, false);
		const auto prefix = expression.fromLastOccurrenceOf("::", false, false);
		StringArray parts;
		parts.addTokens(qualifier, ":", "");
		parts.removeEmptyStrings();
		if (parts.isEmpty())
			return symbols;

		auto scope = qualifier.startsWith("::") ?
			findDirectChild(tree, Identifier(parts[0]), true) :
			findVisible(inner, Identifier(parts[0]), cursor.charIndex, true);

		for (int i = 1; scope != nullptr && i < parts.size(); ++i)
			scope = findDirectChild(scope, Identifier(parts[i]), true);

		if (scope != nullptr)
			addMembers(symbols, scope, prefix, scope->category == Identifier("struct"), cursor.charIndex);
		return symbols;
	}

	if (expression.containsChar('.'))
	{
		const auto receiver = expression.upToLastOccurrenceOf(".", false, false);
		const auto prefix = expression.fromLastOccurrenceOf(".", false, false);
		if (auto definition = findVisible(inner, Identifier(receiver), cursor.charIndex, false))
		{
			auto type = typeFromNode(*definition);
			if (auto sourceStruct = findStructForType(tree, type))
				addMembers(symbols, sourceStruct, prefix, false, cursor.charIndex);
			else
				addBuiltInMembers(symbols, type, prefix);
		}
		return symbols;
	}

	// Unqualified lookup: nearest definition wins. Outer struct members are
	// not implicit members of a nested struct, but globals remain visible.
	StringArray names;
	bool passedStruct = false;
	for (auto scope = inner; scope != nullptr; scope = scope->getParent())
	{
		if (scope->category == Identifier("struct"))
		{
			if (passedStruct)
				continue;
			passedStruct = true;
		}

		Array<DiagnosticSymbol> candidates;
		addMembers(candidates, scope, expression, false, cursor.charIndex);
		for (const auto& candidate : candidates)
		{
			auto name = candidate.node->id.toString();
			if (!names.contains(name))
			{
				names.add(name);
				symbols.add(candidate);
			}
		}
	}

	return symbols;
}

} // namespace jit
} // namespace snex
