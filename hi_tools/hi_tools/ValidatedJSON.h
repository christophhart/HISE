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

/** A helper class to validate a JSON object against a predefined scheme.

You define a scheme with nested ids, expected types and default values, then assign a juce::var
that is validated against the scheme. If validation succeeds, you can use the overloaded []-operators or native type overloads
(or special methods toString(), / getBuffer() for String & Buffer objects) to get the actual values. Supports:

- data types: int, double, enum, String, Array, Signal, JSON, function, void (return only)
- optional fields
- default values

Array[JSON] requires one JSON child describing every element. Signal accepts a VariantBuffer or a numeric array.
A function's first child describes the return value. Subsequent children are positional arguments, with optional
arguments last. Register native implementations with setCallback() and registerAsMethod(). Functions supplied by
Javascript need no native implementation. Use wasOk() to check validation, not a cast to the stored value.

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

For JSON-only contracts use Schema::importSchema or Schema::fromMetadata. These create independent
strict validators. Defaults are annotations, not replacements for missing keys. See ValidatedSchema.h.

*/
struct ValidatedJSON
{
	struct Error
	{
		enum class ErrorType
		{
			OK = 0,
			InvalidFunctionAssignment,
			Uninitialised,
			MissingProperty,
			MissingFunctionArgs,
			UnregisteredProperty,
			InvalidValue,
			TypeMismatch,
			FunctionArgsValidation,
			ReentrantEvaluation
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
			optional,
			badExample,
			backend,
			availability,
			minimum, maximum, minItems, maxItems, additionalProperties
		};

		enum class DataType
		{
			Unknown,
			Void,
			Integer,
			Double,
			String,
			Enum,
			Array,
			Signal,
			Nested,
			Function,
			Warning,
			Hint,
			Boolean
		};

		struct FormattingOptions
		{
			bool isRoot() const { return intendLevel == 0; }

			FormattingOptions nested() const;
			FormattingOptions withElementType(const std::vector<DataType>& et);

			int intendLevel = 0;
			bool printComments = true;
			bool jsFunctionSyntax = true;
			String className;
			std::vector<DataType> elementTypes = { DataType::Nested };
		};

		using InitList = std::initializer_list<std::pair<Key, var>>;

		MetadataItem(InitList&& initValues);

		void parse(const std::pair<Key, var>& keyvalue);
		static String getTypeString(const std::vector<DataType>& typeList);
		void parseType(String typeValue, bool parseElementType);

		Error evaluate(const var& value);
		void clearEvaluation();
		NamedValueSet& getProperties() const;
		Array<var>& getArray() const;
		static Error checkIfType(const String& parent, const std::vector<DataType>& expected, DataType valueType);
		Error evaluateType(const var& value, const std::vector<DataType>& expected) const;

		/** Both insertion methods return nullptr without modifying either list on a type mismatch. */
		MetadataItem* addProperty(InitList&& d);
		MetadataItem* addAdmonition(InitList&& d);
		String toHelpString(FormattingOptions o);

		static bool matchesTypeList(const std::vector<DataType>& list, DataType t);
		bool matchesType(DataType t) const;
		bool matchesElementType(DataType t) const;

		String getQuotedId() const { return id.toString().quoted('`'); }

		Identifier id;
		var defaultValue;
		var minimum, maximum, minItems, maxItems, additionalProperties;
		bool nativeReturn = false;
		bool hasDefault = false;
		bool strict = false;

		String description;
		String example, badExample, backend, availability;
		std::vector<DataType> allowedTypes;
		String typeString;
		std::vector<DataType> allowedElementTypes;
		String elementTypeString;
		StringArray options;
		bool optional = false;
		List children;
		/** Ordered documentation only. IDs are optional display titles, not property keys. */
		List admonitions;
		var evaluatedValue;
		bool evaluationActive = false;
	};

	/** Optional documentation exporter. Include ValidatedOpenAPI.h only in consumers. */
	struct OpenAPI;
	struct Schema;
	static MetadataItem::Ptr create(MetadataItem::InitList&& initValues);

	ValidatedJSON(MetadataItem::Ptr data_);
	ValidatedJSON(MetadataItem::InitList&& initValues);
	ValidatedJSON& operator=(const var& value);

