#include "snex_jit_DiagnosticsParser.h"
namespace snex {
namespace jit {

NamespacedIdentifier Diagnostics::Symbol::toId() const
{
	String s;
	s << this->name;

	if (s.isNotEmpty() && this->detail.isNotEmpty())
		s << "::";

	s << detail;

	return NamespacedIdentifier::fromString(s);
}

NamespacedIdentifier Diagnostics::Symbol::toClassMethodId() const
{
	jassert(isFunction);
	jassert(!detail.isEmpty());
	
	return NamespacedIdentifier::fromString(type.toString()).getChildId(detail);
}

String jit::Diagnostics::Symbol::toDebugString() const
{
	String msg;

	if (name.isNotEmpty())
		msg << "id:" << name;

	if (type.getType() != Types::ID::Dynamic)
	{
		if (!msg.isEmpty())
			msg << '|';
		msg << "type:" << type.toString();
	}
		

	if (isFunction)
	{
		if (!msg.isEmpty())
			msg << '|';
		msg << "func:" << detail;
	}
	
	return msg;
}

struct Diagnostics::Helpers
{
	/** checks if the given node is either a struct or a namespace. */
	static bool isNamedScope(const hise::UriLocationTree& node)
	{
		return node.category == Identifier("struct") || node.category == Identifier("namespace")
			|| node.category == Identifier("enum");
	}

	/** finds the immediate (visible) child scope with the given id. */
	static UriLocationTree::Ptr findDirectChild(UriLocationTree::Ptr scope, const Identifier& id, bool namedScopeOnly)
	{
		if (scope == nullptr)
			return nullptr;

		for (auto child : *scope)
			if (child->id == id && (!namedScopeOnly || Helpers::isNamedScope(*child)) &&
				(!child->data->hasProperty("visibility") || (int)child->data->getProperty("visibility") ==
					(int)NamespaceHandler::Visibility::Public))
				return child;

		return nullptr;
	}

	static UriLocationTree::Ptr findVisible(UriLocationTree::Ptr inner, const Identifier& id, int cursorIndex, bool namedScopeOnly)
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

	static void setTypeInfo(const UriLocationTree& node, const TypeInfo& type, bool allowVoidAsType)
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

	/** Returns the type info from the given node. */
	static TypeInfo getTypeInfoFromLocationTree(const UriLocationTree& node)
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

	/** looks for the base scope with the given ID. */
	static UriLocationTree::Ptr findBaseScope(UriLocationTree::Ptr scope, const String& name)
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

	static UriLocationTree::Ptr findPublicMember(UriLocationTree::Ptr scope, const Identifier& name, UriLocationTree::List& visited)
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

	static String getSignatureFromNode(const UriLocationTree& node)
	{
		String signature = getTypeInfoFromLocationTree(node).toString(false) + " " + node.id.toString() + "(";
		bool first = true;
		for (auto parameter : node)
		{
			if (parameter->category != Identifier("parameter"))
				continue;

			if (!first)
				signature << ", ";
			first = false;
			signature << getTypeInfoFromLocationTree(*parameter).toString(false) << " " << parameter->id.toString();
		}

		return signature + ")";
	}

	static void addMembersFromScope(juce::Array<Symbol>& symbols, UriLocationTree::Ptr scope, const String& prefix, bool staticOnly, int cursorIndex,
		UriLocationTree::List& visited, StringArray& declaredNames)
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

			if (child->category == Identifier("scope") || child->category == Identifier("call")
				|| child->category == Identifier("argument"))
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
				symbols.add({ child, getTypeInfoFromLocationTree(*child), child->id.toString(),
					isFunction ? getSignatureFromNode(*child) : String(), isFunction,
					child->data->getProperty("documentation").toString(),
					child->data->getProperty(hise::javadoc::Keys::apiVisibility).toString() == "internal" });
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

	static void addMembers(juce::Array<Symbol>& symbols, UriLocationTree::Ptr scope, const String& prefix, bool staticOnly, int cursorIndex)
	{
		UriLocationTree::List visited;
		StringArray declaredNames;
		addMembersFromScope(symbols, scope, prefix, staticOnly, cursorIndex, visited, declaredNames);
	}

	static void addBuiltInMembers(Array<Symbol>& symbols, const TypeInfo& type, const String& prefix)
	{
		if (!type.isComplexType())
			return;
		auto complex = type.getComplexType();
		if (complex == nullptr)
			return;
		auto* st = dynamic_cast<StructType*>(complex.get());
		if (st != nullptr)
		{
			for (int i = 0; i < st->getNumMembers(); ++i)
			{
				auto id = st->getMemberName(i);
				if (id.toString().startsWithIgnoreCase(prefix) &&
					st->getMemberVisibility(id) == NamespaceHandler::Visibility::Public)
				{
					Symbol field { nullptr, st->getMemberTypeInfo(id), id.toString(), {}, false,
					               st->getMemberDescription(i) };
#if HISE_INCLUDE_SNEX_API_DOCS
					field.internalApi = st->internalApi || st->internalApiFields.contains(id);
#endif
					symbols.add(field);
				}
			}
		}

		// Array types provide methods through FunctionClass without deriving from StructType.
		FunctionClass::Ptr functions = complex->getFunctionClass();
		if (functions == nullptr)
			return;

		StringArray names;
#if HISE_INCLUDE_SNEX_API_DOCS
		// A direct method template is available before the first concrete specialisation exists.
		if (st != nullptr)
		{
			for (const auto& method : st->apiTemplateMethods)
			{
				auto name = method.id.id.getIdentifier().toString();
				if (method.apiMetadata == nullptr || !name.startsWithIgnoreCase(prefix) ||
					st->getMethodVisibility(method.id.id.getIdentifier()) != NamespaceHandler::Visibility::Public)
					continue;
				StringArray params;
				for (const auto& p : method.argList) params.add(p.argumentId.getIdentifier().toString());
				names.add(name);
				symbols.add({ nullptr, {}, name + "<" + params.joinIntoString(", ") + ">",
					docs::Helpers::methodSignature(*method.apiMetadata), true, method.description,
					st->internalApi || method.apiMetadata->isInternal() });
			}
		}
#endif
		for (const auto& id : functions->getFunctionIds())
		{
			if (st != nullptr && st->getMethodVisibility(id.getIdentifier()) != NamespaceHandler::Visibility::Public)
				continue;

			auto name = id.getIdentifier().toString();
			if (!name.startsWithIgnoreCase(prefix) || names.contains(name) || name.startsWith("operator") ||
				name.endsWith("operator") || name.startsWithChar('~') || name == "type_cast" ||
				id.getIdentifier() == functions->getClassName().getIdentifier())
				continue;

			names.add(name);
			Array<FunctionData> matches;
			functions->addMatchingFunctions(matches, id);
			for (const auto& f : matches)
			{
				auto signature = f.getSignature({}, false);
				bool internal = false;
#if HISE_INCLUDE_SNEX_API_DOCS
				internal = (st && st->internalApi) || (f.documentation && f.documentation->isInternal());
				// A template declaration has no concrete argument yet. Do not display its placeholder as <0>.
				if (!f.templateParameters.isEmpty() && f.documentation != nullptr &&
				    docs::Helpers::find(*f.documentation, "$templateParameters"))
					signature = docs::Helpers::methodSignature(*f.documentation);
#endif
				symbols.add({ nullptr, f.returnType, name, signature, true, f.getDocumentation(true), internal });
			}
		}
	}

