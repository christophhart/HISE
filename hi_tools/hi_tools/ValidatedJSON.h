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

#pragma once

namespace hise
{
using namespace juce;

/** A heenumlper class to validate a JSON object against a predefined scheme.

You define a scheme with nested ids, expected types and default values, then assign a juce::var
that is validated against the scheme. If validation succeeds, you can use the overloaded []-operators or native type overloads
(or special methods toString(), / getBuffer() for String & Buffer objects) to get the actual values. Supports:

- data types: int, double, enum, String, Array, Signal, JSON
- optional fields
- default values

Arrays require that their elements follow a fixed scheme so mixed-type child elements is not supported.

Usage:

```
// 0. Typedef for lean code
using k = ValidatedJSON::MetadataItem::Key;

// 1. Create a metadata scheme:
ValidatedJSON scheme({{ k::id, "someId" }, { k::type, "int" }});

// 2. Assign values

scheme = var(4);
jassert(scheme.getResult().wasOk());
scheme = var("nope");
jassert(scheme.getResult().failed());
scheme = var(5);

// 3. Query the object like a var

// native type casts
DBG((int)scheme); // 5

// []-operator overloads for property & array lookup
DBG(complexScheme["nestedProperty"][0].getBuffer()->size);
```

// TODO: more tests: real metadata types, description
// TODO: add ValidatedJSON::fromOpenAPI(const var& openAPIJSON)

*/
struct ValidatedJSON
{
	struct Error
	{
		enum class ErrorType
		{
			OK = 0,
			Uninitialised,
			MissingProperty,
			UnregisteredProperty,
			InvalidValue,
			TypeMismatch
		};

		static Error ok();
		bool wasOk() const;

		Error withErrorType(ErrorType t) const;
		Error withErrorMessage(const String& message) const;
		Error withParent(const String& expression) const;
		String getErrorMessage() const;

		std::vector<String> path;
		ErrorType error = ErrorType::Uninitialised;
		String errorMessage;
	};

	struct MetadataItem : public ReferenceCountedObject
	{
		using Ptr = ReferenceCountedObjectPtr<MetadataItem>;
		using List = ReferenceCountedArray<MetadataItem>;

		enum class Key
		{
			id,
			defaultValue,
			type,
			description,
			example,
			optional
		};

		enum class DataType
		{
			Unknown,
			Integer,
			Double,
			String,
			Enum,
			Array,
			Signal,
			Nested
		};

		struct FormattingOptions
		{
			bool isRoot() const { return intendLevel == 0; }

			FormattingOptions nested() const;
			FormattingOptions withElementType(const std::vector<DataType>& et);

			int intendLevel = 0;
			bool printComments = true;
			std::vector<DataType> elementTypes = { DataType::Nested };
		};

		using InitList = std::initializer_list<std::pair<Key, var>>;

		MetadataItem(InitList&& initValues);

		void parse(const std::pair<Key, var>& keyvalue);
		static String getTypeString(const std::vector<DataType>& typeList);
		void parseType(String typeValue, bool parseElementType);

		Error evaluate(const var& value);
		NamedValueSet& getProperties() const;
		Array<var>& getArray() const;
		static Error checkIfType(const String& parent, const std::vector<DataType>& expected, DataType valueType);
		Error evaluateType(const var& value, const std::vector<DataType>& expected) const;

		MetadataItem* addProperty(InitList&& d);
		String toHelpString(FormattingOptions o);

		static bool matchesTypeList(const std::vector<DataType>& list, DataType t);
		bool matchesType(DataType t) const;
		bool matchesElementType(DataType t) const;

		Identifier id;
		var defaultValue;

		String description;
		String example;
		std::vector<DataType> allowedTypes;
		String typeString;
		std::vector<DataType> allowedElementTypes;
		String elementTypeString;
		StringArray options;
		bool optional;
		List children;
		var evaluatedValue;
	};

	static MetadataItem::Ptr create(MetadataItem::InitList&& initValues);

	ValidatedJSON(MetadataItem::Ptr data_);
	ValidatedJSON(MetadataItem::InitList&& initValues);
	ValidatedJSON& operator=(const var& value);

	Result evaluate(const NamedValueSet& rootObject);

	operator bool() const { return r.wasOk() && data != nullptr; }

	Identifier getRootId() const;
	Result getResult() const;
	String toHelpString() const;

	int size() const;
	var::NativeFunction getNativeFunction() const;
	String toString() const;
	VariantBuffer::Ptr getBuffer() const;

	template <typename T> explicit operator T() const
	{
		if (data == nullptr)
			return T();

		const auto& v = evaluated ? data->evaluatedValue : data->defaultValue;

		if constexpr (std::is_same<T, var>())
			return v;
		else
		{
			if (std::is_same<int, T>() && data->matchesType(MetadataItem::DataType::Enum))
				return (T)data->options.indexOf((v.toString()));
			else
				return (T)(v);
		}
	}

	ValidatedJSON operator[](const char* id) const
	{
		return (*this)[Identifier(id)];
	}

	ValidatedJSON operator[](const Identifier& id) const
	{
		jassert(data->matchesType(MetadataItem::DataType::Nested));

		for (auto& c : data->children)
		{
			if (c->id == id)
			{
				ValidatedJSON cv(c);

				if (evaluated)
					cv = data->evaluatedValue[id];

				return cv;
			}
		}

		return ValidatedJSON(nullptr);
	}

	ValidatedJSON operator[](int index) const
	{
		if (data == nullptr)
			return *this;

		jassert(evaluated || data->defaultValue.isArray());
		jassert(data->matchesType(MetadataItem::DataType::Array));

		const auto& v = evaluated ? data->evaluatedValue : data->defaultValue;

		if (isPositiveAndBelow(index, v.size()))
		{
			if (data->children.size() == 1)
			{
				ValidatedJSON cv(data->children[0]);
				cv = v[index];
				return cv;
			}
			else
			{
				using k = MetadataItem::Key;

				MetadataItem::Ptr newPtr = new MetadataItem({
					{ k::id, var(data->id.toString() + "[" + String(index) + "]") },
					{ k::type, data->elementTypeString }
					});

				ValidatedJSON cv(newPtr);
				cv = v[index];
				return cv;
			}
		}

		return ValidatedJSON(nullptr);
	}

	ValidatedJSON addProperty(MetadataItem::InitList&& initList);

private:

	bool evaluated = false;
	Error r;
	MetadataItem::Ptr data;
};


}