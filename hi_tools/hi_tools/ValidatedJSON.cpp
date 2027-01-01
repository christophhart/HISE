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

namespace hise {
using namespace juce;

ValidatedJSON::Error ValidatedJSON::Error::ok() { return Error().withErrorType(ErrorType::OK); }

bool ValidatedJSON::Error::wasOk() const { return error == ErrorType::OK; }

ValidatedJSON::Error ValidatedJSON::Error::withErrorType(ErrorType t) const
{
	auto copy = *this;
	copy.error = t;
	return copy;
}

ValidatedJSON::Error ValidatedJSON::Error::withErrorMessage(const String& message) const
{
	auto copy = *this;
	copy.errorMessage = message;
	return copy;
}

ValidatedJSON::Error ValidatedJSON::Error::withParent(const String& expression) const
{
	auto copy = *this;
	copy.path.push_back(expression);
	return copy;
}

String ValidatedJSON::Error::getErrorMessage() const
{
	String msg;

	for (auto it = path.rbegin(); it != path.rend(); ++it)
		msg << *it;

	msg << ": ";

	switch (error)
	{
	case ErrorType::Uninitialised:		  msg << "uninitialised."; break;
	case ErrorType::InvalidFunctionAssignment:
										  msg << "can't reassign functions."; break;
	case ErrorType::MissingProperty:	  msg << "missing required property."; break;
	case ErrorType::FunctionArgsValidation:
										  msg << "argument validation failed."; break;
	case ErrorType::MissingFunctionArgs:  msg << "missing function parameter."; break;
	case ErrorType::UnregisteredProperty: msg << "unregistered property."; break;
	case ErrorType::ReentrantEvaluation:  msg << "reentrant evaluation of the same schema."; break;
	case ErrorType::InvalidValue:		  msg << "invalid value."; break;
	case ErrorType::TypeMismatch:		  msg << "type mismatch."; break;
	}

	if (errorMessage.isNotEmpty())
		msg << " (" << errorMessage << ")";

	return msg;
}

ValidatedJSON::MetadataItem::MetadataItem(InitList&& initValues)
{
	for (const auto& iv : initValues)
		parse(iv);
}

void ValidatedJSON::MetadataItem::parse(const std::pair<Key, var>& keyvalue)
{
	switch (keyvalue.first)
	{
	case Key::id:
		id = Identifier(keyvalue.second.toString());
		break;
	case Key::minimum: minimum = keyvalue.second; break;
	case Key::maximum: maximum = keyvalue.second; break;
	case Key::minItems: minItems = keyvalue.second; break;
	case Key::maxItems: maxItems = keyvalue.second; break;
	case Key::additionalProperties: additionalProperties = keyvalue.second; break;
	case Key::defaultValue:
		hasDefault = true;
		defaultValue = keyvalue.second;
		break;
	case Key::type:
		parseType(keyvalue.second, false);
		break;
	case Key::example:
		example = keyvalue.second.toString();
		break;
	case Key::availability:
		availability = keyvalue.second.toString();
		break;
	case Key::backend:
		backend = keyvalue.second.toString();
		break;
	case Key::badExample:
		badExample = keyvalue.second.toString();
		break;
	case Key::description:
		description = keyvalue.second.toString().trim();

		if (!description.endsWithChar('.'))
			description << '.';
		break;
	case Key::optional:
		optional = (bool)keyvalue.second;
		break;
	}
}

String ValidatedJSON::MetadataItem::getTypeString(const std::vector<DataType>& typeList)
{
	String s;

	for (auto& t : typeList)
	{
		switch (t)
		{
		case DataType::Unknown: s << "unknown"; break;
		case DataType::Void:	s << "void"; break;
		case DataType::Integer:	s << "int"; break;
		case DataType::Double:	s << "double"; break;
		case DataType::String:	s << "String"; break;
		case DataType::Enum:	s << "enum"; break;
		case DataType::Boolean: s << "bool"; break;
		case DataType::Function: s << "function"; break;
		case DataType::Warning: s << "warning"; break;
		case DataType::Hint: s << "hint"; break;
		case DataType::Array:	s << "Array[]"; break;
		case DataType::Signal:	s << "Signal"; break;
		case DataType::Nested:	s << "JSON"; break;
		}

		s << "|";
	}

	return s.upToLastOccurrenceOf("|", false, false);
}

void ValidatedJSON::MetadataItem::parseType(String typeValue, bool parseElementType)
{
	if (!parseElementType)
		typeString = typeValue;
	else
		elementTypeString = typeValue;

	auto& target = parseElementType ? allowedElementTypes : allowedTypes;
	if (!parseElementType && typeValue.startsWith("Array[") && typeValue.endsWithChar(']'))
	{
		target.push_back(DataType::Array);
		parseType(typeValue.substring(6, typeValue.length() - 1), true);
		return;
	}

	for (auto token : StringArray::fromTokens(typeValue, "|", ""))
	{
		if (token == "int")           target.push_back(DataType::Integer);
		else if (token == "bool")     target.push_back(DataType::Boolean);
		else if (token == "void")     target.push_back(DataType::Void);
		else if (token == "function") target.push_back(DataType::Function);
		else if (token == "warning")  target.push_back(DataType::Warning);
		else if (token == "hint")     target.push_back(DataType::Hint);
		else if (token == "double")   target.push_back(DataType::Double);
		else if (token == "String")   target.push_back(DataType::String);
		else if (token == "Signal")   target.push_back(DataType::Signal);
		else if (token == "JSON")     target.push_back(DataType::Nested);
		else if (token.startsWith("enum:"))
		{
			target.push_back(DataType::Enum);
			options = StringArray::fromTokens(token.substring(5), ",", "");
		}
		else
		{
			target.clear();
			return;
		}
	}
}

void ValidatedJSON::MetadataItem::clearEvaluation()
{
	evaluatedValue = var();
	for (auto* child : children)
		child->clearEvaluation();
}

ValidatedJSON::Error ValidatedJSON::MetadataItem::evaluate(const var& value)
{
	if (matchesType(DataType::Function) && defaultValue.isMethod())
		return Error().withErrorType(Error::ErrorType::InvalidFunctionAssignment).withParent(id.toString());

	if (value.isUndefined() || value.isVoid())
	{
		if (strict)
			return Error().withErrorType(Error::ErrorType::TypeMismatch).withParent(id.toString())
				.withErrorMessage("Expected " + typeString + (value.isVoid() ? ", got null" : ", got undefined"));
		if (matchesType(DataType::Void))
			return Error::ok();

		if (optional)
		{
			evaluatedValue = defaultValue;

			if (matchesType(DataType::Array))
				evaluatedValue = Array<var>();
			if (matchesType(DataType::Nested))
				evaluatedValue = new DynamicObject();

			return Error::ok();
		}
		else
		{
			return Error()
				.withErrorType(Error::ErrorType::MissingProperty)
				.withParent(id.toString());
		}
	}

	auto ok = evaluateType(value, allowedTypes);
	if (strict && ok.wasOk())
	{
		auto bounds = Schema::checkBounds(*this, value);
		if (!bounds.wasOk()) return bounds;
	}

	if (matchesType(DataType::Nested) && value.getDynamicObject() != nullptr)
	{
		evaluatedValue = value;

		if (ok.wasOk())
		{
			jassert(evaluatedValue.getDynamicObject() != nullptr);

			MetadataItem::List requiredChildren;

			for (auto c : children)
				if (!c->optional)
					requiredChildren.add(c);

			for (const auto& nv : evaluatedValue.getDynamicObject()->getProperties())
			{
				auto found = false;

				for (auto c : children)
				{
					if (c->id == nv.name)
					{
						requiredChildren.removeObject(c);

						found = true;
						auto ok = c->evaluate(nv.value);

						if (!ok.wasOk())
						{
							ok = ok.withParent(id.toString() + ".");
							return ok;
						}

						break;
					}
				}

				if (!found && strict && (additionalProperties.isVoid() || (bool)additionalProperties))
				{
					auto extra = Schema::checkJSON(nv.value, nv.name.toString());
					if (!extra.wasOk()) return extra.withParent(id.toString() + ".");
					continue;
				}

				if (!found)
					return Error().withErrorType(Error::ErrorType::UnregisteredProperty)
					.withParent(nv.name.toString())
					.withParent(id.toString() + ".");
			}

			if (auto firstMissing = requiredChildren.getFirst())
				return Error().withErrorType(Error::ErrorType::MissingProperty)
				.withParent(firstMissing->id.toString())
				.withParent(id.toString() + ".");

		}
	}
	else if (matchesType(DataType::Array))
	{
		evaluatedValue = value;

		if (ok.wasOk())
		{
			if (strict && children.size() != 1)
				return Error().withErrorType(Error::ErrorType::InvalidValue).withParent(id.toString())
					.withErrorMessage("Expected one item schema");

			if (matchesElementType(DataType::Nested)
			    && (children.size() != 1 || !children[0]->matchesType(DataType::Nested)))
				return Error().withErrorType(Error::ErrorType::InvalidValue).withParent(id.toString())
					.withErrorMessage("Array[JSON] requires one JSON element schema");

			if (!strict && evaluatedValue.size() == 0 && !optional)
				return Error().withErrorType(Error::ErrorType::InvalidValue)
				.withParent(id.toString())
				.withErrorMessage("Array must not be empty");

			int idx = 0;

			for (const auto& element : *evaluatedValue.getArray())
			{
				auto result = strict ? children[0]->evaluate(element) : evaluateType(element, allowedElementTypes);
				if (!strict && result.wasOk() && matchesElementType(DataType::Nested))
					result = children[0]->evaluate(element);

				if (!result.wasOk())
				{
					// Replace the schema's element name with the concrete array index.
					auto& parent = result.path.back();
					const auto suffix = strict ? parent.substring(children[0]->id.toString().length())
					                           : String(parent.endsWithChar('.') ? "." : "");
					parent = id.toString() + "[" + String(idx) + "]" + suffix;
					return result;
				}

				idx++;
			}
		}
	}
	else
	{
		if (ok.wasOk())
			evaluatedValue = value;
		else
			evaluatedValue = defaultValue;
	}

	return ok;
}

NamedValueSet& ValidatedJSON::MetadataItem::getProperties() const
{
	jassert(matchesType(DataType::Nested));
	return evaluatedValue.getDynamicObject()->getProperties();
}

Array<var>& ValidatedJSON::MetadataItem::getArray() const
{
	jassert(matchesType(DataType::Array));
	return *evaluatedValue.getArray();
}

ValidatedJSON::Error ValidatedJSON::MetadataItem::checkIfType(const String& parent, const std::vector<DataType>& expected, DataType valueType)
{
	if (!matchesTypeList(expected, valueType))
		return Error().withErrorType(Error::ErrorType::TypeMismatch)
		.withParent(parent)
		.withErrorMessage("Wrong type: " + getTypeString({ valueType }) + ". Expected: " + getTypeString(expected));
	else
		return Error::ok();
}

ValidatedJSON::Error ValidatedJSON::MetadataItem::evaluateType(const var& value, const std::vector<DataType>& expected) const
{
	if (value.isBool() && (strict || matchesTypeList(expected, DataType::Boolean)))
		return checkIfType(id.toString(), expected, DataType::Boolean);

	if (strict && (value.isInt() || value.isInt64() || value.isDouble()))
	{
		const double number = value;
		if (!std::isfinite(number))
			return Error().withErrorType(Error::ErrorType::InvalidValue).withParent(id.toString())
				.withErrorMessage("Expected a finite number");
		if (matchesTypeList(expected, DataType::Double) || std::trunc(number) == number)
			return checkIfType(id.toString(), expected, matchesTypeList(expected, DataType::Double)
			                   ? DataType::Double : DataType::Integer);
	}

	if (value.isString())
	{
		if (matchesTypeList(expected, DataType::Enum))
		{
			if (options.contains(value.toString()))
				return Error::ok();
			else
				return Error().withErrorType(Error::ErrorType::InvalidValue)
				.withParent(id.toString())
				.withErrorMessage("Wrong value: " + value.toString() + ". Available: " + options.joinIntoString(", "));
		}
		else
		{
			return checkIfType(id.toString(), expected, DataType::String);
		}
	}

	if (value.isBuffer())
		return checkIfType(id.toString(), expected, DataType::Signal);

	if (value.isMethod())
		return checkIfType(id.toString(), expected, DataType::Function);

	if (value.getDynamicObject() != nullptr)
	{
		if ((strict || matchesTypeList(expected, DataType::Function)) && Schema::isFunction(value))
			return checkIfType(id.toString(), expected, DataType::Function);
		return checkIfType(id.toString(), expected, DataType::Nested);
	}

	if (value.isArray())
	{
		if (matchesTypeList(expected, DataType::Array))
			return Error::ok();
		if (matchesTypeList(expected, DataType::Signal))
		{
			int idx = 0;

			for (const auto& v : *value.getArray())
			{
				if (v.isDouble() && !(std::abs((double)v) <= std::numeric_limits<float>::max()))
					return Error().withErrorType(Error::ErrorType::InvalidValue)
						.withParent("[" + String(idx) + "]").withParent(id.toString())
						.withErrorMessage("Expected a finite float");

				if (!v.isInt() && !v.isInt64() && !v.isDouble())
				{
					auto ok = evaluateType(v, { DataType::Double });
					ok.path.clear();
					ok = ok.withParent("[" + String(idx) + "]");
					ok = ok.withParent(id.toString());
					return ok;
				}

				idx++;
			}

			return Error::ok();
		}
	}

	if (value.isDouble())
		return checkIfType(id.toString(), expected, DataType::Double);
	if (value.isBool() || value.isInt() || value.isInt64())
		return checkIfType(id.toString(), expected, DataType::Integer);

	return checkIfType(id.toString(), expected, DataType::Unknown);
}

ValidatedJSON::MetadataItem* ValidatedJSON::MetadataItem::addProperty(InitList&& d)
{
	if (!matchesType(DataType::Nested) && !matchesElementType(DataType::Nested) && !matchesType(DataType::Function))
	{
		jassertfalse;
		return nullptr;
	}

	Ptr child = new MetadataItem(std::move(d));
	if (child->matchesType(DataType::Warning) || child->matchesType(DataType::Hint) ||
		child->matchesElementType(DataType::Warning) || child->matchesElementType(DataType::Hint))
	{
		DBG("Use addAdmonition() for warnings and hints");
		return nullptr;
	}
	children.add(child);
	return child.get();
}

ValidatedJSON::MetadataItem* ValidatedJSON::MetadataItem::addAdmonition(InitList&& d)
{
	Ptr item = new MetadataItem(std::move(d));
	if (item->allowedTypes.size() != 1 || (!item->matchesType(DataType::Warning) && !item->matchesType(DataType::Hint)))
	{
		DBG("addAdmonition() requires a single warning or hint type");
		return nullptr;
	}
	admonitions.add(item);
	return item.get();
}

String ValidatedJSON::MetadataItem::toHelpString(FormattingOptions o)
{
	String s;
	String nl = "\n";

	for (int i = 0; i < o.intendLevel; i++)
		nl << " ";

	s << nl;

	if (matchesType(DataType::Function) && !children.isEmpty())
	{
		auto formatDefault = [](const MetadataItem& item) -> String
		{
			if (!item.optional || item.defaultValue.isVoid())
				return {};
			return "=" + JSON::toString(item.defaultValue, true);
		};

		if (o.printComments)
		{
			auto header = o;
			header.printComments = false;
			header.jsFunctionSyntax = false;
			s << "/** " << toHelpString(header).trim();
			if (description.isNotEmpty())
				s << nl << " * " << description;

			auto describe = [&](auto& self, const MetadataItem& item, String path, const char* tag) -> void
			{
				s << nl << " * @" << tag << " {" << item.typeString << "}";
				if (path.isNotEmpty())
				{
					if (item.optional)
						s << " [" << path << formatDefault(item) << "]";
					else
						s << " " << path;
				}
				if (item.description.isNotEmpty())
					s << " - " << item.description;

				if (path.isEmpty())
					path = "result";
				const auto* fields = &item.children;
				if (item.matchesElementType(DataType::Nested) && item.children.size() == 1)
				{
					path << "[]";
					fields = &item.children[0]->children;
				}
				else if (!item.matchesType(DataType::Nested))
					return;

				for (auto* field : *fields)
					self(self, *field, path + "." + field->id.toString(), tag);
			};

			for (int i = 1; i < children.size(); ++i)
				describe(describe, *children[i], children[i]->id.toString(), "param");
			describe(describe, *children[0], {}, "returns");
			if (example.isNotEmpty())
				s << nl << " * @example " << example;
			s << nl << " */" << nl;
		}

		if (o.jsFunctionSyntax)
		{
			if (o.isRoot())
				s << "function " << id << "(";
			else
				s << id.toString().quoted() << ": function(";
		}
		else
		{
			s << children[0]->typeString << " ";
			if (o.className.isNotEmpty())
				s << o.className << ".";
			s << id << "(";
		}

		for (int i = 1; i < children.size(); ++i)
		{
			auto c = children[i];
			if (i > 1)
				s << ", ";
			if (!o.jsFunctionSyntax)
				s << c->typeString << " ";
			s << c->id;
			if (!o.jsFunctionSyntax)
				s << formatDefault(*c);
		}
		s << (o.jsFunctionSyntax ? ") {}" : ")");
		return s;
	}
	else
	{
		if (o.isRoot())
		{
			if (o.printComments)
			{
				s << "/** " << description << nl;
				s << "    " << "type: " << typeString;
				if (optional)
					s << ", [optional]";
				s << nl << "*/" << nl;
			}

			s << "var " << id << " = ";
		}
		else if (!matchesTypeList(o.elementTypes, DataType::Nested))
		{
			if (o.printComments)
			{
				s << "// " << description;
				s << " (" << typeString << ")";

				if (optional)
					s << " [optional]";
				s << nl;
			}

			s << id.toString() << ": ";

			if (example.isNotEmpty())
				s << example;
			else
			{
				if (matchesType(DataType::String) || matchesType(DataType::Enum))
				{
					s << defaultValue.toString().quoted();
				}
				else
				{
					s << defaultValue.toString();
				}
			}
		}

		if (matchesType(DataType::Nested) || matchesElementType(DataType::Nested))
		{
			auto nestedElement = matchesElementType(DataType::Nested);

			s << (!nestedElement ? "{" : "[");

			auto childOptions = o.nested().withElementType(allowedElementTypes);
			childOptions.className = id.toString();
			for (auto c : children)
			{
				s << c->toHelpString(childOptions);

				if (children.getLast().get() != c)
					s << ",";
			}

			s << nl << (!nestedElement ? "}" : "]");
		}
		else if (matchesType(DataType::Array) && example.isEmpty())
		{
			s << "[]";
		}

		if (o.isRoot())
			s << ";";

		return s;
	}
}

bool ValidatedJSON::MetadataItem::matchesTypeList(const std::vector<DataType>& list, DataType t)
{
	for (auto a : list)
		if (a == t)
			return true;

	return false;
}

bool ValidatedJSON::MetadataItem::matchesType(DataType t) const
{
	return matchesTypeList(allowedTypes, t);
}

bool ValidatedJSON::MetadataItem::matchesElementType(DataType t) const
{
	return matchesTypeList(allowedElementTypes, t);
}

ValidatedJSON::MetadataItem::FormattingOptions ValidatedJSON::MetadataItem::FormattingOptions::nested() const
{
	auto copy = *this;
	copy.intendLevel += 2;
	return copy;
}

ValidatedJSON::MetadataItem::FormattingOptions ValidatedJSON::MetadataItem::FormattingOptions::withElementType(const std::vector<DataType>& et)
{
	auto copy = *this;
	copy.elementTypes = et;
	return copy;
}

var ValidatedJSON::CallWrapper::operator()(const var::NativeFunctionArgs& args)
{
	ValidatedJSON scheme(data);

	try
	{
		return scheme.callWithValidation(args);
	}
	catch (Error& e)
	{
		throw e.getErrorMessage();
	}
}

ValidatedJSON::MetadataItem::Ptr ValidatedJSON::create(MetadataItem::InitList&& initValues)
{
	return new MetadataItem(std::move(initValues));
}

ValidatedJSON::ValidatedJSON(MetadataItem::Ptr data_) :
	data(data_),
	r(Error().withErrorType(Error::ErrorType::Uninitialised))
{}

ValidatedJSON::ValidatedJSON(MetadataItem::InitList && initValues) :
	data(create(std::move(initValues))),
	r(Error().withErrorType(Error::ErrorType::Uninitialised))
{}

ValidatedJSON& ValidatedJSON::operator=(const var & value)
{
	r = data->evaluate(value);
	if (data->strict && !r.wasOk()) data->clearEvaluation();
	evaluated = r.error != Error::ErrorType::InvalidFunctionAssignment;
	return *this;
}

DynamicObject::Ptr ValidatedJSON::createNativeObject() const
{
	jassert(data->matchesType(MetadataItem::DataType::Nested));
	DynamicObject::Ptr obj = new DynamicObject();
	for (auto* child : data->children)
	{
		if (obj->hasMethod(child->id) || !ValidatedJSON(child).registerAsMethod(obj.get()))
			return nullptr;
	}
	return obj;
}

String ValidatedJSON::createApiDocs(const Identifier& classId, DynamicObject* obj)
{
	String s;

	s << "var " << classId << " = {";
	bool first = true;

	for (const auto& nv : obj->getProperties())
	{
		auto f = nv.value.getNativeFunction();

		MetadataItem::FormattingOptions o;
		o.intendLevel = 2;
		o.className = classId.toString();

		if (auto cw = f.target<CallWrapper>())
		{
			if (!first)
				s << ",\n";
			s << cw->data->toHelpString(o);
			first = false;
		}
	}

	s << "\n};";
	return s;
}

Result ValidatedJSON::evaluate(const NamedValueSet& rootObject)
{
	if (data->strict && !rootObject.contains(data->id))
	{
		data->clearEvaluation();
		evaluated = true;
		r = Error().withErrorType(Error::ErrorType::MissingProperty).withParent(data->id.toString());
		return getResult();
	}
	*this = rootObject[data->id];
	return getResult();
}

struct ValidatedJSON::TreeProjection
{
	using Type = MetadataItem::DataType;

