namespace snex {
namespace jit {

namespace
{

/** Definition-only scan, modeled on HiseJavascriptEngine::RootObject::IncludeParser. */
class DiagnosticsParser : private ParserHelpers::TokenIterator
{
public:
	DiagnosticsParser(const String& sourceToParse, const hise::UriLocation& baseLocation, int numChannels) :
		TokenIterator(sourceToParse),
		compiler(scope),
		handler(compiler.getNamespaceHandlerReference()),
		source(sourceToParse),
		locations(source, source),
		scopeRoot(new hise::UriLocationTree(nullptr))
	{
		Types::SnexObjectDatabase::registerObjects(compiler, numChannels);
		locations.baseLocation = baseLocation;
		scopeRoot->fillLocation(locations.createLocation(0));
		scopeRoot->category = "scope";
		currentScope = scopeRoot.get();
	}

	hise::UriLocationTree::Ptr parseDefinitions()
	{
		while (!isEOF())
		{
			try
			{
				if (currentType == JitTokens::struct_)
					parseNamedScope("struct");
				else if (currentType == JitTokens::namespace_)
					parseNamedScope("namespace");
				else if (currentType == JitTokens::openBrace || currentType == JitTokens::closeBrace)
					parseScope();
				else
					parseDefinition();
			}
			catch (const ParserHelpers::Error&)
			{
				// Retain definitions preceding a malformed declaration.
				skipToStatementBoundary();
			}
		}

		const auto end = locations.createLocation(source.length());
		while (currentScope != nullptr && currentScope != scopeRoot.get())
		{
			currentScope->closeLocation = end;
			if (currentScope->category == Identifier("struct") || currentScope->category == Identifier("namespace"))
				namespaceScopes.removeLast();
			currentScope = currentScope->getParent();
		}

		scopeRoot->closeLocation = end;
		return scopeRoot;
	}

private:
	int getOffset() const { return (int)(location.location - location.program); }

	hise::UriLocation getLocation() const { return locations.createLocation(getOffset()); }

	void parseNamedScope(const Identifier& category)
	{
		const auto start = getLocation();
		skip();
		if (currentType != JitTokens::identifier)
			return;

		const auto nameLocation = getLocation();
		const auto name = parseIdentifier();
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
		currentScope = new hise::UriLocationTree(currentScope);
		currentScope->fillLocation(start);
		currentScope->setTokenLocation(nameLocation);
		currentScope->category = category;
		currentScope->id = name;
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
				currentScope = currentScope->getParent();
			}
		}
	}

	bool tryParseType(TypeInfo& result)
	{
		result = {};
		TypeParser parser(*this, *handler, {});
		if (!parser.matchIfType())
			return false;

		result = parser.currentTypeInfo;
		return true;
	}

	static void setTypeInfo(hise::UriLocationTree& node, const TypeInfo& type)
	{
		if (type.isComplexType())
		{
			auto complexType = type.getComplexType();
			node.data->setProperty("typeInfo", var(complexType.get()));
		}
		else if (type.isValid())
			node.data->setProperty("typeInfo", Types::Helpers::getTypeName(type.getType()));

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
		setTypeInfo(*parameter, type);
		matchIf(JitTokens::comma);
	}

	void parseDefinition()
	{
		const auto start = getLocation();
		const bool isStatic = currentType == JitTokens::static_;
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
			setTypeInfo(*functionScope, type);
			functionScope->data->setProperty("isStatic", isStatic);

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
		setTypeInfo(*declaration, type);
		declaration->data->setProperty("isStatic", isStatic);
		skipToStatementBoundary();
	}

	void skipToParameterBoundary()
	{
		while (!isEOF() && currentType != JitTokens::comma && currentType != JitTokens::closeParen)
			skip();
		matchIf(JitTokens::comma);
	}

	void skipToStatementBoundary()
	{
		int parens = 0;
		int brackets = 0;
		int braces = 0;

		while (!isEOF())
		{
			if (currentType == JitTokens::semicolon && parens == 0 && brackets == 0 && braces == 0)
			{
				skip();
				return;
			}

			if (currentType == JitTokens::closeBrace && braces == 0)
				return;

			if (currentType == JitTokens::openParen) ++parens;
			else if (currentType == JitTokens::closeParen) parens = jmax(0, parens - 1);
			else if (currentType == JitTokens::openBracket) ++brackets;
			else if (currentType == JitTokens::closeBracket) brackets = jmax(0, brackets - 1);
			else if (currentType == JitTokens::openBrace) ++braces;
			else if (currentType == JitTokens::closeBrace) --braces;
			skip();
		}
	}

	// Compiler and GlobalScope provide the existing type-registration entry point.
	GlobalScope scope;
	Compiler compiler;
	NamespaceHandler::Ptr handler;
	OwnedArray<NamespaceHandler::ScopedNamespaceSetter> namespaceScopes;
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
		if (child->id == id && (!namedScopeOnly || isNamedScope(*child)))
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

void addMembers(juce::Array<DiagnosticSymbol>& symbols,
	const hise::UriLocationTree::Ptr& scope, const String& prefix, bool staticOnly, int cursorIndex)
{
	if (scope == nullptr)
		return;

	for (auto child : *scope)
	{
		if (!child->id.isValid() || !child->id.toString().startsWithIgnoreCase(prefix))
			continue;

		if (child->category == Identifier("scope"))
			continue;

		if (staticOnly && !isNamedScope(*child) && !(bool)child->data->getProperty("isStatic"))
			continue;

		if (child->category == Identifier("variable") && child->charIndex > cursorIndex)
			continue;

		symbols.add({ child, typeFromNode(*child) });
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

} // namespace

hise::UriLocationTree::Ptr buildDiagnosticTree(const String& source,
	const hise::UriLocation& baseLocation, int numChannels)
{
	DiagnosticsParser parser(source, baseLocation, numChannels);
	return parser.parseDefinitions();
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
			addMembers(symbols, findStructForType(tree, typeFromNode(*definition)), prefix, false, cursor.charIndex);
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