	static UriLocationTree* findScopeForCheck(UriLocationTree::Ptr inner, Checks::Scope s)
	{
		switch (s)
		{
		case Checks::Scope::Root:     return const_cast<UriLocationTree*>(inner->getRoot());
		case Checks::Scope::Class:    return inner->getThisOrParentWithCategory({ Identifier("struct"), Identifier("class") }).get();
		case Checks::Scope::Function: return inner->getThisOrParentWithCategory({ Identifier("function") }).get();
		case Checks::Scope::Inner:    return inner.get();
		default:                      jassertfalse; return nullptr;
		}
	}

	static UriLocationTree::Ptr findStructForType(UriLocationTree::Ptr root, const TypeInfo& type)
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

	static TypeInfo getTypeInfoFromReport(Report::Ptr r, const String& expression)
	{
		bool isConst = false;
		bool isRef = false;

		String expr = expression.trim();
		if (expr.startsWith("const "))
		{
			expr = expr.fromFirstOccurrenceOf("const", false, false).trim();
			isConst = true;
		}

		if (expr.endsWithChar('&'))
		{
			isRef = true;
			expr = expr.upToLastOccurrenceOf("&", false, false).trim();
		}

		for (auto t : r->typeList)
		{
			if (t->toString() == expr)
				return TypeInfo(t, isConst, isRef);
		}

		return TypeInfo();
	}
};


#if HISE_INCLUDE_SNEX_API_DOCS || HISE_INCLUDE_GRAPH_PREPROCESSOR
namespace live_docs
{
using Parser = hise::JavadocParser;

// Keep the parser's original ranges, including multi-word IDs, separate from compiler errors.
template <class Resolve>
void validate(Diagnostics::Report& report, const Parser::Report& comment, Resolve resolve)
{
	auto warn = [&](const Parser::Span& span, const String& message)
	{
		auto error = UriError::warn(message);
		// UriErrorLogger assigns the source type when the editor publishes this snapshot.
		error.fillLocation(span.start);
		error.highlightLength = jmax(1, span.end.charIndex - span.start.charIndex);
		report.documentationWarnings.add(error);
	};
	std::set<int> invalid;
	for (const auto& finding : comment.findings)
	{
		warn(finding.span, finding.warning.errorMessage);
		invalid.insert(finding.span.start.charIndex);
	}
	for (const auto& a : comment.annotations)
	{
		if (a.name.isEmpty() || invalid.count(a.nameSpan.start.charIndex)) continue;
		if (a.tag == "see" && (a.name.startsWith("https://") || a.name.startsWith("http://"))) continue;
		const auto count = resolve(a);
		if (count == 1) continue;
		String why = count > 1 ? "Ambiguous" : (a.tag == "see" ? "Unresolved" : "Unknown");
		warn(a.nameSpan, why + " @" + a.tag + " " + a.name);
	}
}
}
#endif

/** Definition-only scan, modeled on HiseJavascriptEngine::RootObject::IncludeParser. */
class Diagnostics::Parser : private ParserHelpers::TokenIterator
{
public:

	Parser(Compiler& compiler_, Report& report_, const String& preprocessedCode_) :
		ParserHelpers::TokenIterator(preprocessedCode_),
		report(report_),
		compiler(compiler_),
		handler(compiler.getNamespaceHandlerReference()),
		locations(report_.source.code, preprocessedCode_),
		scopeRoot(new hise::UriLocationTree(nullptr)),
		endCharIndex(preprocessedCode_.length())
	{
		locations.baseLocation = compiler.getGlobalScope().getLocation();
		scopeRoot->fillLocation(locations.createLocation(0));
		scopeRoot->category = "scope";
		currentScope = scopeRoot.get();
	}

	UriLocationTree::Ptr parseDefinitions()
	{
		while (!isEOF())
		{
			try
			{
				captureDocumentation();
				TemplateParameter::List tp;

				if (currentType == JitTokens::template_)
					tp = skipTemplateHeader();

				if (currentType == JitTokens::struct_ || currentType == JitTokens::class_)
					parseNamedScope("struct", tp);
				else if (currentType == JitTokens::namespace_)
					parseNamedScope("namespace", {});
				else if (currentType == JitTokens::using_)
					parseUsingAlias();
				else if (currentType == JitTokens::enum_)
					parseEnum();
				else if (currentType == JitTokens::__internal_property ||
				         (currentType == JitTokens::identifier && currentValue.toString() == "SNEX_NODE"))
					parseNodeProperty();
				else if (currentType == JitTokens::openBrace || currentType == JitTokens::closeBrace)
					parseScope();
				else if (parseVisibility())
					continue;
				else
					parseDefinition(tp);
			}
			catch (const ParserHelpers::Error& e)
			{
				auto u = UriError::fail(e.errorMessage);
				const int index = (int)CharacterFunctions::lengthUpTo(e.location.program, e.location.location);
				u.fillLocation(locations.createLocation(index));
				parserErrors.add(u);

				// parseScope() owns the closing brace, including after a malformed declaration.
				skipToStatementBoundary<ParserHelpers::Error>(nullptr, BracePolicy::Keep);
			}
		}

		auto end = locations.createLocation(endCharIndex);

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
#if HISE_INCLUDE_SNEX_API_DOCS
		if (!report.documentation.empty()) bindDocumentation();
#endif
		return scopeRoot;
	}

