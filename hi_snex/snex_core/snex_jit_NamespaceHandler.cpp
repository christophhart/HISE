/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/


namespace snex {
namespace jit {
using namespace juce;

bool NamespaceHandler::Namespace::contains(const NamespacedIdentifier& symbol) const
{
	if (symbol.getParent() == id)
	{
		for (const auto& a : aliases)
		{
			if (symbol == a.id)
				return true;
		}
	}

	return false;
}

juce::String NamespaceHandler::Namespace::dump(int level) const
{
	juce::String s;

	if (internalSymbol)
		return s;

	auto idName = id.isValid() ? id.toString() : "root";

	s << getIntendLevel(level) << "namespace " << idName << "\n";

	level++;

	for (auto u : usedNamespaces)
	{
		s << getIntendLevel(level) << "using " << u->id.toString() << "\n";
	}

	for (auto a : aliases)
	{
		if (a.internalSymbol)
			continue;

		s << getIntendLevel(level);
		s << a.toString() << "\n";
	}

	for (auto c : childNamespaces)
	{
		s << c->dump(level);
	};

	return s;
}

juce::String NamespaceHandler::Namespace::getIntendLevel(int level)
{
	juce::String s;

	for (int i = 0; i < level; i++)
		s << "  ";

	return s;
}

void NamespaceHandler::Namespace::addSymbol(const NamespacedIdentifier& aliasId, const TypeInfo& type, SymbolType symbolType, Visibility v, const SymbolDebugInfo& description)
{
	jassert(aliasId.getParent() == id);

	if (description.visibility != Visibility::numVisibilities)
		v = description.visibility;

	if (contains(aliasId))
	{
		for (auto& a : aliases)
		{
			if (aliasId == a.id)
			{
				a.type = type;
				a.visibility = v;
				a.internalSymbol = internalSymbol;
				a.debugInfo = description;

				return;
			}
		}
	}

	aliases.add({ aliasId, type, v, symbolType });
	aliases.getReference(aliases.size() - 1).internalSymbol = internalSymbol;
	aliases.getReference(aliases.size() - 1).debugInfo = description;
}

juce::String NamespaceHandler::Alias::toString() const
{
	juce::String s;

	switch (visibility)
	{
	case Visibility::Public:    s << "public "; break;
	case Visibility::Private:   s << "private "; break;
	case Visibility::Protected: s << "protected "; break;
	}

	switch (symbolType)
	{
	case Struct:   s << "struct " << id.toString(); break;
	case Function: s << "function " << id.toString() << "\n"; break;
	case Variable: s << type.toString() << " " << id.toString(); break;
	case UsingAlias:	   s << "using " << id.toString() << " = " << type.toString(); break;
	case Constant: s << "static " << type.toString() << " " << id.toString() << " = " << Types::Helpers::getCppValueString(constantValue); break;
	case StaticFunctionClass: s << "Function class " << id.toString(); break;
	case TemplateType: s << "typename " << id.toString() << (!type.isDynamic() ? (" " + type.toString()) : ""); break;
	case TemplateConstant: s << "template int " << id.toString(); break;
	case TemplatedClass: s << "template struct " << id.toString(); break;
	case TemplatedFunction: s << "template function " << id.toString(); break;
	case PreprocessorConstant: s << "#define " << id.toString() << "=" << Types::Helpers::getCppValueString(constantValue); break;
	case Enum:				   s << "enum " << id.toString(); break;
	case EnumValue:			   s << id.toString() << " = " << String(constantValue.toInt()); break;
	default:
		jassertfalse;
	}

	return s;
}

NamespaceHandler::~NamespaceHandler()
{
	templateAliases.clear();
	templateClassIds.clear();
	templateFunctionIds.clear();
	jassert(currentTemplateParameters.isEmpty());
	complexTypes.clear();
}

snex::jit::ComplexType::Ptr NamespaceHandler::registerComplexTypeOrReturnExisting(ComplexType::Ptr ptr)
{
	if (ptr == nullptr)
		return nullptr;

	// Both the frontend and interpreter resolve the first matching name. Insert an explicit struct
	// before an alias it shadows (eg. ChannelData), without modifying the aliased type.
	auto record = dynamic_cast<StructType*>(ptr.get());
	int insertAt = -1;
	int comparisons = 0;
	for (auto c : complexTypes)
	{
		if (*c == *ptr)
		{
			const bool same = c == ptr.get();
			hise::UriErrorLogger::SimpleProfiler::count(same ? "samePointer" : "equivalentType");
			hise::UriErrorLogger::SimpleProfiler::count("distinctTypeChecks", comparisons + (same ? 0 : 1));
			return c;
		}

		++comparisons;

		if (record != nullptr && insertAt < 0 && c->hasAlias() && c->getAlias() == record->id)
			insertAt = complexTypes.indexOf(c);
	}

	if (currentNamespace == nullptr)
		pushNamespace(Identifier());

	hise::UriErrorLogger::SimpleProfiler::count("distinctTypeChecks", comparisons);
	hise::UriErrorLogger::SimpleProfiler::count("newType");
	ptr->registerExternalAtNamespaceHandler(this, {});
	
	complexTypes.insert(insertAt, ptr);
	return ptr;
}

snex::jit::ComplexType::Ptr NamespaceHandler::getComplexType(NamespacedIdentifier id)
{
	resolve(id, true);

	hise::UriErrorLogger::SimpleProfiler lookup("complex type lookup");
	// Keep the original first-match order for explicit types shadowing aliases.
	const auto name = id.toString();
	const bool plain = !name.containsChar('<') && !name.startsWith("template ");
	for (auto c : complexTypes)
	{
		if (plain ? c->matchesPlainId(id) : c->matchesId(id))
			return c;
	}

	return nullptr;
}

snex::jit::ComplexType::Ptr NamespaceHandler::getExistingTemplateInstantiation(NamespacedIdentifier id, const TemplateParameter::List& tp)
{
	for (auto c : complexTypes)
	{
		if (auto st = dynamic_cast<StructType*>(c))
		{
			if (st->id == id)
			{
				auto stp = st->getTemplateInstanceParameters();

				if (stp.size() == tp.size())
				{
					bool allOk = true;

					for (int i = 0; i < stp.size(); i++)
					{
						if (stp[i].isResolved())
						{
							if (stp[i].constantDefined)
							{
								allOk &= stp[i].constant == tp[i].constant;
							}
							else
							{
								allOk &= stp[i].type == tp[i].type;
							}
						}
					}

					if (allOk)
						return c;
				}
			}
		}
	}
	
	return nullptr;
}

snex::jit::TypeInfo NamespaceHandler::parseTypeFromTextInput(const String& input, int lineNumber)
{
	ExpressionTypeParser etp(*this, input, lineNumber);
	return etp.parseType();
}

bool NamespaceHandler::changeSymbolType(NamespacedIdentifier id, SymbolType newType)
{
	resolve(id, false);

	if (auto e = get(id.getParent()))
	{
		for (auto& a : e->aliases)
		{
			if (a.id == id)
			{
				a.symbolType = newType;
				return true;
			}
		}
	}

	return false;
}

void NamespaceHandler::pushNamespace(const NamespacedIdentifier& namespaceId)
{
	if (auto e = get(namespaceId))
	{
		currentNamespace = e.get();
		currentParent = e->parent;
		return;
	}

	if (namespaceId.isExplicit())
	{
		pushNamespace(namespaceId.getIdentifier());
		return;
	}
		
	jassert(!namespaceId.isExplicit());

	auto p = namespaceId.getParent();

	pushNamespace(p);
	pushNamespace(namespaceId.getIdentifier());
}

void NamespaceHandler::pushNamespace(const Identifier& id)
{
	if (currentNamespace == nullptr)
	{
		jassert(!id.isValid());

		currentNamespace = new Namespace();
		currentNamespace->id = NamespacedIdentifier();
		existingNamespace.add(currentNamespace);
		return;
	}

	if (!id.isValid())
	{
		currentNamespace = getRoot();
		return;
	}

	jassert(id.isValid());

	auto newId = currentNamespace->id.getChildId(id);
	currentParent = currentNamespace;

	if (auto existing = get(newId))
	{
		currentNamespace = existing.get();
	}
	else
	{
		currentNamespace = new Namespace();
		currentNamespace->id = newId;
		currentNamespace->internalSymbol = internalSymbolMode;
		currentNamespace->parent = currentParent;
		existingNamespace.add(currentNamespace);

		currentParent->childNamespaces.add(currentNamespace);
	}

	jassert(currentParent->childNamespaces.contains(currentNamespace));
}

snex::NamespacedIdentifier NamespaceHandler::getRootId() const
{
	return getRoot()->id;
}

bool NamespaceHandler::isNamespace(const NamespacedIdentifier& possibleNamespace) const
{
	return get(possibleNamespace) != nullptr;
}

juce::Result NamespaceHandler::popNamespace()
{
	if (currentNamespace == getRoot())
		return Result::ok();

	if (currentParent == nullptr)
		return Result::fail("Can't pop namespace");

	currentNamespace = currentNamespace->parent;

	return Result::ok();
}

void NamespaceHandler::addEnumValues(const NamespacedIdentifier& id, const Array<EnumItem>& items,
                                     bool scoped, const SymbolDebugInfo& info)
{
	auto populate = [&]()
	{
		const auto parent = getCurrentNamespaceIdentifier();
		// Const marks scoped enums, which require an explicit conversion to int.
		TypeInfo type(Types::ID::Integer, scoped, false);
		for (const auto& item : items)
		{
			const auto key = parent.getChildId(item.id);
			addSymbol(key, type, EnumValue, info);
			addConstant(key, item.value);
		}
	};
	{
		ScopedNamespaceSetter scope(*this, id);
		populate();
	}
	if (!scoped) populate();
}

void NamespaceHandler::registerParameterEnum(const String& owner)
{
	const auto it = parameterEnums.find(owner);
	if (it == parameterEnums.end() || it->second.isEmpty()) return;
	const auto id = getCurrentNamespaceIdentifier().getChildId(Identifier("Parameters"));
	addSymbol(id, TypeInfo(Types::ID::Integer, true, false), Enum, {});
	Array<EnumItem> values;
	for (const auto& name : it->second) values.add({ Identifier(name), values.size() });
	values.add({ Identifier("NumParameters"), values.size() });
	addEnumValues(id, values, false, {});
}

snex::NamespacedIdentifier NamespaceHandler::getCurrentNamespaceIdentifier() const
{
	if (currentNamespace == nullptr)
		return {};

	return currentNamespace->id;
}

juce::String NamespaceHandler::dump() const
{
	return getRoot()->dump(0);
}

juce::Result NamespaceHandler::addUsedNamespace(const NamespacedIdentifier& usedNamespace)
{
	if (auto existing = get(usedNamespace))
	{
		currentNamespace->usedNamespaces.add(existing);
		return Result::ok();
	}
	else
		return Result::fail("Can't find namespace " + usedNamespace.toString());
}

juce::Result NamespaceHandler::resolve(NamespacedIdentifier& id, bool allowZeroMatch /*= false*/) const
{
	if (skipResolving)
		return Result::ok();

	hise::UriErrorLogger::SimpleProfiler resolveName("namespace resolution");
	if (currentNamespace == nullptr)
		return Result::fail("no namespace available");

	if (currentNamespace->contains(id))
	{
		return Result::ok();
	}

	auto name = id.getIdentifier();

	

	const auto parent = id.getParent();
	const bool isExplicitId = parent.isValid() && parent != currentNamespace->id;

	if (!isExplicitId)
	{
		Namespace::WeakPtr p = currentNamespace->parent;

		while (p != nullptr)
		{
			auto parentId = p->id.getChildId(name);

			if (p->contains(parentId))
			{
				id = parentId;
				return Result::ok();
			}

			p = p->parent;
		}
	}

	Array<NamespacedIdentifier> matches;

	auto existing = get(parent);

	auto possibleOtherParent = currentNamespace->id;

	while(existing == nullptr && possibleOtherParent.isValid())
	{
		auto subParent = parent.relocate({}, possibleOtherParent);

		existing = get(subParent);

		ScopedValueSetter<bool> svs(skipResolving, true);

		if (isTemplateTypeArgument(subParent))
		{
			for (const auto& tp : getCurrentTemplateParameters())
			{
				if (tp.argumentId == subParent)
				{
					auto actualParent = tp.type.getTypedComplexType<StructType>()->id;
					
					existing = get(actualParent);
					break;
				}
			}
		}

		possibleOtherParent = possibleOtherParent.getParent();
	}

	if (existing != nullptr)
	{
		auto possibleSymbol = existing->id.getChildId(name);

		if (existing->contains(possibleSymbol))
			matches.add(possibleSymbol);
		else
		{
			for (auto un : existing->usedNamespaces)
			{
				possibleSymbol = un->id.getChildId(name);

				if (un->contains(possibleSymbol))
					matches.add(possibleSymbol);
			}
		}
	}

	if (!allowZeroMatch && matches.size() == 0)
		return Result::fail(name.toString() + " can't be resolved");

	if (matches.size() > 1)
		return Result::fail(name.toString() + " is ambiguous");

	if (matches.size() == 1)
		id = matches.getFirst();

	return Result::ok();
}

void NamespaceHandler::addSymbol(const NamespacedIdentifier& id, const TypeInfo& t, SymbolType symbolType, const SymbolDebugInfo& info)
{
	jassert(id.getParent() == currentNamespace->id);

	currentNamespace->internalSymbol = internalSymbolMode;
	currentNamespace->addSymbol(id, t, symbolType, currentVisibility, info);
}

void NamespaceHandler::setSymbolCode(const NamespacedIdentifier& id, const String& tokenToInsert)
{
	if (auto p = get(id.getParent()))
	{
		for (auto& a : p->aliases)
		{
			if (a.id == id)
			{
				a.codeToInsert = tokenToInsert;
				return;
			}
		}
	}
}

Result NamespaceHandler::addConstant(const NamespacedIdentifier& id, const VariableStorage& v)
{
	for (auto& a : currentNamespace->aliases)
	{
		if (a.id == id)
		{
			if (a.type == v.getType())
				a.constantValue = v;
			else
				a.constantValue = VariableStorage(a.type.getType(), (double)v);
			
			return Result::ok();
		}
	}

	return Result::fail("fail");
}

juce::Result NamespaceHandler::setTypeInfo(const NamespacedIdentifier& id, SymbolType expectedType, const TypeInfo& t)
{
	if (auto p = get(id.getParent()))
	{
		for (auto& a : p->aliases)
		{
			if (a.id == id)
			{
				if (a.symbolType == expectedType)
				{
					a.type = t;
					return Result::ok();
				}
				else
					return Result::fail("Symbol type mismatch");
			}
		}

		return Result::fail("Can't find symbol");
	}

	return Result::fail("Can't find namespace");
}



Result NamespaceHandler::copySymbolsFromExistingNamespace(const NamespacedIdentifier& existingNamespace)
{
	auto currentId = getCurrentNamespaceIdentifier();

	jassert(!currentId.isNull());

	if (auto e = get(existingNamespace))
	{
		for (auto a : e->aliases)
		{
			auto id = currentId.getChildId(a.id.getIdentifier());
			currentNamespace->addSymbol(id, a.type, a.symbolType, a.visibility, a.debugInfo);
			if (isConstantSymbol(a.symbolType) && !a.constantValue.isVoid())
				addConstant(id, a.constantValue);
		}
	}
	else
	{
		return Result::fail("Can't find " + existingNamespace.toString());
	}

	return Result::ok();
}

snex::jit::NamespaceHandler::Namespace::WeakPtr NamespaceHandler::getNamespaceForLineNumber(int lineNumber) const
{
	if (auto root = getRoot())
	{
		return root->getNamespaceForLineNumber(lineNumber);
	}

	return nullptr;
}




String NamespaceHandler::getDescriptionForItem(const NamespacedIdentifier& n) const
{
	if (auto existing = get(n.getParent()))
	{
		for (const auto& a : existing->aliases)
		{
			if (a.id == n)
				return a.toString();
		}
	}

	return {};
}

bool NamespaceHandler::isConstantSymbol(SymbolType t)
{
	return t == TemplateConstant || t == PreprocessorConstant || t == Constant || t == EnumValue;
}

bool NamespaceHandler::isTemplateTypeArgument(NamespacedIdentifier& classId) const
{
	resolve(classId);

	if (auto p = get(classId.getParent()))
	{
		for (const auto& a : p->aliases)
		{
			if (a.id == classId)
				return a.symbolType == SymbolType::TemplateType;
		}
	}

	return false;
}

bool NamespaceHandler::isTemplateConstantArgument(NamespacedIdentifier& classId) const
{
	resolve(classId);

	if (auto p = get(classId.getParent()))
	{
		for (const auto& a : p->aliases)
		{
			if (a.id == classId)
				return a.symbolType == SymbolType::TemplateConstant;
		}
	}

	return false;
}

bool NamespaceHandler::isTemplateFunction(TemplateInstance& functionId) const
{
	resolve(functionId.id, true);

	for (auto& t : templateFunctionIds)
	{
		if (t.id == functionId)
			return true;
	}

	return false;
}

bool NamespaceHandler::isTemplateClass(TemplateInstance& classId) const
{
	resolve(classId.id, true);

	int checks = 0;
	for (const auto& t : templateClassIds)
	{
		++checks;
		if (t.id == classId)
		{
			hise::UriErrorLogger::SimpleProfiler::count("templateClassChecks", checks);
			return true;
		}
	}

	hise::UriErrorLogger::SimpleProfiler::count("templateClassChecks", checks);
	return false;
}

const NamespaceHandler::TemplateAlias* NamespaceHandler::getTemplateAlias(const NamespacedIdentifier& id) const
{
	for (const auto& alias : templateAliases)
		if (alias.id == id)
			return &alias;

	return nullptr;
}

TypeInfo NamespaceHandler::TemplateAlias::instantiate(NamespaceHandler& handler,
	const TemplateParameter::List& args, Result& r) const
{
	if (args.size() != parameters.size())
	{
		r = Result::fail(id.toString() + ": expected " + String(parameters.size()) + " template arguments");
		return {};
	}

	for (int i = 0; i < parameters.size(); ++i)
	{
		const auto& formal = parameters.getReference(i);
		const auto& arg = args.getReference(i);
		auto placeholder = arg.type.getTemplateId();
		const bool integer = arg.t == TemplateParameter::ConstantInteger
			|| (arg.type.isTemplateType() && handler.isTemplateConstantArgument(placeholder));

		if (integer != (formal.t == TemplateParameter::IntegerTemplateArgument))
		{
			r = Result::fail(formal.argumentId.toString() + (integer ? ": expected type" : ": expected integer"));
			return {};
		}
	}

	// Walk the target, not the formal list: a placeholder may be repeated, reordered or unused.
	// Never instantiate a factory directly: an enclosing template may still supply a placeholder.
	auto substitute = [&](auto& self, TemplateParameter value) -> TemplateParameter
	{
		if (value.type.isTemplateType())
		{
			for (int i = 0; i < parameters.size(); ++i)
				if (parameters.getReference(i).argumentId == value.type.getTemplateId())
					return args.getReference(i);
		}
		else if (auto t = value.type.getTypedIfComplexType<TemplatedComplexType>())
		{
			auto children = t->getTemplateInstanceParameters();

			for (auto& child : children)
			{
				child = self(self, child);

				if (r.failed())
					return {};
			}

			auto result = handler.createTemplateInstantiation({ t->getTemplateClassId(), {} }, children, r);

			if (r.failed() || result == nullptr)
			{
				if (r.wasOk())
					r = Result::fail("Cannot instantiate " + t->getTemplateClassId().toString());

				return {};
			}

			value.type = TypeInfo(result, value.type.isConst(), value.type.isRef());
		}

		return value;
	};

	return substitute(substitute, TemplateParameter(target)).type;
}

bool NamespaceHandler::isTemplateClassId(NamespacedIdentifier& classId) const
{
	resolve(classId, true);

	if (getTemplateAlias(classId) != nullptr)
		return true;

	for (auto& t : templateClassIds)
	{
		if (t.id.id == classId)
			return true;
	}

	return false;
}

Array<snex::jit::TemplateObject> NamespaceHandler::getTemplateClassTypes() const
{
	Array<snex::jit::TemplateObject> tc;
	tc.addArray(templateClassIds);
	return tc;
}

snex::jit::ComplexType::Ptr NamespaceHandler::createTemplateInstantiation(const TemplateInstance& id, const Array<TemplateParameter>& tp, juce::Result& r)
{
	hise::UriErrorLogger::SimpleProfiler profile("instantiate template class");
	// This is only used for template functions (for now???)
	jassert(id.tp.isEmpty());

	if (auto alias = getTemplateAlias(id.id))
	{
		hise::UriErrorLogger::SimpleProfiler::count("aliasRequests");
		auto target = alias->instantiate(*this, tp, r);

		if (r.wasOk() && !target.isComplexType())
			r = Result::fail(id.id.toString() + ": expected a complex type");

		return r.failed() ? nullptr : target.getComplexType();
	}

	auto copy = TemplateInstance(id);

	if (!isTemplateClass(copy))
		return nullptr;

	jassert(isTemplateClass(copy));

	bool createTemplatedComplexType = false;

	for (const auto& p : tp)
	{
		// A dependent child such as math::add<NV> also defers construction of its container.
		if (p.type.isTemplateType() || p.type.getTypedIfComplexType<TemplatedComplexType>() != nullptr)
		{
			createTemplatedComplexType = true;
			break;
		}
	}

	int checks = 0;
	for (const auto& c : templateClassIds)
	{
		++checks;
		if (c.id == id)
		{
			profile.count("factoryLookupChecks", checks);
			TemplateObject::ConstructData d(id);
			d.handler = this;
			d.tp = tp;
			d.r = &r;
			
			ComplexType::Ptr ptr;

			if (createTemplatedComplexType)
			{
				profile.count("dependentTypes");
				ptr = new TemplatedComplexType(c, d);
			}
			else
			{
				// Recursive registration can invalidate the array entry during the callback.
				auto makeClassType = c.makeClassType;
				hise::UriErrorLogger::SimpleProfiler factory("template class factory");
				ptr = makeClassType(d);
			}

			if (!r.wasOk())
				return ptr;

			r = Result::ok();

			auto registered = registerComplexTypeOrReturnExisting(ptr);
			if (!createTemplatedComplexType && registered != ptr)
				profile.count("replacedFactoryResults");

			if (auto typed = dynamic_cast<ComplexTypeWithTemplateParameters*>(registered.get()))
			{
				jassert(TemplateParameter::ListOps::isParameter(typed->getTemplateInstanceParameters()));
			}
			else
			{
				jassertfalse;
			}

			return registered;
		}
	}

	profile.count("factoryLookupChecks", checks);
	r = Result::fail("Can't find template class");

	return nullptr;
}

void NamespaceHandler::createTemplateFunction(const TemplateInstance& id, const Array<TemplateParameter>& tp, juce::Result& r)
{
	hise::UriErrorLogger::SimpleProfiler profile("instantiate template function");
	bool found = false;

	for (const auto& f : templateFunctionIds)
	{
		if (f.id == id &&
			TemplateParameter::ListOps::isValidTemplateAmount(f.argList, tp.size()))
		{
			bool matchingTemplateTypes = true;

			for (int i = 0; i < tp.size() && i < f.argList.size(); ++i)
			{
				if (f.argList[i].t == TemplateParameter::TypeTemplateArgument)
					matchingTemplateTypes &= tp[i].t == TemplateParameter::Type ||
						tp[i].t == TemplateParameter::TypeTemplateArgument;
				else if (f.argList[i].t == TemplateParameter::IntegerTemplateArgument)
					matchingTemplateTypes &= tp[i].t == TemplateParameter::ConstantInteger ||
						tp[i].t == TemplateParameter::IntegerTemplateArgument;
			}

			if (!matchingTemplateTypes)
				continue;

			// Overloads with the same template arguments can have different function arguments.
			// Instantiate each candidate so regular function overload resolution can select the call.
			TemplateObject::ConstructData d(id);
			d.r = &r;
			d.handler = this;
			d.tp = tp;

			f.makeFunction(d);
			if (r.failed())
				return;

			found = true;
		}
	}

	if (!found)
		r = Result::fail("Can't instantiate function template " + id.toString());
	return;// {};
}

bool NamespaceHandler::rootHasNamespace(const NamespacedIdentifier& id) const
{
	auto type = getSymbolType(id);
	auto ns = get(id);
	
	return type == Unknown || (type == Struct && ns != nullptr) ||
							  (type == Function);
}




int NamespaceHandler::getDefinitionLine(int lineNumber, const String& token)
{
	auto getNId = [this](int lineNumber, const String& token)
	{
		auto id = NamespacedIdentifier::fromString(token);

		if (id.isExplicit())
		{
			if (auto nId = get(id))
				return id;

			if (auto e = getNamespaceForLineNumber(lineNumber))
			{
				id = e->id.getChildId(token);

				switchToExistingNamespace(e->id);
				resolve(id);
			}
		}

		return id;
	};

	auto getType = [this](const NamespacedIdentifier& id, int lineNumber)
	{
		auto t = getVariableType(id);

		if (t.isDynamic())
		{
			ExpressionTypeParser etp(*this, id.toString(), lineNumber);

			return etp.parseType();
		}
	};

	auto getLineNumber = [](const Alias& a)
	{
		auto number = a.debugInfo.lineNumber;

		if (a.symbolType == SymbolType::Struct || a.symbolType == SymbolType::TemplatedClass ||
			a.symbolType == SymbolType::NamespacePlaceholder)
			number -= 1;

		return number;
	};

	auto getLineNumberN = [](Namespace* n)
	{
		return n->debugInfo.lineNumber - 1;
	};
	
	if (token.contains("."))
	{
		auto beforeDot = token.upToLastOccurrenceOf(".", false, false);
		auto afterDot = token.fromLastOccurrenceOf(".", false, false);

		auto beforeId = getNId(lineNumber, beforeDot);
		auto type = getVariableType(beforeId);

		if (type.isDynamic())
		{
			ExpressionTypeParser etp(*this, beforeDot, lineNumber);
			type = etp.parseType();
		}

		if (auto st = type.getTypedIfComplexType<StructType>())
		{
			if (auto e = get(st->id))
			{
				for (const auto& a : e->aliases)
				{
					if (a.id.id.toString() == afterDot)
					{
						return getLineNumber(a);
					}
				}
			}
		}
		else
		{
			
		}
	}

	auto id = getNId(lineNumber, token);

	if (auto ns = get(id))
	{
		return getLineNumberN(ns.get());
	}

	if (auto existing = get(id.getParent()))
	{
		

		for (const auto& a : existing->aliases)
		{
			if (a.id == id)
			{
				return getLineNumber(a);
			}
		}
	}
	
	return -1;
}

void NamespaceHandler::collectVariableNames(std::set<String>& variables, std::set<String>& reserved) const
{
	for (auto ns : existingNamespace)
	{
		reserved.insert(ns->id.getIdentifier().toString());
		for (const auto& a : ns->aliases)
		{
			const bool isVariable = !a.internalSymbol && a.symbolType == Variable;
			(isVariable ? variables : reserved).insert(a.id.getIdentifier().toString());
		}
	}
}

NamespaceHandler::SymbolType NamespaceHandler::getSymbolType(const NamespacedIdentifier& id) const
{
	if (auto p = get(id.getParent()))
	{
		for (const auto& a : p->aliases)
		{
			if (a.id == id)
				return a.symbolType;
		}
	}

	return NamespaceHandler::SymbolType::Unknown;
}

TypeInfo NamespaceHandler::getAliasType(const NamespacedIdentifier& aliasId) const
{
	return getTypeInfo(aliasId, { SymbolType::Struct, SymbolType::UsingAlias, SymbolType::TemplateType });
}

TypeInfo NamespaceHandler::getVariableType(const NamespacedIdentifier& variableId) const
{
	return getTypeInfo(variableId, { SymbolType::TemplateConstant, SymbolType::Variable, SymbolType::Constant, SymbolType::Function, SymbolType::EnumValue });
}

snex::VariableStorage NamespaceHandler::getConstantValue(const NamespacedIdentifier& variableId) const
{
	auto p = variableId.getParent();

	if (auto existing = get(p))
	{
		for (const auto& a : existing->aliases)
		{
			if (a.id == variableId && isConstantSymbol(a.symbolType))
				return a.constantValue;
		}
	}

	return {};
}

juce::StringArray NamespaceHandler::getEnumValues(const NamespacedIdentifier& enumId) const
{
	StringArray sa;

	if (auto existing = get(enumId))
	{
		for (auto& a : existing->aliases)
		{
			if (a.symbolType == SymbolType::EnumValue)
			{
				sa.add(a.id.getIdentifier().toString());
			}
		}
	}

	return sa;
}

bool NamespaceHandler::isStaticFunctionClass(const NamespacedIdentifier& classId) const
{
	auto p = classId.getParent();

	if (auto existing = get(p))
	{
		for (auto& a : existing->aliases)
		{
			if (a.id == classId && a.symbolType == StaticFunctionClass)
				return true;
		}
	}

	return false;
}

bool NamespaceHandler::isClassEnumValue(const NamespacedIdentifier& classId) const
{
	if (auto e = get(classId.getParent()))
	{
		for (const auto& a : e->aliases)
		{
			if (a.id == classId)
			{
				auto isEnum = a.symbolType == SymbolType::EnumValue;
				auto isClassEnum = a.type.isConst();

				return isEnum && isClassEnum;
			}
		}
	}

	return false;
}

juce::Result NamespaceHandler::switchToExistingNamespace(const NamespacedIdentifier& id)
{
	if (auto e = get(id))
	{
		currentNamespace = e.get();
	}

	return Result::ok();
}

void NamespaceHandler::addTemplateClass(const TemplateObject& s)
{
	jassert(TemplateParameter::ListOps::isArgumentOrEmpty(s.argList));
	jassert(s.makeClassType);
	jassert(!s.makeFunction);
	jassert(!s.functionArgs);

	for (auto& tc : templateClassIds)
	{
		if (s.id.isParentOf(tc.id))
		{
			TemplateParameter::List newList;
			newList.addArray(s.argList);
			newList.addArray(tc.argList);

			tc.argList = newList;
		}
	}

	if (currentNamespace == nullptr)
		pushNamespace(Identifier());

	Alias a;
	a.id = s.id.id;
	a.symbolType = TemplatedClass;
	a.visibility = currentVisibility;
	a.internalSymbol = internalSymbolMode;

	if (auto p = get(s.id.id.getParent()))
	{
		p->aliases.addIfNotAlreadyThere(a);
	}
	else
	{
		ScopedNamespaceSetter sns(*this, s.id.id.getParent());
		currentNamespace->aliases.addIfNotAlreadyThere(a);
	}


	templateClassIds.addIfNotAlreadyThere(s);
}

void NamespaceHandler::addTemplateFunction(const TemplateObject& f)
{
	jassert(TemplateParameter::ListOps::isArgument(f.argList));
	jassert(!f.makeClassType);
	jassert(f.makeFunction);
	jassert(f.functionArgs);

	if (currentNamespace == nullptr)
		pushNamespace(Identifier());

	if (auto p = get(f.id.id.getParent()))
	{
		Alias a;
		a.id = f.id.id;
		a.internalSymbol = internalSymbolMode;
		a.symbolType = TemplatedFunction;
		p->aliases.addIfNotAlreadyThere(a);
	}

	// TemplateObject equality compares only the ID and template arity. Function templates
	// can also overload on their runtime argument types, so compare those separately.
	for (const auto& existing : templateFunctionIds)
	{
		if (existing == f && existing.functionArgs() == f.functionArgs())
			return;
	}

	templateFunctionIds.add(f);
}

TemplateObject NamespaceHandler::getTemplateObject(const TemplateInstance& id, int numArgs) const
{
	for (const auto& c : templateClassIds)
	{
		if (c.id == id &&
			TemplateParameter::ListOps::isValidTemplateAmount(c.argList, numArgs))
			return c;
	}

	for (const auto& f : templateFunctionIds)
	{
		if (f.id == id && 
			TemplateParameter::ListOps::isValidTemplateAmount(f.argList, numArgs))
			return f;
	}

	return TemplateObject(TemplateInstance({}, {}));
}

juce::Array<snex::jit::TemplateObject> NamespaceHandler::getAllTemplateObjectsWith(const TemplateInstance& id) const
{
	Array<TemplateObject> matches;

	for (const auto& c : templateClassIds)
	{
		if (c.id == id)
			matches.add(c);
	}

	for (const auto& c : templateFunctionIds)
	{
		if (c.id == id)
			matches.add(c);
	}

	return matches;
}


juce::Result NamespaceHandler::checkVisiblity(const NamespacedIdentifier& id, const StructType* receiver) const
{
	auto check = [this](const Alias& a)
	{
		if (a.visibility == Visibility::Public)
			return Result::ok();

		auto parent = a.id.getParent();
		auto currentId = getCurrentNamespaceIdentifier();
		if (parent.isParentOf(currentId) || parent == currentId)
			return Result::ok();

		return Result::fail(a.toString().trim() + " is not accessible");
	};

	if (auto existing = get(id.getParent()))
		for (const auto& a : existing->aliases)
			if (a.id == id)
				return check(a);

	// Native templates do not register per-instance members in the shared namespace.
	if (receiver != nullptr && receiver->isExternalTemplate())
	{
		const auto name = id.getIdentifier();
		const bool field = receiver->hasMember(name);
		auto v = field ? receiver->getMemberVisibility(name) : receiver->getMethodVisibility(name);
		if (v == Visibility::Private || v == Visibility::Protected)
		{
			Alias a;
			a.id = receiver->id.getChildId(name);
			a.visibility = v;
			a.symbolType = field ? Variable : Function;
			if (field)
				a.type = receiver->getMemberTypeInfo(name);
			return check(a);
		}
	}

	return Result::ok();
}

snex::NamespacedIdentifier NamespaceHandler::createNonExistentIdForLocation(const NamespacedIdentifier& customParent, int lineNumber) const
{
	auto currentNamespace = customParent.isValid() ? customParent : getCurrentNamespaceIdentifier();
	// Avoid restarting the collision search at scope_0 for every block without line tracking.
#if !SNEX_PARSE_LINE_NUMBERS
	ignoreUnused(lineNumber);
#endif
	for (;;)
	{
#if SNEX_PARSE_LINE_NUMBERS
		const auto suffix = lineNumber++;
#else
		const auto suffix = nextAnonymousScope++;
#endif
		auto id = currentNamespace.getChildId(Identifier("scope_" + String(suffix)));
		if (!get(id))
			return id;
	}
}

snex::jit::TemplateParameter::List NamespaceHandler::getCurrentTemplateParameters() const
{
	TemplateParameter::List tp;

	for (const auto& ctp : currentTemplateParameters)
		tp.addArray(ctp);

	return tp;
}

void NamespaceHandler::setNamespacePosition(const NamespacedIdentifier& id, Point<int> s, Point<int> e, const SymbolDebugInfo& info)
{
	if (auto ex = get(id))
	{
		ex->setPosition({ s.getX(), e.getX() });
		ex->debugInfo = info;
	}
}

juce::Array<juce::Range<int>> NamespaceHandler::createLineRangesFromNamespaces() const
{
	Array<Range<int>> list;

	for (auto n : existingNamespace)
	{
		if (!n->lines.isEmpty())
			list.add(n->lines);
	}

	return list;
}

Result NamespaceHandler::validateHeapElements() const
{
	for (auto type : complexTypes)
	{
		auto array = dynamic_cast<DynType*>(type);
		if (array == nullptr || !array->ownsStorage() || !array->getElementType().isComplexType())
			continue;

		auto result = StructType::canBeHeapElement(array->getElementType());
		if (result.failed())
			return result;
	}
	return Result::ok();
}

juce::ReferenceCountedArray<snex::jit::ComplexType> NamespaceHandler::getComplexTypeList()
{
	juce::ReferenceCountedArray<snex::jit::ComplexType> l;
	l.addArray(complexTypes);
	return l;
}

bool NamespaceHandler::removeNamespace(const NamespacedIdentifier& id)
{
	jassert(!id.isNull());

	for (auto e : existingNamespace)
	{
		if (e->id == id)
		{
			existingNamespace.removeObject(e);
			return true;
		}
	}

	return false;
}

TypeInfo NamespaceHandler::getTypeInfo(const NamespacedIdentifier& aliasId, const Array<SymbolType>& t) const
{
	auto p = aliasId.getParent();

	if (auto existing = get(p))
	{
		for (const auto& a : existing->aliases)
		{
			if (a.id == aliasId && t.contains(a.symbolType))
				return a.type;
		}
	}

	return {};
}

snex::jit::NamespaceHandler::Namespace::WeakPtr NamespaceHandler::getRoot() const
{
	Namespace::WeakPtr r = existingNamespace.getFirst().get();

	if (r == nullptr)
		return nullptr;

	while (r->parent != nullptr)
		r = r->parent;

	return r;
}

snex::jit::NamespaceHandler::Namespace::Ptr NamespaceHandler::get(const NamespacedIdentifier& id) const
{
	for (auto e : existingNamespace)
	{
		if (e->id == id)
			return e;
	}

	return nullptr;
}

void NamespaceHandler::ScopedNamespaceSetter::clearCurrentNamespace()
{
	if (auto c = handler.currentNamespace.get())
	{
		for (int i = 0; i < c->aliases.size(); i++)
		{
			auto t = c->aliases[i].symbolType;

			if (t == SymbolType::Variable)
				c->aliases.remove(i--);
		}

	}
}

#if !HISE_NO_GUI_TOOLS
struct NamespaceHandler::SymbolToken::Parser: public ParserHelpers::TokenIterator
{
	Parser(NamespaceHandler& nh, Namespace::WeakPtr c, const String& t):
		token(t),
		ParserHelpers::TokenIterator(t),
		current(c),
		handler(nh)
	{}