	static bool isTree(const MetadataItem& item)
	{
		return item.matchesType(Type::Nested)
		    || (item.matchesType(Type::Array) && item.matchesElementType(Type::Nested));
	}

	static bool isPrimitiveList(const std::vector<Type>& types)
	{
		for (auto t : types)
			if (t != Type::Integer && t != Type::Double && t != Type::String && t != Type::Enum)
				return false;

		return !types.empty();
	}

	// Check the entire schema before evaluation, including branches absent from this input.
	static Result checkSchema(const MetadataItem& item)
	{
		const auto name = item.id.toString();
		if (item.id.isNull())
			return Result::fail("Missing ValueTree schema ID");

		if (item.matchesType(Type::Array))
		{
			if (item.allowedTypes.size() != 1)
				return Result::fail(name + ": mixed array and non-array types");

			if (item.matchesElementType(Type::Nested))
			{
				if (item.allowedElementTypes.size() != 1 || item.children.size() != 1
				    || !item.children[0]->matchesType(Type::Nested))
					return Result::fail(name + ": expected one JSON element schema");

				return checkSchema(*item.children[0]);
			}

			if (!isPrimitiveList(item.allowedElementTypes) || !item.children.isEmpty())
				return Result::fail(name + ": unsupported array element schema");
		}
		else if (item.allowedTypes.size() == 1 && item.matchesType(Type::Nested))
		{
			Array<Identifier> ids;
			for (auto* field : item.children)
			{
				if (ids.contains(field->id))
					return Result::fail(name + ": duplicate field " + field->id.toString());

				ids.add(field->id);
				if (auto r = checkSchema(*field); r.failed())
					return r;
			}
		}
		else if (!isPrimitiveList(item.allowedTypes) || !item.children.isEmpty())
			return Result::fail(name + ": unsupported or mixed ValueTree types");

		return Result::ok();
	}