	Array<UriError> getErrors() const { return parserErrors; }

private:
	Report& report;

	void captureDocumentation()
	{
#if HISE_INCLUDE_SNEX_API_DOCS
		// Capture before consuming a template header, qualifiers or the type itself.
		commentOffset = -1;
		if (leadingCommentStart.getAddress() != nullptr)
		{
			const auto distance = CharacterFunctions::lengthUpTo(leadingCommentStart, location.location);
			commentOffset = getOffset() - (int)distance;
			commentText = lastComment;
		}
#endif
	}

	void document(UriLocationTree* node)
	{
#if HISE_INCLUDE_SNEX_API_DOCS
		// Parents are visited first, including types whose members have no comments.
		const auto key = hise::javadoc::Keys::apiVisibility;
		if (auto parent = node->getParent())
			if (parent->data->getProperty(key).toString() == "internal")
				node->data->setProperty(key, "internal");
		if (commentOffset < 0) return;
		auto original = [&](int i) { return locations.createLocation(commentOffset + i); };
		report.documentation.push_back({ node, hise::JavadocParser::parse(commentText + "*/", original) });
		if (report.documentation.back().comment.data[key].toString() == "internal")
			node->data->setProperty(key, "internal");
#endif
	}

#if HISE_INCLUDE_SNEX_API_DOCS
	String commentText;
	int commentOffset = -1;

	static UriLocationTree* findDocumentedMember(UriLocationTree& node, const String& kind,
	                                              const String& name, bool& ambiguous)
	{
		UriLocationTree* target = nullptr;
		for (auto child : node)
		{
			if (child->id.toString() != name) continue;
			const bool field = node.category == Identifier("struct") && child->category == Identifier("variable");
			const bool param = child->category == Identifier("template-parameter")
				|| child->category == Identifier("parameter");
			if (!(field && kind == "member") && !(param && kind == "param")) continue;
			if (target)
			{
				ambiguous = true;
				return nullptr;
			}
			target = child;
		}
		return target;
	}

	int resolveLink(UriLocationTree& owner, const String& name) const
	{
		const auto parts = StringArray::fromTokens(name.replace("::", "."), ".", "");
		if (parts.isEmpty()) return 0;
		for (auto* scope = &owner; scope; scope = scope->getParent().get())
		{
			auto* current = scope;
			for (const auto& part : parts)
			{
				UriLocationTree* match = nullptr;
				for (auto child : *current)
					if (child->id.toString() == part)
					{
						if (match) return 2;
						match = child;
					}
				current = match;
				if (!current) break;
			}
			if (current) return 1;
		}
		return docs::Helpers::hasDocumentationTarget(name) ? 1 : 0;
	}

	void bindDocumentation()
	{
		using namespace hise::javadoc;
		auto schema = createSchema();
		// Bind after parsing the children. A field's own comment takes priority over @member.
		for (auto it = report.documentation.rbegin(); it != report.documentation.rend(); ++it)
		{
			auto& node = *it->declaration;
			live_docs::validate(report, it->comment, [&](const hise::JavadocParser::Annotation& a)
			{
				if (a.tag == "see") return resolveLink(node, a.name);
				bool ambiguous = false;
				if (findDocumentedMember(node, a.tag, a.name, ambiguous)) return 1;
				return ambiguous ? 2 : 0;
			});
			ValueTree tree;
			if (schema.writeValueTree(tree, it->comment.data).failed()) continue;
			Documentation doc(tree);
			auto text = Binding::paragraphs(doc.getDescription(), doc.getDetails());
			for (const auto& member : doc.getMembers())
			{
				bool ambiguous = false;
				auto* target = findDocumentedMember(node, member.kind, member.id, ambiguous);
				if (!target) continue;
				const auto prose = Binding::paragraphs(member.description, member.details);
				if (!target->data->hasProperty("documentation")) target->data->setProperty("documentation", prose);
				if (member.kind == "param") text << "\n- `" << member.id << "`: " << prose;
			}
			if (node.category == Identifier("function") && doc.getReturns().isNotEmpty())
				text << "\n- `returns`: " << doc.getReturns();
			for (const auto& note : doc.getAdmonitions())
			{
				text << (note.kind == "hint" ? "\n\n> **Hint" : "\n\n> **Warning");
				if (note.title.isNotEmpty()) text << ": " << note.title;
				text << "**: " << note.body.replace("\n", "\n> ");
			}
			for (const auto& example : doc.getExamples())
				text << "\n\n```" << example.language << "\n" << example.code << "\n```";
			const auto links = doc.getSeeAlso(), tags = doc.getTags();
			if (!links.isEmpty()) text << "\n\nSee also: " << links.joinIntoString(", ");
			if (!tags.isEmpty()) text << "\n\nTags: " << tags.joinIntoString(", ");
			if (text.isNotEmpty()) node.data->setProperty("documentation", text.trim());
		}
	}
#endif

	Array<UriError> parserErrors;

	const int endCharIndex;

	hise::UriLocation getLocation() const { return locations.createLocation(getOffset()); }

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

	
	TemplateParameter::List skipTemplateHeader()
	{
		TemplateParameter::List tp;

		skip();
		if (!matchIf(JitTokens::lessThan))
			return tp;

		int depth = 1;
		while (depth > 0 && !isEOF())
		{
			if (depth == 1)
			{
				if (currentType == JitTokens::int_ || currentType == JitTokens::typename_)
				{
					auto isInt = currentType == JitTokens::int_;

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

						if (isInt)
							tp.add(TemplateParameter(id, 0, false));
						else
							tp.add(TemplateParameter(id, TypeInfo()));

						continue;
					}
				}
			}
			if (currentType == JitTokens::lessThan)
				++depth;
			else if (currentType == JitTokens::greaterThan)
				--depth;
			skip();
		}

		return tp;
	}

	void parseNodeProperty()
	{
		const auto start = getLocation();
		const bool expanded = currentType == JitTokens::__internal_property;
		skip();
		match(JitTokens::openParen);
		if (expanded)
		{
			if (currentValue.toString() != "SnexNodeId")
			{
				skipToStatementBoundary<ParserHelpers::Error>(nullptr, BracePolicy::Keep);
				return;
			}
			skip();
			match(JitTokens::comma);
		}
		const auto id = parseIdentifier();
		match(JitTokens::closeParen);
		matchIf(JitTokens::semicolon);
		auto marker = new UriLocationTree(currentScope);
		marker->category = "node-marker";
		marker->id = id;
		marker->fillLocation(start);
	}

