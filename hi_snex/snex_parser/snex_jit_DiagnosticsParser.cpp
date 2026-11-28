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
				if (currentType == JitTokens::template_)
					skipTemplateHeader();
				else if (currentType == JitTokens::struct_ || currentType == JitTokens::class_)
					parseNamedScope("struct");
				else if (currentType == JitTokens::namespace_)
					parseNamedScope("namespace");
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

		const auto end = locations.createLocation(source.length());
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

	hise::UriLocation getLocation() const { return locations.createLocation(getOffset()); }

	void skipTemplateHeader()
	{
		skip();
		if (!matchIf(JitTokens::lessThan))
			return;

		int depth = 1;
		while (depth > 0 && !isEOF())
		{
			if (currentType == JitTokens::lessThan)
				++depth;
			else if (currentType == JitTokens::greaterThan)
				--depth;
			skip();
		}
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
			setTypeInfo(*functionScope, type);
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
		setTypeInfo(*declaration, type);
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

		if (child->data->hasProperty("visibility") &&
			(int)child->data->getProperty("visibility") != (int)NamespaceHandler::Visibility::Public)
			continue;

		if (staticOnly && !isNamedScope(*child) && !(bool)child->data->getProperty("isStatic"))
			continue;

		if (child->category == Identifier("variable") && child->charIndex > cursorIndex)
			continue;

		const bool isFunction = child->category == Identifier("function");
		symbols.add({ child, typeFromNode(*child), child->id.toString(),
			isFunction ? signatureFromNode(*child) : String(), isFunction });
	}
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