	static bool isPrimitive(const var& v)
	{
		return v.isBool() || v.isInt() || v.isInt64() || v.isDouble() || v.isString();
	}

	static bool canCopyProperty(const MetadataItem& field, const var& value)
	{
		if (!field.matchesType(Type::Array))
			return isPrimitive(value);

		if (auto* values = value.getArray())
		{
			for (const auto& v : *values)
				if (!isPrimitive(v))
					return false;

			return true;
		}

		return false;
	}

	// The element schema is reused. Its evaluatedValue cannot represent every row.
	static Result write(const MetadataItem& item, const var& value, ValueTree& tree)
	{
		if (item.matchesType(Type::Array))
		{
			auto* rows = value.getArray();
			if (rows == nullptr)
				return Result::fail(item.id.toString() + ": expected record array");

			for (const auto& row : *rows)
			{
				ValueTree child(item.children[0]->id);
				if (auto r = write(*item.children[0], row, child); r.failed())
					return r;
				tree.appendChild(child, nullptr);
			}
			return Result::ok();
		}

		auto* object = value.getDynamicObject();
		if (object == nullptr)
			return Result::fail(item.id.toString() + ": expected object");

		for (auto* field : item.children)
		{
			auto* v = object->getProperties().getVarPointer(field->id);
			if (v == nullptr)
				continue;

			if (isTree(*field))
			{
				ValueTree child(field->id);
				if (auto r = write(*field, *v, child); r.failed())
					return r;
				tree.appendChild(child, nullptr);
			}
			else if (canCopyProperty(*field, *v))
				tree.setProperty(field->id, v->clone(), nullptr);
			else
				return Result::fail(field->id.toString() + ": unsupported property value");
		}

		return Result::ok();
	}