	void parseEnum()
	{
		const auto start = getLocation();
		match(JitTokens::enum_);
		const auto nameLocation = getLocation();

		Identifier enumId;

		if (currentType == JitTokens::identifier)
			enumId = parseIdentifier();
		else
		{
			skipToStatementBoundary(nullptr, BracePolicy::Keep);
			return;
		}

		if (matchIf(JitTokens::openBrace))
		{
			currentScope = new hise::UriLocationTree(currentScope);
			currentScope->fillLocation(start);
			currentScope->setTokenLocation(nameLocation);
			currentScope->category = "enum";
			currentScope->id = enumId;
			document(currentScope.get());

			int value = 0;

			while (currentType != JitTokens::closeBrace && !isEOF())
			{
				captureDocumentation();
				const auto valueLocation = getLocation();
				Identifier valueId;

				if (currentType == JitTokens::identifier)
				{
					valueId = parseIdentifier();
				}
				else
				{
					currentScope->closeLocation = getLocation();
					currentScope = currentScope->getParent();
					skipToStatementBoundary(nullptr, BracePolicy::Keep);
					return;
				}

				if (matchIf(JitTokens::assign_))
				{
					if (currentType == JitTokens::literal)
					{
						value = (int)currentValue;
						skip();
					}
				}

				auto enumValue = new hise::UriLocationTree(currentScope);

				Helpers::setTypeInfo(*enumValue, TypeInfo(Types::ID::Integer, true, false, true), false);
				enumValue->id = valueId;
				enumValue->fillLocation(valueLocation);
				enumValue->category = "constant";
				document(enumValue);
				enumValue->data->setProperty("value", value);
				document(enumValue);

				if (!matchIf(JitTokens::comma))
					break;

				value++;
			}

			if (currentType == JitTokens::closeBrace)
				currentScope->data->setProperty("declarationEnd", getLocation().charIndex + 1);
			matchIf(JitTokens::closeBrace);

			currentScope->closeLocation = getLocation();
			currentScope = currentScope->getParent();

			matchIf(JitTokens::semicolon);
		}
		else
		{
			skipToStatementBoundary(nullptr, BracePolicy::Keep);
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
		alias->data->setProperty("declarationEnd", getLocation().charIndex);
		alias->id = id;
		document(alias);
		Helpers::setTypeInfo(*alias, type, false);
		if (currentScope->category == Identifier("struct") && !visibilityStack.isEmpty())
			alias->data->setProperty("visibility", (int)visibilityStack.getLast());

		auto fullId = handler->getCurrentNamespaceIdentifier().getChildId(id);
		handler->addSymbol(fullId, type, NamespaceHandler::UsingAlias, {});
		matchIf(JitTokens::semicolon);
	}

	void parseNamedScope(const Identifier& category, const TemplateParameter::List& tp)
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

		for (auto t : tp)
			createTemplateNode(currentScope, t);

		currentScope->fillLocation(start);
		currentScope->setTokenLocation(nameLocation);
		if (nestedInStruct)
			currentScope->data->setProperty("visibility", (int)visibility);
		currentScope->category = category;
		currentScope->id = name;
		if (category == Identifier("struct")) document(currentScope.get());
		if (!publicBases.isEmpty())
			currentScope->data->setProperty("publicBases", publicBases.joinIntoString("|"));
		if (category == Identifier("struct"))
			visibilityStack.add(isClass ? NamespaceHandler::Visibility::Private :
				NamespaceHandler::Visibility::Public);

		namespaceScopes.add(new NamespaceHandler::ScopedNamespaceSetter(*handler, name));
	}