	bool parseStructType()
	{
		StructType* st = nullptr;

		if (id.isValid())
			st = handler.getVariableType(id).getTypedIfComplexType<StructType>();
		else
			st = dynamic_cast<StructType*>(typePtr.get());

		if (st != nullptr)
		{
			id = st->id;
			typePtr = nullptr;

			if (currentType == JitTokens::identifier)
			{
				auto childId = parseIdentifier();
				id = id.getChildId(childId);
			}

			return true;
		}

		return false;
	}

	bool parseSubscript()
	{
		ArrayTypeBase* atb = nullptr;

		if (id.isValid())
			atb = handler.getVariableType(id).getTypedIfComplexType<ArrayTypeBase>();
		else
			atb = dynamic_cast<ArrayTypeBase*>(typePtr.get());

		if (atb != nullptr)
		{
			id = {};
			typePtr = atb->getElementType().getTypedIfComplexType<ComplexType>();

			while (!isEOF() && currentType != JitTokens::closeBracket)
			{
				skip();
			}

			return true;
		}

		return false;
	}
	
	

	bool parseSubAccess()
	{
		if(matchIf(JitTokens::dot))
		{
			return parseStructType();
		}
		if (matchIf(JitTokens::openBracket))
		{
			return parseSubscript();
		}
		else
		{
			skip();
		}

		return false;
	}