	/** Use this to register the metadata scheme as callback. */
	bool registerAsMethod(DynamicObject* obj)
	{
		if (obj != nullptr && isValidFunction() && data->defaultValue.getNativeFunction())
		{
			obj->setMethod(data->id, CallWrapper(data));
			return true;
		}

		return false;
	}

	/** Registers all methods of a native API namespace, using the same signatures for help and execution. */
	DynamicObject::Ptr createNativeObject() const;
	static String createApiDocs(const Identifier& classId, DynamicObject* obj);

	Result evaluate(const NamedValueSet& rootObject);

	/** Projects a named JSON object or Array[JSON] into a new tree, replacing target only on success.
	    Scalars and primitive arrays are properties. Objects and record arrays are named children;
	    each record uses its element schema ID. Mixed storage shapes are unsupported.
	    Both conversions use ScopedEvaluator and require exclusive use of the schema during the call.
	*/
	Result writeValueTree(ValueTree& target, const var& inputData);

	/** Reconstructs and validates the actual fields, without filling absent defaults. Use binary
	    ValueTree serialization to preserve property types. On failure target remains unchanged.
	*/
	Result readValueTree(var& target, const ValueTree& inputData);

	/** Clears evaluated values on scope exit. Throws Error on same-thread reentry through
	    the same metadata root, including aliases. Does not provide thread synchronisation.
	    The referenced wrapper must stay alive and bound to that root for the entire scope.
	*/
	struct ScopedEvaluator
	{
		explicit ScopedEvaluator(ValidatedJSON& schema);
		~ScopedEvaluator();

	private:
		ValidatedJSON& schema;
		JUCE_DECLARE_NON_COPYABLE(ScopedEvaluator);
	};

	/** Releases values retained during evaluation without changing defaults or native callbacks. */
	void clearEvaluation();

	bool wasOk() const { return r.wasOk() && data != nullptr; }

	Identifier getRootId() const;
	Result getResult() const;
	const Error& getError() const { return r; }
	String toHelpString(bool printComments = true) const;

	int size() const;
	var::NativeFunction getNativeFunction() const;
	String toString() const;
	VariantBuffer::Ptr getBuffer() const;

	/** Returns the stored value without implicit conversion, or void for an unknown property. */
	const var& getVarValue() const
	{
		static const var missing;
		if (data == nullptr)
			return missing;
		return evaluated ? data->evaluatedValue : data->defaultValue;
	}

	template <typename T> explicit operator T() const
	{
		if (data == nullptr)
			return T();

		const auto& v = getVarValue();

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
		if (data == nullptr)
			return *this;

		jassert(data->matchesType(MetadataItem::DataType::Nested));

		for (auto& c : data->children)
		{
			if (c->id == id)
			{
				ValidatedJSON cv(c);

				if (evaluated)
				{
					if (data->strict && !data->evaluatedValue.hasProperty(id))
						return ValidatedJSON(nullptr);
					cv = data->evaluatedValue[id];
				}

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

		const auto& v = getVarValue();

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
	MetadataItem* addAdmonition(MetadataItem::InitList&& initList);

	/** Defines the first child of a function. Use type "void" for no result. */
	ValidatedJSON setReturnType(MetadataItem::InitList&& initList);

	/** Appends one positional argument after the return type. */
	ValidatedJSON addArgs(MetadataItem::InitList&& initList);

	/** Binds a native implementation without changing the function signature. */
	void setCallback(const var::NativeFunction& f)
	{
		jassert(data->matchesType(MetadataItem::DataType::Function));
		data->defaultValue = f;
	}

private:
	struct TreeProjection;
	String getSignature() const;
	bool isValidFunction() const;

	struct CallWrapper
	{
		CallWrapper(MetadataItem::Ptr data_) :
			data(data_)
		{};

		var operator()(const var::NativeFunctionArgs& args);

		MetadataItem::Ptr data;
	};

	var callWithValidation(const var::NativeFunctionArgs& args);

	bool evaluated = false;
	Error r;
	MetadataItem::Ptr data;
};
} // namespace hise