	UriLocationTree::Ptr createTemplateNode(UriLocationTree* p, const TemplateParameter& t)
	{
		auto templateNode = new hise::UriLocationTree(p);
		templateNode->category = "template-parameter";
		templateNode->id = t.argumentId.id;
		templateNode->data->setProperty("isIntegerParameter", t.t == TemplateParameter::IntegerTemplateArgument);
		return templateNode;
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
			// The lexical scope extends to the next token, but the declaration ends at the brace.
			const int declarationEnd = getLocation().charIndex + 1;
			skip();
			if (currentScope != scopeRoot.get())
			{
				currentScope->data->setProperty("declarationEnd", declarationEnd);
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
		Helpers::setTypeInfo(*parameter, type, false);
		matchIf(JitTokens::comma);
	}

	void parseDefinition(const TemplateParameter::List& tp)
	{
		const auto start = getLocation();
		const bool isStatic = currentType == JitTokens::static_;
		const bool isAuto = currentType == JitTokens::auto_;
		bool constructor = false;
		if (currentScope->category == Identifier("struct") && currentType == JitTokens::identifier
		    && currentValue.toString() == currentScope->id.toString())
		{
			auto look = static_cast<const ParserHelpers::TokenIterator&>(*this);
			look.skip();
			constructor = look.currentType == JitTokens::openParen;
		}
		TypeInfo type(Types::ID::Void);
		if (!constructor && !tryParseType(type))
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
			functionScope->category = constructor ? "constructor" : "function";
			document(functionScope);

			for (auto t : tp)
				createTemplateNode(functionScope, t);

			Helpers::setTypeInfo(*functionScope, type, true);
			functionScope->data->setProperty("isStatic", isStatic);
			if (currentScope->category == Identifier("struct") && !visibilityStack.isEmpty())
				functionScope->data->setProperty("visibility", (int)visibilityStack.getLast());

			while (!isEOF() && !matchesAny(JitTokens::closeParen, JitTokens::semicolon, JitTokens::closeBrace))
				parseParameter(functionScope);

			matchIf(JitTokens::closeParen);
			if (currentType == JitTokens::openBrace)
			{
				skip();
				currentScope = functionScope;
				// Record only a complete literal return. Dynamic expressions remain unknown.
				if (isStatic && type.isConst() && currentType == JitTokens::return_)
				{
					auto look = static_cast<const ParserHelpers::TokenIterator&>(*this);
					look.skip();
					var value;
					if (look.currentType == JitTokens::true_) value = true;
					else if (look.currentType == JitTokens::false_) value = false;
					else if (look.currentType == JitTokens::literal) value = look.currentValue;
					if (!value.isVoid())
					{
						look.skip();
						if (look.matchIf(JitTokens::semicolon) && look.currentType == JitTokens::closeBrace)
							functionScope->data->setProperty("Value", value);
					}
				}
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
		document(declaration);
		Helpers::setTypeInfo(*declaration, type, false);
		declaration->data->setProperty("isStatic", isStatic);
		if (currentScope->category == Identifier("struct") && !visibilityStack.isEmpty())
			declaration->data->setProperty("visibility", (int)visibilityStack.getLast());
		// Leaf declarations need a display extent without becoming scopes for getInnerTree().
		int end = getOffset();
		if (isAuto && matchIf(JitTokens::assign_))
		{
			declaration->data->setProperty("initializerStart", getOffset());
			skipToStatementBoundary(&end, BracePolicy::Keep);
			declaration->data->setProperty("initializerEnd", end);
		}
		else
		{
			if (type.isConst() && isStatic && matchIf(JitTokens::assign_) && currentType == JitTokens::literal)
			{
				const auto value = currentValue;
				skip();
				if (currentType == JitTokens::semicolon) declaration->data->setProperty("Value", value);
			}
			skipToStatementBoundary(&end, BracePolicy::Keep);
		}

		const auto boundary = locations.createLocation(end);
		declaration->data->setProperty("declarationEnd", boundary.charIndex);
	}

	// Compiler and GlobalScope provide the existing type-registration entry point.
	Compiler& compiler;
	NamespaceHandler::Ptr handler;
	OwnedArray<NamespaceHandler::ScopedNamespaceSetter> namespaceScopes;
	Array<NamespaceHandler::Visibility> visibilityStack;
	UriLocationBuilder locations;
	UriLocationTree::Ptr scopeRoot;
	UriLocationTree::WeakPtr currentScope;
};

// Resolve only expressions whose type follows directly from recorded definitions.
// In particular, call arguments are counted, never evaluated or type-converted.
class Diagnostics::AutoExpression
{
public:
	AutoExpression(UriLocationTree::Ptr root_, UriLocationTree::Ptr declaration_,
		const String& text_) : root(root_), declaration(declaration_), text(text_) {}

	TypeInfo resolve()
	{
		if (text.isEmpty())
			return {};

		const auto id = readIdentifier();
		if (id.isEmpty())
		{
			if (text.containsOnly("-0123456789.fe"))
			{
				auto literalId = Types::Helpers::getTypeFromStringValue(text);
				return TypeInfo(literalId);
			}

			return {};
		}

		UriLocationTree::Ptr scope(declaration->getParent().get());
		const auto definition = Helpers::findVisible(scope, Identifier(id), declaration->charIndex, false);
		TypeInfo type;
		if (peek() == '(')
		{
			const int arguments = readArguments('(', ')');
			type = arguments >= 0 ? callSource(definition, arguments) : TypeInfo();
		}
		else if (definition != nullptr &&
			(definition->category == Identifier("variable") || definition->category == Identifier("parameter")))
			type = Helpers::getTypeInfoFromLocationTree(*definition);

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
				result = Helpers::getTypeInfoFromLocationTree(*sibling);
			}
		}
		return result;
	}

	TypeInfo fieldType(const TypeInfo& receiver, const String& name) const
	{
		if (auto scope = Helpers::findStructForType(root, receiver))
		{
			UriLocationTree::List visited;
			if (auto child = Helpers::findPublicMember(scope, Identifier(name), visited))
				return child->category == Identifier("variable") ? Helpers::getTypeInfoFromLocationTree(*child) : TypeInfo();
			return {};
		}
		if (auto* st = receiver.getTypedIfComplexType<StructType>())
			if (st->getMemberVisibility(Identifier(name)) == NamespaceHandler::Visibility::Public)
				return st->getMemberTypeInfo(Identifier(name));
		return {};
	}