	static Result read(const MetadataItem& item, const ValueTree& tree, var& value)
	{
		if (!tree.hasType(item.id))
			return Result::fail("Expected tree type " + item.id.toString());

		if (item.matchesType(Type::Array))
		{
			if (tree.getNumProperties() != 0)
				return Result::fail(item.id.toString() + ": unexpected properties on record array");

			Array<var> rows;
			for (const auto child : tree)
			{
				var row;
				if (auto r = read(*item.children[0], child, row); r.failed())
					return r;
				rows.add(row);
			}
			value = var(rows);
			return Result::ok();
		}

		DynamicObject::Ptr object = new DynamicObject();
		for (auto* field : item.children)
		{
			if (isTree(*field))
			{
				auto child = tree.getChildWithName(field->id);
				if (!child.isValid())
					continue;

				var nested;
				if (auto r = read(*field, child, nested); r.failed())
					return r;
				object->setProperty(field->id, nested);
			}
			else if (auto* v = tree.getPropertyPointer(field->id))
			{
				if (!canCopyProperty(*field, *v))
					return Result::fail(field->id.toString() + ": unsupported property value");

				object->setProperty(field->id, v->clone());
			}
		}

		// Each unique field consumes exactly one property or child, never both.
		if (object->getProperties().size() != tree.getNumProperties() + tree.getNumChildren())
			return Result::fail(item.id.toString() + ": unknown, misplaced or duplicate field");

		value = var(object.get());
		return Result::ok();
	}

	template <typename Callback> static Result run(ValidatedJSON& schema, Callback project)
	{
		try
		{
			ScopedEvaluator cleanup(schema);
			if (schema.data == nullptr || !isTree(*schema.data))
				return Result::fail("Expected a JSON or Array[JSON] root");

			if (auto r = checkSchema(*schema.data); r.failed())
				return r;

			return project(*schema.data);
		}
		catch (const Error& e)
		{
			return Result::fail(e.getErrorMessage());
		}
	}
};

Result ValidatedJSON::writeValueTree(ValueTree& target, const var& inputData)
{
	return TreeProjection::run(*this, [&](const MetadataItem& root)
	{
		*this = inputData;
		if (auto r = getResult(); r.failed())
			return r;

		ValueTree tree(root.id);
		if (auto r = TreeProjection::write(root, inputData, tree); r.failed())
			return r;

		target = tree;
		return Result::ok();
	});
}

Result ValidatedJSON::readValueTree(var& target, const ValueTree& inputData)
{
	return TreeProjection::run(*this, [&](const MetadataItem& root)
	{
		var value;
		if (auto r = TreeProjection::read(root, inputData, value); r.failed())
			return r;

		*this = value;
		if (auto r = getResult(); r.failed())
			return r;

		target = value;
		return Result::ok();
	});
}

ValidatedJSON::ScopedEvaluator::ScopedEvaluator(ValidatedJSON& schema_) :
	schema(schema_)
{
	// CallWrapper creates a new wrapper per invocation, but shares the metadata root.
	if (auto* root = schema.data.get())
	{
		if (root->evaluationActive)
			throw Error().withErrorType(Error::ErrorType::ReentrantEvaluation).withParent(root->id.toString());

		root->evaluationActive = true;
	}
}

ValidatedJSON::ScopedEvaluator::~ScopedEvaluator()
{
	schema.clearEvaluation();
	if (auto* root = schema.data.get())
		root->evaluationActive = false;
}

void ValidatedJSON::clearEvaluation()
{
	if (data != nullptr)
		data->clearEvaluation();
	evaluated = false;
	r = Error();
}

Identifier ValidatedJSON::getRootId() const { return data->id; }

Result ValidatedJSON::getResult() const
{
	if (r.wasOk())
		return Result::ok();

	return Result::fail(r.getErrorMessage());
}

int ValidatedJSON::size() const
{
	jassert(data->matchesType(MetadataItem::DataType::Array));
	const auto& v = getVarValue();
	return v.size();
}

String ValidatedJSON::toHelpString(bool printComments) const
{
	MetadataItem::FormattingOptions o;
	o.printComments = printComments;
	return data->toHelpString(o);
}

var::NativeFunction ValidatedJSON::getNativeFunction() const
{
	const auto& v = getVarValue();
	return v.getNativeFunction();
}

String ValidatedJSON::toString() const
{
	const auto& v = getVarValue();
	return v.toString();
}

VariantBuffer::Ptr ValidatedJSON::getBuffer() const
{
	if (data == nullptr)
		return nullptr;

	const auto& v = getVarValue();

	if (data->matchesType(MetadataItem::DataType::Signal))
	{
		if (v.isBuffer())
			return VariantBuffer::Ptr(v.getBuffer());
		else
		{
			VariantBuffer::Ptr converted(new VariantBuffer(v.size()));

			if (v.isArray())
			{
				int i = 0;

				for (auto& e : *v.getArray())
				{
					auto floatValue = (float)e;
					FloatSanitizers::sanitizeFloatNumber(floatValue);
					converted->setSample(i++, floatValue);
				}
			}

			return converted;
		}
	}

	return nullptr;
}

ValidatedJSON ValidatedJSON::addProperty(MetadataItem::InitList&& initList)
{
	auto p = data->addProperty(std::move(initList));
	return ValidatedJSON(p);
}

ValidatedJSON::MetadataItem* ValidatedJSON::addAdmonition(MetadataItem::InitList&& initList)
{
	return data->addAdmonition(std::move(initList));
}

ValidatedJSON ValidatedJSON::setReturnType(MetadataItem::InitList&& initList)
{
	jassert(data->matchesType(MetadataItem::DataType::Function));
	jassert(data->children.size() == 0);

	auto rv = data->addProperty(std::move(initList));
	if (rv != nullptr)
	{
		rv->nativeReturn = true;
		rv->id = Identifier("returnType");
	}

	return ValidatedJSON(rv);
}

ValidatedJSON ValidatedJSON::addArgs(MetadataItem::InitList&& initList)
{
	jassert(data->matchesType(MetadataItem::DataType::Function));
	jassert(data->children.size() >= 1);

	return addProperty(std::move(initList));
}

bool ValidatedJSON::isValidFunction() const
{
	using Type = MetadataItem::DataType;
	if (!data || !data->matchesType(Type::Function) || !data->id.isValid() || data->children.isEmpty())
		return false;

	bool optionalSeen = false;
	Array<Identifier> names;
	for (auto* item : data->children)
	{
		if (item->allowedTypes.empty() || (item->matchesType(Type::Array) && item->allowedElementTypes.empty())
		    || item->matchesElementType(Type::Void))
			return false;
		if (item->matchesElementType(Type::Nested)
		    && (item->children.size() != 1 || !item->children[0]->matchesType(Type::Nested)))
			return false;
		if (item == data->children.getFirst().get())
		{
			if (item->optional || (item->matchesType(Type::Void) && item->allowedTypes.size() != 1))
				return false;
			continue;
		}

		if (!item->id.isValid() || names.contains(item->id) || item->matchesType(Type::Void))
			return false;
		names.add(item->id);
		if (optionalSeen && !item->optional)
			return false;
		optionalSeen = item->optional;
		if (!item->defaultValue.isVoid())
		{
			auto result = item->evaluate(item->defaultValue);
			item->clearEvaluation();
			if (!result.wasOk())
				return false;
		}
	}
	return true;
}

String ValidatedJSON::getSignature() const
{
	MetadataItem::FormattingOptions o;
	o.jsFunctionSyntax = false;
	o.printComments = false;
	return data->toHelpString(o).trim();
}

var ValidatedJSON::callWithValidation(const var::NativeFunctionArgs& args)
{
	ScopedEvaluator cleanup(*this);

	const int numArgs = data->children.size() - 1;
	Array<var> actualArgs;
	actualArgs.ensureStorageAllocated(numArgs);

	if (args.numArguments > numArgs)
	{
		throw Error()
			.withErrorType(Error::ErrorType::FunctionArgsValidation)
			.withParent(getSignature())
			.withErrorMessage("Too many arguments. Expected: " + String(numArgs));
	}

	for (int i = 0; i < numArgs; i++)
	{
		ValidatedJSON va(data->children[i + 1]);

		if (i < args.numArguments)
		{
			va = args.arguments[i];
			if (!va.wasOk())
				throw va.r.withParent(getSignature() + " - ");
		}
		else if (!va.data->optional)
		{
			throw Error().withErrorType(Error::ErrorType::MissingFunctionArgs)
				.withErrorMessage(va.data->getQuotedId() + " is missing")
				.withParent(getSignature());
		}

		if (va.data->matchesType(MetadataItem::DataType::Signal) && va.getVarValue().isArray())
			actualArgs.add(var(va.getBuffer().get()));
		else
			actualArgs.add(va.getVarValue());
	}

	var::NativeFunctionArgs validatedArgs(args.thisObject, actualArgs.getRawDataPointer(), numArgs);
	auto rv = getNativeFunction()(validatedArgs);

	ValidatedJSON returnValidator(data->children[0]);
	returnValidator = rv;

	if (!returnValidator.wasOk())
	{
		throw returnValidator.r
			.withErrorType(Error::ErrorType::FunctionArgsValidation)
			.withParent(getSignature() + " - ");
	}

	return rv;
}

#if HI_RUN_UNIT_TESTS
struct ValidatedJSONTests : public juce::UnitTest
{
	using k = ValidatedJSON::MetadataItem::Key;
	using Args = var::NativeFunctionArgs;

