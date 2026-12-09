/* ===========================================================================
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

namespace snex {
namespace interpreter {

struct DefinitionBase;
struct StatementWithBlockExecutor;

struct Statement : public ReferenceCountedObject
{
	enum class WantsNode { No, Yes };

	using Ptr = ReferenceCountedObjectPtr<Statement>;
	using List = ReferenceCountedArray<Statement>;
	using WeakPtr = WeakReference<Statement>;

	enum ResultCode { ok = 0, returnWasHit, breakWasHit, continueWasHit };

	struct Factory
	{
		using CreateFunction = std::function<Ptr(Factory& f, const ValueTree& v)>;

		Factory();;

		template <typename T> void registerType()
		{
			auto id = T::getStatementType();
			createFunctions[id] = T::create;
		}

		struct TypedFunctionFactory;

		SharedResourcePointer<TypedFunctionFactory> functionFactory;

		UriLocationBuilder::Ptr locationBuilder;
		Statement::Ptr create(const ValueTree& v);
		std::map<Identifier, CreateFunction> createFunctions;
		ReferenceCountedArray<jit::ComplexType> typeLibrary;
	};

	struct Helpers;
	struct BlockExecutor;
	struct OpFunctions;

	Statement(Factory& f, const ValueTree& astNode_) :
	  astNode(astNode_),
	  locationBuilder(f.locationBuilder)
	{
		for (const auto& c : astNode_)
		{
			if (auto n = f.create(c))
			{
				childStatements.add(n);
				n->parent = this;
			}
		}
	};

	virtual ~Statement() = default;
	virtual ResultCode perform(Scope* s, VariableStorage* returnValue) { return ResultCode::ok; };

	virtual void annotateUriLocationTree(UriLocationTree& t) {};

	virtual WantsNode shouldCreateNode() const = 0;

	/** Override this and fetch the data pointers after the scope has finalised its memory layout. */
	virtual void resolveDataPointers(Scope* scopeToUse) {};

	void resolveDataPointersRecursive(Scope* s);

	template <typename T> const T* getTyped() const
	{
		static_assert(std::is_base_of<interpreter::Statement, T>() ||
			std::is_same<interpreter::DefinitionBase, T>() ||
			std::is_same<interpreter::StatementWithBlockExecutor, T>() ||
			std::is_same<interpreter::Statement, T>(), "not a base of interpreter::Statement");

		return dynamic_cast<const T*>(this);
	}

	template <typename T> T* getTyped() 
	{ 
		static_assert(std::is_base_of<interpreter::Statement, T>() ||
					  std::is_same<interpreter::DefinitionBase, T>() ||
					  std::is_same<interpreter::StatementWithBlockExecutor, T>() ||
					  std::is_same<interpreter::Statement, T>(), "not a base of interpreter::Statement");

		return dynamic_cast<T*>(this); 
	}

	template <typename StatementType=Statement> bool callRecursive(const std::function<bool(StatementType*)>& f)
	{
		if (auto typed = getTyped<StatementType>())
		{
			if (f(typed))
				return true;
		}

		for (auto c : childStatements)
		{
			if (c->callRecursive<StatementType>(f))
				return true;
		}

		return false;
	};

	VariableStorage throwRuntimeError(const String& errorMessage);

	ValueTree astNode;

	WeakPtr parent;
	List childStatements;
	UriLocationBuilder::Ptr locationBuilder;

	JUCE_DECLARE_WEAK_REFERENCEABLE(Statement);
};

struct Expression : public Statement
{
	using ExprPtr = ReferenceCountedObjectPtr<Expression>;
	using ExprList = ReferenceCountedArray<Expression>;

	Expression(Factory& f, const ValueTree& astNode) :
		Statement(f, astNode)
	{};

	virtual jit::TypeInfo getTypeInfo() const = 0;
	virtual VariableStorage getResult(Scope* s) = 0;
	virtual Scope::LValue& getLValue(Scope* s) 
	{ 
		throwRuntimeError("Expression is not a lvalue");
		static Scope::LValue empty;
		return empty;
	}

	ResultCode perform(Scope* s, VariableStorage* returnValue) override
	{
		getResult(s);
		return ResultCode::ok;
	}

	

	VariableStorage getValueResult(Scope* s, Scope::ReadFunction readFunction)
	{
		if (readFunction != nullptr)
		{
			auto location = getLValue(s);
			return readFunction(location);
		}
		else
			return getResult(s);
	}

	virtual void assign(Scope* s, const VariableStorage& v) {}
};

struct StatementWithBlockExecutor
{
	/** Walk up the parent tree, locate the next StatementWithBlockExecutor, then get the location for this node. */
	static UriLocation getLocation(Statement& childStatement);

	virtual ~StatementWithBlockExecutor() {};
	virtual Statement::BlockExecutor* getBlockExecutor() = 0;
};

/** A interface class for statements / expressions that register data in a scope. */
struct DefinitionBase
{
	virtual ~DefinitionBase() {};

	/** Override this and call Scope::addSymbol to allocate the data where needed. 
		
		Note: call setAllocated() at the function top when ready so that it doesn't reallocate children

		Statements that create their own scope will call allocateInScope on their child statements
		then finalise the scope
	*/
	virtual Result allocateInScope(Scope* scopeToUse) = 0;

	static Scope::Ptr findNextParentScope(Statement& statement);

	static Result allocateChildStatements(Statement* thisAsStatement, Scope* scopeToUse);

	/** Override this if the definition creates a scope. */
	virtual Scope::Ptr createScope(Scope* scopeToUse) { return nullptr; }

	void setAllocated()
	{
		jassert(!allocated);
		allocated = true;
	}

	Scope::Ptr statementScope;

private:

	bool allocated = false;
};

} // namespace interpreter
} // namespace snex