	TypeInfo callMember(const TypeInfo& receiver, const String& name, int arguments) const
	{
		if (auto scope = Helpers::findStructForType(root, receiver))
		{
			UriLocationTree::List visited;
			return callSource(Helpers::findPublicMember(scope, Identifier(name), visited), arguments);
		}

		if (auto* st = receiver.getTypedIfComplexType<StructType>())
		{
			if (st->getMethodVisibility(Identifier(name)) != NamespaceHandler::Visibility::Public)
				return {};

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






class Diagnostics::FunctionCallParser : public ParserHelpers::TokenIterator
{
public:

	static String functionSource(const String& source, const UriLocationTree& item)
	{
		// Lexical scope extends to the next preprocessed token, possibly past an entire #graph.
		// Fall back to the scope extent when no closing brace was recorded.
		const int end = (int)item.data->getProperty("declarationEnd");
		return source.substring(item.charIndex, end > 0 ? end : item.closeLocation.charIndex);
	}

	FunctionCallParser(Report::Ptr report_, const UriLocationTree& item):
	  ParserHelpers::TokenIterator(functionSource(report_->source.code, item)),
	  report(report_),
	  functionRoot(const_cast<UriLocationTree*>(&item))
	{}

	Report::Ptr report;
	UriLocationTree::Ptr functionRoot;

	void parseSuffix(String& obj)
	{
		if(matchIf(JitTokens::dot))
		{
			obj << '.' << parseIdentifier();
			return parseSuffix(obj);
		}
		if (matchIf(JitTokens::openBracket))
		{
			auto expr = skipToCloseChar(JitTokens::openBracket, JitTokens::closeBracket);
			obj << "[0]";
			return parseSuffix(obj);
		}
		if (matchIf(JitTokens::lessThan))
		{
			auto templateExpression = skipToCloseChar(JitTokens::lessThan, JitTokens::greaterThan);
			obj << '<' << templateExpression << '>';
			return parseSuffix(obj);
		}
	}

	CallItem::List parseFunctionCalls()
	{
		CallItem::List functionCalls;

		// skip the signature
		while (!isEOF() && !matchIf(JitTokens::openBrace))
			skip();

		while (!isEOF())
		{
			if (matchesWithoutSkip(JitTokens::identifier))
			{
				UriLocation l;
				l.fillLocation(*functionRoot);

				l.charIndex = getOffset();
				l.charIndex += functionRoot->charIndex;
				l.line = -1;
				l.col = -1;

				String objectExpression = parseIdentifier().toString();

				parseSuffix(objectExpression);
				
				if (matchIf(JitTokens::openParen))
				{
					CallItem::Ptr fc(new CallItem());

					fc->callScope = functionRoot->getInnerTree(l);
					if (fc->callScope == nullptr)
						continue;
					fc->callSite = l;

					auto functionId = objectExpression.fromLastOccurrenceOf(".", false, false);
					auto parentExpression = objectExpression.containsChar('.') ? objectExpression.upToLastOccurrenceOf(".", false, false) : "";

					auto constructorType = Helpers::getTypeInfoFromReport(report, functionId);

					if (parentExpression.isEmpty() && constructorType.isComplexType())
					{
						fc->object.type = constructorType;
						fc->object.isFunction = true;
						fc->object.detail = functionId;
						fc->object.node = Helpers::findVisible(fc->callScope, functionId, -1, true);
					}
					else
					{
						fc->object = toDiagnosticSymbol(fc->callScope, parentExpression, functionId);
					}

					while (!isEOF() && !matchesAny(JitTokens::closeParen, JitTokens::semicolon, JitTokens::closeBrace))
					{
						auto parameterExpression = skipToParameterBoundary();
						fc->args.push_back(toDiagnosticSymbol(fc->callScope, parameterExpression, {}));
					}

					// An editor snapshot can end inside the argument list. Keep only complete calls.
					if (!matchIf(JitTokens::closeParen))
						break;
					functionCalls.add(fc);
				}
			}

			skip();
		}

		return functionCalls;
	}

private:

	/** Tries to parse a expression to a Diagnostics::Symbol. */
	static Symbol toDiagnosticSymbol(UriLocationTree::Ptr innerTree, const String& expression, const String& functionId)
	{
		UriLocationTree::Ptr root(const_cast<UriLocationTree*>(innerTree->getRoot()));

		Symbol symbol;
		symbol.name = expression;
		symbol.type = AutoExpression(root, innerTree, expression).resolve();
		symbol.isFunction = !functionId.isEmpty();
		symbol.detail = functionId;

		if (expression.isNotEmpty() && !expression.containsAnyOf("[.<"))
		{
			auto objId = Identifier(expression);

			innerTree->forEachParent([&](const UriLocationTree& p)
			{
				if (auto found = p.getSubTreeWithId(objId, true))
				{
					symbol.node = found;

					if (symbol.type.getType() == Types::ID::Dynamic)
						symbol.type = Helpers::getTypeInfoFromLocationTree(*found);

					return true;
				}

				return false;
			});
		}

		return symbol;
	};
};

void Diagnostics::resolveAutoTypes(const UriLocationTree::Ptr& tree, const String& source)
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
			Helpers::setTypeInfo(node, type, false);
		}
		return false;
	});
}


UriLocationTree::Ptr Diagnostics::buildDiagnosticTree(const Source& s)
{
	auto r = createReport(s);
	return r->rootScope;
}

Diagnostics::Report::Ptr Diagnostics::inspect(const Source& s, const String& processed, const Preprocessor& pp,
                                              bool expand)
{
	Report::Ptr report = new Report();
	report->source = s;
	GlobalScope scope;
	scope.setUriClasses(nullptr, nullptr, s.baseLocation);
	Compiler compiler(scope);
	auto& names = report->importedLibraries;
	for (const auto& lib : pp.getIncludedLibraries()) names.addIfNotAlreadyThere(lib.second.toString());
	auto libraries = SnexObjectDatabase::resolveLibraries(compiler, s.numChannels, names);
	Types::SnexObjectDatabase::registerObjects(compiler, s.numChannels, libraries);
#if HISE_INCLUDE_SNEX_API_DOCS
	// Data policies are already suggested by the built-in provider even before #include <data>.
	if (!names.isEmpty())
	{
		for (const auto& t : compiler.getNamespaceHandler().getTemplateClassTypes())
		{
			if (t.apiMetadata == nullptr) continue;
			auto lib = docs::Helpers::find(*t.apiMetadata, "$include");
			if (lib == nullptr || lib->defaultValue.toString() == "data") continue;
			auto label = t.id.toString() + TemplateParameter::ListOps::toString(t.argList, true);
			report->importedTemplates.add({ label, t.description, t.apiMetadata->isInternal() });
		}
	}
#endif
	Parser parser(compiler, *report, processed);
	report->rootScope = parser.parseDefinitions();
	resolveAutoTypes(report->rootScope, s.code);
	report->typeList = compiler.getNamespaceHandler().getComplexTypeList();
	report->errors = parser.getErrors();
	// Keep the declaration tree in composed coordinates for block lookup and call parsing.
	for (auto& issue : report->errors)
		UriLocationBuilder::mapSourceLine(issue, s.sourceLines);
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	report->resolveBlocks(pp, processed, expand);
#endif
	for (auto& issue : report->documentationWarnings)
		if (issue.uri.isEmpty() || issue.uri == s.baseLocation.uri)
			UriLocationBuilder::mapSourceLine(issue, s.sourceLines);
	report->status = Report::Status::RootTreeParsed;
	return report;
}