	Namespace::WeakPtr parseNamespaceForToken()
	{
		if (current == nullptr)
			return nullptr;

		try
		{
			

			id = NamespacedIdentifier(parseIdentifier());

			if (auto e = handler.get(id))
				return e.get();

			while (matchIf(JitTokens::double_colon))
			{
				if (currentType == JitTokens::identifier)
				{
					id = id.getChildId(parseIdentifier());
				}
				else
				{
					break;
				}
			}

			if (id.isExplicit())
				id = current->id.getChildId(id.getIdentifier());

			ScopedNamespaceSetter sns(handler, current->id);
			handler.resolve(id);

			if (auto aliasType = handler.getAliasType(id).getTypedIfComplexType<ComplexType>())
			{
				typePtr = aliasType;
				id = {};
			}

			while (!isEOF())
			{
				parseSubAccess();
			}

			if (id.isNull())
				parseStructType();

			return handler.get(id).get();
		}
		catch (ParserHelpers::Error& )
		{
			return nullptr;
		}
	}

	NamespacedIdentifier id;
	ComplexType::Ptr typePtr;
	String token;
	NamespaceHandler& handler;
	Namespace::WeakPtr current;
};


mcl::TokenCollection::List NamespaceHandler::getTokenList()
{
	using namespace mcl;

	TokenCollection::List l;

	for (auto n : existingNamespace)
	{
		Range<int> tokenScope = n->lines;

		Alias a;
		a.id = n->id;
		a.symbolType = SymbolType::NamespacePlaceholder;

		l.add(new SymbolToken(this, n, a));

		for (auto a : n->aliases)
		{
			if (a.symbolType == Function)
				continue;

			TokenCollection::TokenPtr p = new SymbolToken(this, n, a);

			bool found = false;

			if (!found)
				l.add(p);
		}
	}

	for (int i = 0; i < l.size(); i++)
	{
		if (l[i]->tokenContent.isEmpty())
		{
			l.remove(i--);
			continue;
		}

		for (int j = i + 1; j < l.size(); j++)
		{
			if (*l[j] == *l[i])
			{
				auto s = l[j]->tokenContent;
				l.remove(j--);
			}
		}
	}

	return l;
}


bool NamespaceHandler::SymbolToken::matches(const String& input, const String& previousToken, int lineNumber) const
{
	if (n == nullptr)
		return false;

	if (previousToken.isNotEmpty())
	{
		try
		{
			Parser p(*root.get(), root->getNamespaceForLineNumber(lineNumber), previousToken);

			if (auto realN = p.parseNamespaceForToken())
			{
				if (n.get() == realN)
				{
					if (a.visibility != Visibility::Public)
						return false;

					if (matchesInput(input, a.id.id.toString()))
						return true;
				}
			}
		}
		catch (ParserHelpers::Error& )
		{
			return false;
		}

		return false;
	}

	if (matchesInput(input, a.id.id.toString()))
	{
		return a.symbolType == NamespacePlaceholder || n.get() == root->getRoot() || n->lines.contains(lineNumber);
		
	}
	
	return false;
}


#endif

}
}