	ValidatedJSONTests() : UnitTest("JSON Validator tests") {}

	void runTest() override
	{
		testSimple();
		testArray();
		testNested();
		testNestedNested();
		testFunction();
		testSignatures();
		testSignalCalls();
		testStructuredCalls();
		testJavascript();
	}

	void testSimple();
	void testArray();
	void testNested();
	void testNestedNested();
	void testFunction();
	void testSignatures();
	void testSignalCalls();
	void testStructuredCalls();
	void testJavascript();

	void expectOK(const ValidatedJSON& value, const String& errorMessage)
	{
		expectEquals(value.getResult().getErrorMessage(), String(), errorMessage);
	}

	void expectFail(const ValidatedJSON& value, const String& expectedError, const String& errorMessage)
	{
		expectEquals(value.getResult().getErrorMessage(), expectedError, errorMessage);
	}
};

void ValidatedJSONTests::testFunction()
{
	beginTest("testing functions");

	ValidatedJSON someValue({
		{ k::id, "someValue" },
		{ k::type, "int" },
		{ k::defaultValue, 12 },
	});

	ValidatedJSON testFunction({
		{ k::id, "testFunction" },
		{ k::type, "function" },
		{ k::description, "sums two values together."}
	});

	testFunction.setCallback([](const var::NativeFunctionArgs& args) -> var
	{
		return (int)args.arguments[0] + (int)args.arguments[1];
	});

	testFunction = 12;
	expectFail(testFunction, "testFunction: can't reassign functions.", "assignment rejected");


	DynamicObject::Ptr testClass = new DynamicObject();

	auto call = [testClass](const ValidatedJSON& f, const Array<var>& args) -> var
	{
		return testClass->invokeMethod(f.getRootId(), { var(testClass.get()), args.getRawDataPointer(), args.size() });
	};

	auto callAndExpectOK = [&](const ValidatedJSON& f, const Array<var>& args, const String& testName) -> var
	{
		try
		{
			return call(f, args);
		}
		catch (String& e)
		{
			expect(false, testName + " failed - " + e);
			return {};
		}
	};

	auto expectCallFail = [&](const ValidatedJSON& f, const Array<var>& args,
	                          const String& testName, const String& expectedError)
	{
		try
		{
			call(f, args);
			expect(false, testName + " call should throw");
		}
		catch (String& e)
		{
			expectEquals(e, expectedError, testName + " throws correct error message");
		}
	};

	auto rejected = !testFunction.registerAsMethod(testClass.get());
	expect(rejected, "no return type should reject registration");
	rejected = !someValue.registerAsMethod(testClass.get());
	expect(rejected, "non functions are rejected");

	testFunction.setReturnType({
		{ k::type, "int" },
		{ k::description, "The sum of the input parameters" }
	});

	testFunction.addArgs({
		{ k::id, "a" },
		{ k::type, "int|double" },
		{ k::optional, true },
		{ k::description, "The first addition operand." },
		{ k::defaultValue, 13 },
	});

	testFunction.addArgs({
		{ k::id, "b" },
		{ k::type, "int|double" },
		{ k::description, "The second addition operand." },
		{ k::optional, true },
		{ k::defaultValue, 4 },
	});

	auto accepted = testFunction.registerAsMethod(testClass.get());
	expect(accepted, "function with return type is accepted");

	auto v1 = (int)callAndExpectOK(testFunction, {}, "no args");
	auto v2 = (int)callAndExpectOK(testFunction, { 9 }, "1 arg");
	auto v3 = (int)callAndExpectOK(testFunction, { 2, 3 }, "two args");
	expectEquals((int)callAndExpectOK(testFunction, {}, "defaults after explicit values"), 17);

	expectEquals(v1, 13 + 4, "default argument resolution worked");
	expectEquals(v2, 9 + 4, "default argument resolution worked");
	expectEquals(v3, 2 + 3, "default argument resolution worked");

	expectCallFail(testFunction, { 1, 2, 3 }, "three args",
		"int testFunction(int|double a=13, int|double b=4): argument validation failed. (Too many arguments. Expected: 2)");

	expectCallFail(testFunction, { "invalid", "12" }, "invalid arg types",
		"int testFunction(int|double a=13, int|double b=4) - a: type mismatch. (Wrong type: String. Expected: int|double)");

	ValidatedJSON reqFunction({
		{ k::id, "reqFunction" },
		{ k::type, "function" },
		{ k::description, "Multiplies the input value with 12. The argument must be supplied."}
	});

	reqFunction.setCallback([](const var::NativeFunctionArgs& a)
	{
		return (int)a.arguments[0] * 12;
	});

	reqFunction.setReturnType({
		{ k::type, "int" },
		{ k::description, "The input value multiplied by 12."}
	});

	reqFunction.addArgs({
		{ k::id, "value" },
		{ k::type, "int"},
		{ k::description, "The value that is about to be multiplied."},
		{ k::optional, false }
	});

	accepted = reqFunction.registerAsMethod(testClass.get());
	expect(accepted, "reqFunction registered correctly");

	expectCallFail(reqFunction, {}, "missing args",
		"int reqFunction(int value): missing function parameter. (`value` is missing)");

	expectCallFail(reqFunction, { "wrong type" }, "wrong arg type",
		"int reqFunction(int value) - value: type mismatch. (Wrong type: String. Expected: int)");

	ValidatedJSON wrongReturnType({
		{ k::id, "wrongReturnType" },
		{ k::type, "function" },
		{ k::description, "should return an integer" }
	});

	wrongReturnType.setCallback([](const var::NativeFunctionArgs& a)
	{
		return var("nope");
	});

	wrongReturnType.setReturnType({
		{ k::type, "int" },
		{ k::description, "the integer that is never returned" }
	});

	expect(wrongReturnType.registerAsMethod(testClass.get()));

	expectCallFail(wrongReturnType, {}, "wrong return type",
		"int wrongReturnType() - returnType: argument validation failed. (Wrong type: String. Expected: int)");

	auto docs = ValidatedJSON::createApiDocs("TestClass", testClass.get());

	expect(docs.contains("int TestClass.testFunction(int|double a=13, int|double b=4)"));
	expect(docs.contains("@param {int|double} [a=13]"));
	expect(docs.contains("int TestClass.wrongReturnType()"));
}

/** Setup: Build signatures before binding callbacks.
 *  Scenario: Register valid and malformed methods on the same object.
 *  Expected: Only well-formed signatures appear in the generated Javascript.
 */
void ValidatedJSONTests::testSignatures()
{
	beginTest("Function signatures and documentation");
	DynamicObject::Ptr api = new DynamicObject();
	api->setProperty("other", 1);
	auto makeFunction = []()
	{
		ValidatedJSON f({ { k::id, "check" }, { k::type, "function" } });
		f.setReturnType({ { k::type, "void" } });
		f.setCallback([](const Args&) { return var(); });
		return f;
	};

	auto badOrder = makeFunction();
	badOrder.addArgs({ { k::id, "a" }, { k::type, "int" }, { k::optional, true } });
	badOrder.addArgs({ { k::id, "b" }, { k::type, "int" } });
	expect(!badOrder.registerAsMethod(api.get()), "Required arguments must precede optional ones");

	auto duplicate = makeFunction();
	for (int i = 0; i < 2; ++i)
		duplicate.addArgs({ { k::id, "a" }, { k::type, "int" } });
	expect(!duplicate.registerAsMethod(api.get()), "Duplicate argument names");
	for (auto type : { "void", "integer", "Array[invalid]", "Array[void]", "Array[JSON]" })
	{
		auto invalid = makeFunction();
		invalid.addArgs({ { k::id, "value" }, { k::type, type } });
		expect(!invalid.registerAsMethod(api.get()), "Invalid argument type: " + String(type));
	}

	auto wrongDefault = makeFunction();
	wrongDefault.addArgs({ { k::id, "a" }, { k::type, "int" }, { k::optional, true }, { k::defaultValue, "x" } });
	expect(!wrongDefault.registerAsMethod(api.get()), "Invalid default value");

	ValidatedJSON badReturn({ { k::id, "optionalReturn" }, { k::type, "function" } });
	badReturn.setReturnType({ { k::type, "int" }, { k::optional, true } });
	badReturn.setCallback([](const Args&) { return var(1); });
	expect(!badReturn.registerAsMethod(api.get()), "Optional return type");

	ValidatedJSON ping({ { k::id, "ping" }, { k::type, "function" },
		{ k::description, "No args, no result" }, { k::example, "Api.ping();" } });
	ping.setReturnType({ { k::type, "void" } });
	expect(!ping.registerAsMethod(api.get()), "Missing native implementation");
	ping.setCallback([](const Args&) { return var(); });
	expect(ping.registerAsMethod(api.get()));
	auto check = makeFunction();
	check.addArgs({ { k::id, "label" }, { k::type, "String" }, { k::optional, true }, { k::defaultValue, "ok" } });
	expect(check.registerAsMethod(api.get()));
	api->setProperty("ignored", 2);
	auto docs = ValidatedJSON::createApiDocs("Api", api.get());
	expect(docs.contains("void Api.ping()") && docs.contains("No args, no result."));
	expect(docs.contains("@example Api.ping();") && docs.contains("[label=\"ok\"]"));
	expect(!docs.contains("ignored") && !docs.contains("other"));
	JavascriptEngine js;
	auto parsed = js.execute(docs);
	expect(parsed.wasOk(), parsed.getErrorMessage());
}

/** Setup: Pass a borrowed buffer and numeric array to a registered method.
 *  Scenario: Exercise successful calls and argument, callback and result failures.
 *  Expected: Arrays become buffers, original buffers pass through, and no call retains samples.
 */
void ValidatedJSONTests::testSignalCalls()
{
	beginTest("Signal arguments and evaluation lifetime");
	DynamicObject::Ptr api = new DynamicObject();
	float samples[] = { 1.0f, 0.25f };
	var input(new VariantBuffer(samples, 2));
	auto* buffer = input.getBuffer();
	const int references = buffer->getReferenceCount();
	int calls = 0;
	ValidatedJSON f({ { k::id, "compare" }, { k::type, "function" } });
	f.setReturnType({ { k::type, "Signal" } });
	f.addArgs({ { k::id, "left" }, { k::type, "Signal" } });
	f.addArgs({ { k::id, "right" }, { k::type, "Signal" } });
	f.setCallback([&](const Args& args) -> var
	{
		++calls;
		expect(args.arguments[0].getBuffer() == buffer);
		auto* converted = args.arguments[1].getBuffer();
		expect(converted && converted->size == 2 && (*converted)[0] == 1.0f && (*converted)[1] == 0.25f);
		if (calls == 2)
			throw String("callback failed");
		if (calls == 3)
			return "not a signal";
		return args.arguments[0];
	});
	expect(f.registerAsMethod(api.get()));
	auto invoke = [&](const var& right, const String& expectedError)
	{
		try
		{
			const var args[] = { input, right };
			auto result = api->invokeMethod("compare", { var(api.get()), args, 2 });
			expect(expectedError.isEmpty(), "Expected failure: " + expectedError);
			expect(result.getBuffer() == buffer, "Returned buffer survives schema cleanup");
		}
		catch (const String& error)
		{
			expect(expectedError.isNotEmpty() && error.contains(expectedError), error);
		}
		expectEquals(buffer->getReferenceCount(), references, "No argument or result retained");
	};
	var valid(Array<var>{ var(1), var(0.25) });
	invoke(valid, {});
	invoke(Array<var>{ var(1), var("bad") }, "right[1]");
	invoke(Array<var>{ true }, "right[0]");
	invoke(Array<var>{ std::numeric_limits<double>::infinity() }, "right[0]");
	invoke(valid, "callback failed");
	invoke(valid, "returnType");
	invoke(valid, {});
	expectEquals(calls, 4, "Invalid arguments never reach the callback");
}

/** Setup: A JSON argument and result both contain an array of channel objects.
 *  Scenario: Corrupt a later channel in either direction and inspect the generated docs.
 *  Expected: Validation descends into every element and diagnostics identify the concrete index.
 */
void ValidatedJSONTests::testStructuredCalls()
{
	beginTest("Structured arguments, returns and indexed diagnostics");
	auto addChannels = [](ValidatedJSON parent)
	{
		auto channels = parent.addProperty({ { k::id, "channels" }, { k::type, "Array[JSON]" } });
		auto item = channels.addProperty({ { k::id, "channel" }, { k::type, "JSON" } });
		item.addProperty({ { k::id, "index" }, { k::type, "int" } });
	};
	ValidatedJSON f({ { k::id, "process" }, { k::type, "function" } });
	addChannels(f.setReturnType({ { k::type, "JSON" } }));
	addChannels(f.addArgs({ { k::id, "input" }, { k::type, "JSON" } }));
	auto good = JSON::fromString(R"({"channels":[{"index":0},{"index":1}]})");
	auto bad = JSON::fromString(R"({"channels":[{"index":0},{"index":"one"}]})");
	int calls = 0;
	f.setCallback([&](const Args&) { return ++calls == 1 ? bad : good; });
	DynamicObject::Ptr api = new DynamicObject();
	expect(f.registerAsMethod(api.get()));
	auto docs = ValidatedJSON::createApiDocs("Api", api.get());
	expect(docs.contains("input.channels[].index") && docs.contains("result.channels[].index"));
	const int references = bad.getObject()->getReferenceCount();
	for (auto path : { "input.channels[1].index", "returnType.channels[1].index", "" })
	{
		try
		{
			auto* arg = String(path).startsWith("input") ? &bad : &good;
			auto result = api->invokeMethod("process", { var(api.get()), arg, 1 });
			expect(String(path).isEmpty() && result.getObject() == good.getObject());
		}
		catch (const String& error)
		{
			expect(String(path).isNotEmpty() && error.contains(path), error);
		}
		expectEquals(bad.getObject()->getReferenceCount(), references);
	}
	expectEquals(calls, 2);
	ValidatedJSON list({ { k::id, "items" }, { k::type, "Array[JSON]" } });
	list = good["channels"];
	expect(!list.wasOk(), "Element schema is required");
	addChannels(list.addProperty({ { k::id, "item" }, { k::type, "JSON" } }));
	list = Array<var>{ good };
	expectOK(list, "Nested JSON arrays");
	list = Array<var>{ bad };
	expect(list.getResult().getErrorMessage().contains("items[0].channels[1].index"));
	list.addProperty({ { k::id, "second" }, { k::type, "JSON" } });
	list = Array<var>{ good };
	expect(!list.wasOk(), "Multiple element schemas rejected");
	list.clearEvaluation();
	expect(!list.wasOk() && list.getVarValue().isVoid());

	/** Setup: Two wrappers share a schema root.
	 *  Scenario: Enter through the alias while the outer evaluation holds a value.
	 *  Expected: Reentry fails without clearing the value, and the next scope succeeds.
	 */
	beginTest("Scoped evaluation rejects reentry through shared metadata");
	ValidatedJSON value({ { k::id, "value" }, { k::type, "int" }, { k::defaultValue, 7 } });
	auto alias = value;
	{
		ValidatedJSON::ScopedEvaluator outer(value);
		value = var(42);
		try
		{
			ValidatedJSON::ScopedEvaluator inner(alias);
			expect(false, "Reentrant evaluation was accepted");
		}
		catch (const ValidatedJSON::Error& e)
		{
			expect(e.error == ValidatedJSON::Error::ErrorType::ReentrantEvaluation);
		}
		expect(value.wasOk() && (int)value == 42);
	}
	expect(!value.wasOk() && (int)value == 7);
	ValidatedJSON::ScopedEvaluator next(alias);
	alias = var(23);
	expect(alias.wasOk() && (int)alias == 23);
}

/** Setup: Register a native void method in JUCE Javascript and declare a Javascript listener.
 *  Scenario: Evaluate a correct call, an invalid call and a non-function listener.
 *  Expected: The engine reports validation failures and accepts actual Javascript functions.
 */
void ValidatedJSONTests::testJavascript()
{
	beginTest("Javascript registration and exception propagation");
	int calls = 0;
	JavascriptEngine js;
	DynamicObject::Ptr api = new DynamicObject();
	ValidatedJSON ping({ { k::id, "ping" }, { k::type, "function" } });
	ping.setReturnType({ { k::type, "void" } });
	ping.setCallback([&](const Args&) { ++calls; return var(); });
	expect(ping.registerAsMethod(api.get()));
	js.registerNativeObject("Api", api.get());
	auto result = js.execute("Api.ping(); var Listeners = { onFinish: function() {} };");
	expect(result.wasOk(), result.getErrorMessage());
	result = js.execute("Api.ping(1);");
	expect(result.failed() && result.getErrorMessage().contains("Too many arguments"));
	expectEquals(calls, 1);

	ValidatedJSON listeners({ { k::id, "Listeners" }, { k::type, "JSON" } });
	auto finish = listeners.addProperty({ { k::id, "onFinish" }, { k::type, "function" }, { k::optional, true } });
	finish.setReturnType({ { k::type, "void" } });
	result = listeners.evaluate(js.getRootObjectProperties());
	expect(result.wasOk(), result.getErrorMessage());
	listeners = JSON::fromString(R"({"onFinish":{}})");
	expect(!listeners.wasOk(), "Ordinary objects are not Javascript functions");
	listeners = var(new DynamicObject());
	expectOK(listeners, "Omitted listener is optional");
	finish = api->getProperty("ping");
	expectOK(finish, "Native method supplied as a callback");
}

void ValidatedJSONTests::testSimple()
{
	beginTest("testing naive values");

	ValidatedJSON intValue({
		{ k::id, "value" },
		{ k::optional, true },
		{ k::type, "int" },
		{ k::defaultValue, 12 }
		});

	intValue = var();
	expectEquals((int)intValue, 12, "default works");
	intValue = var(19);
	expectEquals((int)intValue, 19, "setting value works");
	intValue = var("funky");
	expectFail(intValue, "value: type mismatch. (Wrong type: String. Expected: int)", "type mismatch detected");

	ValidatedJSON numberValue({
		{ k::id, "number" },
		{ k::optional, true },
		{ k::type, "int|double" },
		{ k::defaultValue, "90.2" }
		});

	expectEquals((int)numberValue, 90, "int getter works");
	expectEquals((double)numberValue, 90.2, "double getter works");

	numberValue = var(12.4);
	expectOK(numberValue, "number assignment works");
	expectEquals((int)numberValue, 12, "int getter works");
	expectEquals((double)numberValue, 12.4, "double getter works");

	numberValue = var("funky");
	expectFail(numberValue, "number: type mismatch. (Wrong type: String. Expected: int|double)",
	           "type mismatch detected");
	expectEquals((int)numberValue, 90, "invalid assignment resets value to default");

	ValidatedJSON enumValue({
		{ k::id, "enum" },
		{ k::optional, true },
		{ k::type, "enum:Value1,Value2,OtherValue" },
		{ k::defaultValue, "Value2" }
		});

	enumValue = var("Value2");
	expectEquals<String>(enumValue.toString(), String("Value2"), "enum works");
	expectEquals((int)enumValue, 1, "enum as int works");
	enumValue = var("InvalidValue");
	expectFail(enumValue, "enum: invalid value. (Wrong value: InvalidValue. Available: Value1, Value2, OtherValue)",
	           "invalid enum value rejected");

	ValidatedJSON bufferValue({
		{ k::id, "buffer" },
		{ k::optional, true },
		{ k::type, "Signal" },
		{ k::defaultValue, var(new VariantBuffer(512)) }
		});

	expect(bufferValue.getBuffer() != nullptr, "buffer works");
	expectEquals(bufferValue.getBuffer()->size, 512, "buffer getter & size works");

	bufferValue = var(new VariantBuffer(90));
	expectOK(bufferValue, "buffer assignment works");
	expectEquals(bufferValue.getBuffer()->size, 90, "new buffer getter & size works");

	Array<var> validArray({ var(1.0), var(24.0), var(0.0) });
	Array<var> invalidArray({ var(1.0), var("wrong"), var(0.0) });

	bufferValue = var(validArray);
	expectOK(bufferValue, "Array assignment works");
	expectEquals(bufferValue.getBuffer()->size, 3, "array getter & size works");

	bufferValue = var(invalidArray);
	expectFail(bufferValue, "buffer[1]: type mismatch. (Wrong type: String. Expected: double)", "invalid array rejected");
}

void ValidatedJSONTests::testArray()
{
	beginTest("Testing Arrays");

	ValidatedJSON ar1({
		{ k::id, "ar1" },
		{ k::type, "Array[int]" },
		{ k::optional, true }
		});

	ar1 = Array<var>({ 1, 2, 3 });
	expectOK(ar1, "initialisation works");
	expectEquals((int)ar1[1], 2, "array access works");

	ar1 = Array<var>({ var(1), var("funky"), var(3) });
	expectFail(ar1, "ar1[1]: type mismatch. (Wrong type: String. Expected: int)", "mixed array rejected");

	ar1 = Array<var>();
	expectOK(ar1, "empty array ok");

	ar1 = var();
	expectOK(ar1, "undefined ok");

	ValidatedJSON nonOptional({
		{ k::id, "non_optional" },
		{ k::type, "Array[String]" },
		{ k::optional, false }
		});

	nonOptional = Array<var>({ "1", "2", "3" });
	expectOK(nonOptional, "assignment non-optional OK");

	nonOptional = Array<var>();
	expectFail(nonOptional, "non_optional: invalid value. (Array must not be empty)", "non-optional rejects empty list");

	nonOptional = var();
	expectFail(nonOptional, "non_optional: missing required property.", "non-optional rejects undefined");

	ValidatedJSON defaultArray({
		{ k::id, "defaultArray" },
		{ k::type, "Array[Signal]" },
		{ k::defaultValue, Array<var>({ var(new VariantBuffer(128)), var(new VariantBuffer(129)) }) },
		{ k::optional, true }
		});

	expectEquals(defaultArray[0].getBuffer()->size, 128, "first buffer works");
	expectEquals(defaultArray[1].getBuffer()->size, 129, "second buffer works");

	defaultArray = Array<var>({ var(new VariantBuffer(130)) });
	expectOK(defaultArray, "assignment works");
	expectEquals(defaultArray[0].getBuffer()->size, 130, "new buffer after assignment");
	expect(defaultArray[1].getBuffer() == nullptr, "no second buffer");
}

void ValidatedJSONTests::testNested()
{
	beginTest("Testing Nested");

	auto json1_ = ValidatedJSON::create({
		{ k::id, "json1" },
		{ k::type, "JSON" }
		});

	json1_->addProperty({
		{ k::id, "property1" },
		{ k::type, "int" },
		{ k::defaultValue, 12 },
		{ k::optional, true }
		});

	json1_->addProperty({
		{ k::id, "property2" },
		{ k::type, "enum:value1,value2,value3" },
		{ k::defaultValue, "value2" },
		{ k::optional, true }
		});

	ValidatedJSON json1(json1_);

	expectEquals((int)json1["property1"], 12, "default property lookup works");
	expectEquals((int)json1["property2"], 1, "enum property lookup works");
	expectEquals((int)json1["unknown"], 0, "invalid property defaults to zero");

	DynamicObject::Ptr validValues = new DynamicObject();
	validValues->setProperty("property1", 90);
	validValues->setProperty("property2", "value3");

	json1 = var(validValues.get());

	expectOK(json1, "valid JSON assignment works");
	expectEquals((int)json1["property1"], 90, "property1 after assignment");
	expectEquals((int)json1["property2"], 2, "property2 after assignment");

	DynamicObject::Ptr invalidValues = new DynamicObject();
	invalidValues->setProperty("property1", 90);
	invalidValues->setProperty("unknown", 9124);

	json1 = var(invalidValues.get());
	expectFail(json1, "json1.unknown: unregistered property.", "reject unknown property");
	expectEquals((int)json1["unknown"], 0, "unregistered property is ignored");

	DynamicObject::Ptr incompleteValues = new DynamicObject();
	incompleteValues->setProperty("property2", "value2");
	json1 = var(incompleteValues.get());
	expectOK(json1, "assign incomplete value set");

	expectEquals((int)json1["property1"], 12, "first property falls back to default");
	expectEquals((int)json1["property2"], 1, "second property correctly assigned");

	auto json2_ = ValidatedJSON::create({
		{ k::id, "json2" },
		{ k::type, "JSON" }
		});

	json2_->addProperty({
		{ k::id, "optional_prop" },
		{ k::type, "String" },
		{ k::defaultValue, "hello" },
		{ k::optional, true }
		});

	json2_->addProperty({
		{ k::id, "required_prop" },
		{ k::type, "double" },
		{ k::optional, false }
		});

	ValidatedJSON json2(json2_);

	DynamicObject::Ptr completeValues2 = new DynamicObject();
	completeValues2->setProperty("optional_prop", "world");
	completeValues2->setProperty("required_prop", 13.0);

	json2 = var(completeValues2.get());
	expectOK(json2, "assign complete values 2");
	expectEquals(json2["optional_prop"].toString(), String("world"), "first property 2 works");
	expectEquals((double)json2["required_prop"], 13.0, "first property 2 works");

	DynamicObject::Ptr incompleteValues2 = new DynamicObject();
	incompleteValues2->setProperty("optional_prop", "doesn't matter");
	json2 = var(incompleteValues2.get());
	expectFail(json2, "json2.required_prop: missing required property.", "non-optional property throws error");
}

void ValidatedJSONTests::testNestedNested()
{
	beginTest("Testing nested nested objects");

	auto parent_ = ValidatedJSON::create({
		{ k::id, "parent" },
		{ k::type, "JSON" }
		});
	{
		auto child1 = parent_->addProperty({
			{ k::id, "child1" },
			{ k::type, "JSON" },
			{ k::optional, true }
			});
		{
			child1->addProperty({
				{ k::id, "c1p1" },
				{ k::type, "int" },
				{ k::defaultValue, 12 },
				{ k::optional, true }
				});

			child1->addProperty({
				{ k::id, "c1p2" },
				{ k::type, "double" },
				{ k::defaultValue, 0.25 },
				{ k::optional, true }
				});
		}
	}
	{
		auto child2 = parent_->addProperty({
			{ k::id, "child2" },
			{ k::type, "JSON" },
			{ k::optional, false }
			});
		{
			child2->addProperty({
				{ k::id, "c2p1_req" },
				{ k::type, "String" },
				{ k::optional, false }
				});

			child2->addProperty({
				{ k::id, "c2p2" },
				{ k::type, "Array[int]" },
				{ k::defaultValue, Array<var>({ 1, 2, 3 }) },
				{ k::optional, true }
				});
		}
	}

	ValidatedJSON parent(parent_);

	expectEquals((double)parent["child1"]["c1p2"], 0.25, "nested property access works");
	expectEquals((int)parent["child2"]["c2p2"][2], 3, "default nested property Array access works");

	parent = JSON::fromString(R"({
			"child1": { "c1p1": 15, "c1p2": 0.5 },
			"child2": { "c2p1_req": "hello", "c2p2": [4, 5, 6]}
		})");

	expectOK(parent, "valid nested parsing failed");
	expectEquals((int)parent["child1"]["c1p1"], 15, "nested property access works");
	expectEquals((int)parent["child2"]["c2p2"][2], 6, "nested property Array access works");

	parent = JSON::fromString(R"({
			"child1": { "c1p1": 15, "c1p2": 0.5 },
			"child2": { "c2p2": [4, 5, 6]}
		})");

	expectFail(parent, "parent.child2.c2p1_req: missing required property.", "nested missing property throws");

}

static ValidatedJSONTests validatedJSONTest;
#endif

} // hise