Diagnostics::Report::Ptr Diagnostics::createReport(const Source& s)
{
	Preprocessor pp(s.code);
	pp.setCurrentFileName(s.baseLocation.uri);
#if HISE_INCLUDE_SNEX_PREPROCESSOR
	// Inherited setter discovery parses declarations, so node markers must expand as in prepareSource().
	pp.addDefinitionsFromScope(GlobalScope::getDefaultDefinitions());
#endif
	const auto builtins = SnexObjectDatabase::getAvailableLibraryList();
	pp.setIncludableLibraryNamespaces(builtins);
	String code;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (s.sourceLibraries)
	{
		auto input = s;
		const auto& uri = input.baseLocation.uri;
		auto libraries = input.sourceLibraries->getOrCreate();
		if (!libraries) return prepare(s, pp, code);
		const auto path = libraries->resolvePath(uri);
		StringArray owners;
		input.libraryOwner.clear();
		if (path.isNotEmpty())
		{
			if (auto overlay = libraries->withDocument(path, s.code))
			{
				input.sourceLibraries = overlay;
				libraries = overlay->getOrCreate();
			}
			if (path.endsWith(".snexlib"))
				input.libraryOwner = path;
			else
			{
				owners = libraries->getOwners(path);
				if (owners.size() == 1) input.libraryOwner = owners[0];
				else if (owners.contains(s.libraryOwner)) input.libraryOwner = s.libraryOwner;
			}
		}
		// Parse the editor's own buffer in authored coordinates. Linked symbols are queried separately.
		pp.compileLibrarySuites = input.libraryOwner.isNotEmpty();
		bool included = false;
		pp.libraryInclude = [&](int, const String& name, bool quoted)
		{
			if (!quoted && builtins.contains(Identifier(name))) return false;
			if (quoted && path.isEmpty()) return false;
			SourceLibraries::Dependencies deps;
			const auto from = path.isEmpty() ? String() : libraries->libraryRoot(path).path;
			auto target = quoted ? libraries->include(deps, from, name) : libraries->select(deps, from, name);
			if (target.error.isNotEmpty()) return false;
			included = true;
			return true;
		};
		auto report = prepare(input, pp, code);
		report->hasLibraryIncludes = included;
		if (pp.compileLibrarySuites) report->testRanges = pp.getTestRanges();
		if (input.libraryOwner.isEmpty()) report->libraryOwners = owners;
		return report;
	}
#endif
	return prepare(s, pp, code);
}

Diagnostics::Report::Ptr Diagnostics::prepare(const Source& s, Preprocessor& pp, String& code, bool expand)
{
	UriError issue = UriError::ok();
	try
	{
		code = pp.process();
		return inspect(s, code, pp, expand);
	}
	catch (ParserHelpers::Error& e)
	{
		issue = UriError::fail(e.errorMessage);
		issue.fillLocation(s.baseLocation);
		issue.line = e.location.calculateLineNumber();
		issue.charIndex = (int)CharacterFunctions::lengthUpTo(e.location.program, e.location.location);
		issue.col = e.location.calculateColNumber();
	}
	catch (const UriError& e) { issue = e; }
	if (issue.uri.isEmpty() || issue.uri == s.baseLocation.uri)
		UriLocationBuilder::mapSourceLine(issue, s.sourceLines);
	Report::Ptr report = new Report();
	report->source = s;
	report->errors.add(issue);
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	report->blockIssues.add(issue);
#endif
	return report;
}

Array<Diagnostics::Symbol> Diagnostics::resolveDiagnosticSymbols(const UriLocationTree::Ptr& tree, const UriLocation& cursor, const String& expression)
{
	Array<Diagnostics::Symbol> symbols;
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
			Helpers::findDirectChild(tree, Identifier(parts[0]), true) :
			Helpers::findVisible(inner, Identifier(parts[0]), cursor.charIndex, true);

		for (int i = 1; scope != nullptr && i < parts.size(); ++i)
			scope = Helpers::findDirectChild(scope, Identifier(parts[i]), true);

		if (scope != nullptr)
			Helpers::addMembers(symbols, scope, prefix, scope->category == Identifier("struct"), cursor.charIndex);
		return symbols;
	}

	if (expression.containsChar('.'))
	{
		const auto receiver = expression.upToLastOccurrenceOf(".", false, false);
		const auto prefix = expression.fromLastOccurrenceOf(".", false, false);
		if (auto definition = Helpers::findVisible(inner, Identifier(receiver), cursor.charIndex, false))
		{
			auto type = Helpers::getTypeInfoFromLocationTree(*definition);
			if (auto sourceStruct = Helpers::findStructForType(tree, type))
				Helpers::addMembers(symbols, sourceStruct, prefix, false, cursor.charIndex);
			else
				Helpers::addBuiltInMembers(symbols, type, prefix);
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

		Array<Diagnostics::Symbol> candidates;
		Helpers::addMembers(candidates, scope, expression, false, cursor.charIndex);
		// Functions in the same scope form an overload set. Only hide outer scopes' declarations.
		StringArray overloads;
		for (const auto& candidate : candidates)
		{
			if (!names.contains(candidate.name))
			{
				if (candidate.isFunction)
					overloads.addIfNotAlreadyThere(candidate.name);
				else
					names.add(candidate.name);
				symbols.add(candidate);
			}
		}
		names.addArray(overloads);
	}

	return symbols;
}

void Diagnostics::performDiagnostics(Report::Ptr r, const Checks::List& checks)
{
	Array<CheckFunction> checkFunctions;

	for (auto& c : checks)
		checkFunctions.add(c->createCheck());

	performDiagnostics(r, checkFunctions);
}

void Diagnostics::performDiagnostics(Report::Ptr r, Checks::Ptr singleCheck)
{
	Array<CheckFunction> checkFunctions;
	checkFunctions.add(singleCheck->createCheck());
	performDiagnostics(r, checkFunctions);
}

void Diagnostics::performDiagnostics(Report::Ptr r, const Array<CheckFunction>& checks)
{
	// prepare() can return an error-only report when preprocessing or inspection fails.
	if (r->rootScope == nullptr)
		return;

	Array<UriError> errors;

	r->rootScope->forEachChildWithCategory(Identifier("function"), [&](const UriLocationTree& item)
	{
		try
		{
			FunctionCallParser p(r, item);
			auto functionCalls = p.parseFunctionCalls();

			for (auto ci : functionCalls)
			{
				UriLocationTree::Ptr callTree;

				if (auto c = ci->callScope->getSubTree(ci->callSite, true))
					callTree = c;

				for (auto c : checks)
				{
					auto ok = c(ci, callTree);

					if (ok.failed())
					{
						ok.fillLocation(ci->callSite);
						UriLocationBuilder::mapSourceLine(ok, r->source.sourceLines);
						errors.add(ok);
					}
				}
			}
		}
		catch (ParserHelpers::Error& e)
		{
			jassertfalse;
		}
		

		return false;
	});

	r->errors.addArray(errors);
}

void Diagnostics::checkRealtimeSafety(Report::Ptr report, const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables)
{
	performDiagnostics(report, new Checks::RealtimeChecker(runtimeCallables));
}

