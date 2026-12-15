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

	for (int i = path.size() - 1; i >= 0; i--)
		msg << path[i];

	msg << ": ";

	switch (error)
	{
	case ErrorType::Uninitialised:		  msg << "uninitialised."; break;
	case ErrorType::MissingProperty:	  msg << "missing required property."; break;
	case ErrorType::UnregisteredProperty: msg << "unregistered property."; break;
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
	case Key::defaultValue:
		defaultValue = keyvalue.second;
		if (matchesType(DataType::Enum))
		{
			jassert(options.contains(defaultValue.toString()));
		}
		break;
	case Key::type:
		parseType(keyvalue.second, false);
		break;
	case Key::example:
		example = keyvalue.second.toString();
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
		case DataType::Integer:	s << "int"; break;
		case DataType::Double:	s << "double"; break;
		case DataType::String:	s << "String"; break;
		case DataType::Enum:	s << "enum"; break;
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

	auto matchIf = [&](const char* token) -> bool
		{
			if (typeValue.startsWith(token))
			{
				typeValue = typeValue.substring(String(token).length());
				return true;
			}

			return false;
		};

	auto& target = parseElementType ? allowedElementTypes : allowedTypes;

	while (typeValue.isNotEmpty())
	{
		if (matchIf("int"))    target.push_back(DataType::Integer);
		if (matchIf("double")) target.push_back(DataType::Double);
		if (matchIf("String")) target.push_back(DataType::String);
		if (matchIf("Signal")) target.push_back(DataType::Signal);
		if (matchIf("JSON"))   target.push_back(DataType::Nested);

		if (matchIf("enum:"))
		{
			target.push_back(DataType::Enum);
			options = StringArray::fromTokens(typeValue, ",", "");
		}

		if (matchIf("Array"))
		{
			target.push_back(DataType::Array);
			auto elementValue = typeValue.fromFirstOccurrenceOf("[", false, false).upToLastOccurrenceOf("]", false, false);
			parseType(elementValue, true);
		}

		if (!matchIf("|"))
			break;
	}
}

ValidatedJSON::Error ValidatedJSON::MetadataItem::evaluate(const var& value)
{
	if (value.isUndefined() || value.isVoid())
	{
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

	if (matchesType(DataType::Nested))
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
			if (evaluatedValue.size() == 0 && !optional)
				return Error().withErrorType(Error::ErrorType::InvalidValue)
				.withParent(id.toString())
				.withErrorMessage("Array must not be empty");

			int idx = 0;

			for (const auto& element : *evaluatedValue.getArray())
			{
				auto ok = evaluateType(element, allowedElementTypes);

				if (!ok.wasOk())
				{
					ok.path.insert(ok.path.begin(), "[" + String(idx) + "]");
					return ok;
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

	if (value.getDynamicObject() != nullptr)
		return checkIfType(id.toString(), expected, DataType::Nested);

	if (value.isArray())
	{
		if (matchesTypeList(expected, DataType::Array))
			return Error::ok();
		if (matchesTypeList(expected, DataType::Signal))
		{
			int idx = 0;

			for (const auto& v : *value.getArray())
			{
				auto ok = evaluateType(v, { DataType::Double });

				if (!ok.wasOk())
				{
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

	if (value.isBuffer())
		return checkIfType(id.toString(), expected, DataType::Signal);
	if (value.isDouble())
		return checkIfType(id.toString(), expected, DataType::Double);
	if (value.isBool() || value.isInt() || value.isInt64())
		return checkIfType(id.toString(), expected, DataType::Integer);

	return checkIfType(id.toString(), expected, DataType::Unknown);
}

ValidatedJSON::MetadataItem* ValidatedJSON::MetadataItem::addProperty(InitList&& d)
{
	jassert(matchesType(DataType::Nested) || matchesElementType(DataType::Nested));
	children.add(new MetadataItem(std::move(d)));
	return children.getLast();
}

String ValidatedJSON::MetadataItem::toHelpString(FormattingOptions o)
{
	String s;
	String nl = "\n";

	for (int i = 0; i < o.intendLevel; i++)
		nl << " ";

	s << nl;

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

		int idx = 0;

		for (auto c : children)
		{
			s << c->toHelpString(o.nested().withElementType(allowedElementTypes));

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
	evaluated = true;
	return *this;
}

Result ValidatedJSON::evaluate(const NamedValueSet& rootObject)
{
	auto v = rootObject[data->id];
	r = data->evaluate(v);
	evaluated = true;
	return getResult();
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
	const auto& v = evaluated ? data->evaluatedValue : data->defaultValue;
	return v.size();
}

String ValidatedJSON::toHelpString() const
{
	MetadataItem::FormattingOptions o;
	o.printComments = true;
	return data->toHelpString(o);
}

var::NativeFunction ValidatedJSON::getNativeFunction() const
{
	const auto& v = evaluated ? data->evaluatedValue : data->defaultValue;
	return v.getNativeFunction();
}

String ValidatedJSON::toString() const
{
	const auto& v = evaluated ? data->evaluatedValue : data->defaultValue;
	return v.toString();
}

VariantBuffer::Ptr ValidatedJSON::getBuffer() const
{
	if (data == nullptr)
		return nullptr;

	const auto& v = evaluated ? data->evaluatedValue : data->defaultValue;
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

#if HI_RUN_UNIT_TESTS
struct ValidatedJSONTests : public juce::UnitTest
{
	using k = ValidatedJSON::MetadataItem::Key;
	using t = ValidatedJSON::MetadataItem::DataType;

	ValidatedJSONTests() :
		UnitTest("JSON Validator tests")
	{};

	void testSimple()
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
		expectFail(numberValue, "number: type mismatch. (Wrong type: String. Expected: int|double)", "type mismatch detected");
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
		expectFail(enumValue, "enum: invalid value. (Wrong value: InvalidValue. Available: Value1, Value2, OtherValue)", "invalid enum value rejected");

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

	void testArray()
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

	void testNested()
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

	void testNestedNested()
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

	void runTest() override
	{
		testSimple();
		testArray();
		testNested();
		testNestedNested();

	}

private:


	void expectOK(const ValidatedJSON& value, const String& errorMessage)
	{
		expectEquals(value.getResult().getErrorMessage(), String(), errorMessage);
	}

	void expectFail(const ValidatedJSON& value, const String& expectedError, const String& errorMessage)
	{
		expectEquals(value.getResult().getErrorMessage(), expectedError, errorMessage);
	}
};

static ValidatedJSONTests validatedJSONTest;

#endif

} // hise