void Diagnostics::annotateFunctionCalls(Report::Ptr r)
{
	if (r->rootScope == nullptr || r->status == Report::Status::FunctionCallsAnnotated)
		return;

	r->rootScope->forEachChildWithCategory(Identifier("function"), [&](const UriLocationTree& item)
	{
		try
		{
			FunctionCallParser p(r, item);
			auto functionCalls = p.parseFunctionCalls();

			for (auto ci : functionCalls)
			{
				UriLocationTree::Ptr newTree(new UriLocationTree(ci->callScope.get()));

				newTree->category = Identifier("call");
				newTree->id = ci->object.toClassMethodId().toString();
				newTree->data->setProperty("objectId", ci->object.name);
				newTree->fillLocation(ci->callSite);

				Helpers::setTypeInfo(*newTree, ci->object.type, true);

				for (const auto& p : ci->args)
				{
					UriLocationTree::Ptr a(new UriLocationTree(newTree.get()));
					a->fillLocation(ci->callSite);
					a->category = "argument";
					a->id = p.toId().toString();
					Helpers::setTypeInfo(*a, p.type, false);
				}
			}
		}
		catch (ParserHelpers::Error& e)
		{
			jassertfalse;
		}


		return false;
	});

	r->status = Report::Status::FunctionCallsAnnotated;
}



Diagnostics::CheckFunction Diagnostics::Checks::Base::createCheck()
{
	Checks::Ptr ptr(this);

	auto refCount = getReferenceCount();

	// if this hits you need to store a ref counted ptr outside this method or it will be destroyed
	// when moving around this lambda!
	jassert(refCount > 1);

	return [ptr](CallItem::Ptr p, UriLocationTree::Ptr callTree)
	{
		return ptr->check(p, callTree);
	};
}

Diagnostics::Checks::MethodTouchedCheck::MethodTouchedCheck(const String& fid, const StringArray& requiredMethods_, Scope scopeToCheck) :
	Base(),
	functionToCheck(NamespacedIdentifier::fromString(fid)),
	scope(scopeToCheck)
{
	for (auto r : requiredMethods_)
		requiredMethods.add(NamespacedIdentifier::fromString(r));
}

UriError Diagnostics::Checks::MethodTouchedCheck::check(CallItem::Ptr p, UriLocationTree::Ptr callTree)
{
	auto nid = p->object.toClassMethodId();

	if (nid == functionToCheck)
	{
		auto treeToUse = Helpers::findScopeForCheck(p->callScope, scope);

		auto objectId = p->object.name;

		Array<NamespacedIdentifier> callList;

		auto methodsToFind = requiredMethods;

		// if we're looking on function or block scope we want to cancel the search at the function call
		auto stopIfFound = scope >= Checks::Scope::Function;


		treeToUse->forEach([&](const UriLocationTree& item) -> bool
		{
			if (stopIfFound && &item == callTree)
				return true;

			if (item.category == Identifier("call"))
			{
				auto callObject = item.data->getProperty("objectId").toString();

				if (objectId == callObject)
				{
					auto id = NamespacedIdentifier::fromString(item.id.toString());
					methodsToFind.removeAllInstancesOf(id);
				}
			}
			
			return methodsToFind.isEmpty();
		});

		if (!methodsToFind.isEmpty())
		{
			String msg;
			msg << nid.toString() << " - missing function call(s) for ";
			msg << p->object.name + ": ";

			for (auto m : methodsToFind)
				msg << m.toString() << " ";

			return UriError::warn(msg.trim());
		}
	}

	return UriError::ok();
}

UriError Diagnostics::Checks::UsedByOtherFunctionCall::check(const CallItem::Ptr p, UriLocationTree::Ptr callTree)
{
	auto nid = p->object.toClassMethodId();

	auto treeToUse = Helpers::findScopeForCheck(p->callScope, scope);
	auto& list = calledSymbols[treeToUse];

	if (nid == requiredFunctionCall)
	{
		if (isPositiveAndBelow(argumentIndex, p->args.size()))
		{
			list.push_back(p->args[argumentIndex]);
			return UriError::ok();
		}
	}

	if (nid == functionToLookFor)
	{
		for (auto& cs : list)
		{
			auto ok = p->object.node == cs.node;
			ok &= p->object.name == cs.name;

			if (ok)
				return UriError::ok();
		}

		String msg;
		msg << nid.toString() << " - missing function call(s) for ";
		msg << p->object.name + ": ";
		msg << requiredFunctionCall.toString();

		return UriError::warn(msg.trim());

		jassertfalse;
	}

	return UriError();
}

Diagnostics::Checks::RealtimeChecker::RealtimeChecker(const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables_)
{
	for (const auto& r : runtimeCallables_)
	{
		if (!r.isDebugCall && !r.realtimeSafe)
			unsafeCallables.push_back(r);
	}
}

UriError Diagnostics::Checks::RealtimeChecker::check(CallItem::Ptr p, UriLocationTree::Ptr callTree)
{
	auto functionScope = p->callScope->getThisOrParentWithCategory({ "function" });

	auto fid = NamespacedIdentifier(functionScope->id);

	if (!functionScope->data->hasProperty("isRealtimeSafe"))
	{
		auto cbId = ScriptnodeCallbacks::getCallbackId(fid);

		switch (cbId)
		{
		case ScriptnodeCallbacks::ID::ProcessFunction:
		case ScriptnodeCallbacks::ID::ProcessFrameFunction:
		case ScriptnodeCallbacks::ID::ResetFunction:
		case ScriptnodeCallbacks::ID::HandleModulation:
		case ScriptnodeCallbacks::ID::HandleEventFunction:
			functionScope->data->setProperty("isRealtimeSafe", true);
			break;
		default:
			functionScope->data->setProperty("isRealtimeSafe", false);
		}
	}

	// if the function is already non-safe we don't need to check their inner calls
	if ((bool)functionScope->data->getProperty("isRealtimeSafe") == false)
		return UriError::ok();

	// fast path - if no unsafe callable is registered we're good
	if (unsafeCallables.empty())
	{
		functionScope->data->setProperty("isRealtimeSafe", true);
		return UriError::ok();
	}
	
	// TODO: check other function calls if they are unsafe.

	for (const auto& r : unsafeCallables)
	{
		if (r.classId.toString() == p->object.name &&
			r.methodName.toString() == p->object.detail)
		{
			functionScope->data->setProperty("isRealtimeSafe", false);
			auto e = UriError::warn("unsafe call " + r.getFunctionSignature());
			e.callstack.push_back({ functionScope->id.toString(), *functionScope });
			return e;
		}
	}

	functionScope->data->setProperty("isRealtimeSafe", true);
	return UriError::ok();
}


} // namespace jit
} // namespace snex
