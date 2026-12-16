/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

// The lowerer and its portable transport share one node/property vocabulary.
// Membership is syntax only, never permission to execute an unvalidated tree.

#define SNEX_MIR_NODE_NAMES(X)                                                                                         \
	X(SyntaxTree)                                                                                                      \
	X(Function)                                                                                                        \
	X(ReturnStatement)                                                                                                 \
	X(BinaryOp)                                                                                                        \
	X(VariableReference)                                                                                               \
	X(Immediate)                                                                                                       \
	X(Cast)                                                                                                            \
	X(Assignment)                                                                                                      \
	X(Comparison)                                                                                                      \
	X(TernaryOp)                                                                                                       \
	X(IfStatement)                                                                                                     \
	X(LogicalNot)                                                                                                      \
	X(Negation)                                                                                                        \
	X(WhileLoop)                                                                                                       \
	X(Increment)                                                                                                       \
	X(StatementBlock)                                                                                                  \
	X(ComplexTypeDefinition)                                                                                           \
	X(Subscript)                                                                                                       \
	X(InternalProperty)                                                                                                \
	X(ControlFlowStatement)                                                                                            \
	X(Loop)                                                                                                            \
	X(FunctionCall)                                                                                                    \
	X(ClassStatement)                                                                                                  \
	X(Dot)                                                                                                             \
	X(ThisPointer)                                                                                                     \
	X(PointerAccess)                                                                                                   \
	X(TemplatedFunction)                                                                                               \
	X(TemplateDefinition)                                                                                              \
	X(Noop)                                                                                                            \
	X(AnonymousBlock)                                                                                                  \
	X(InlinedFunction)                                                                                                 \
	X(InlinedArgument)                                                                                                 \
	X(InlinedParameter)                                                                                                \
	X(MemoryReference)                                                                                                 \
	X(InlinedReturnValue)                                                                                              \
	X(VectorOp)                                                                                                        \
	X(IndexAccess)

#define SNEX_MIR_PROPERTY_NAMES(X)                                                                                     \
	X(AssignmentType)                                                                                                  \
	X(BaseOffset)                                                                                                      \
	X(BaseObjectType)                                                                                                  \
	X(CallType)                                                                                                        \
	X(command)                                                                                                         \
	X(ElementSize)                                                                                                     \
	X(ElementType)                                                                                                     \
	X(First)                                                                                                           \
	X(Ids)                                                                                                             \
	X(ID)                                                                                                              \
	X(InitValues)                                                                                                      \
	X(InitValuesB64)                                                                                                   \
	X(IsDec)                                                                                                           \
	X(IsPre)                                                                                                           \
	X(Iterator)                                                                                                        \
	X(LoopType)                                                                                                        \
	X(MemberInfo)                                                                                                      \
	X(Method)                                                                                                          \
	X(NumElements)                                                                                                     \
	X(NumBytes)                                                                                                        \
	X(ObjectType)                                                                                                      \
	X(Offset)                                                                                                          \
	X(Operand)                                                                                                         \
	X(OpType)                                                                                                          \
	X(ParentType)                                                                                                      \
	X(ParameterName)                                                                                                   \
	X(ReturnBlockSize)                                                                                                 \
	X(ReturnType)                                                                                                      \
	X(Scalar)                                                                                                          \
	X(ScopeId)                                                                                                         \
	X(Signature)                                                                                                       \
	X(Source)                                                                                                          \
	X(Symbol)                                                                                                          \
	X(Target)                                                                                                          \
	X(TargetType)                                                                                                      \
	X(Type)                                                                                                            \
	X(Value)                                                                                                           \
	X(Arg)                                                                                                             \
	X(MemberType)                                                                                                      \
	X(Write)                                                                                                           \
	X(RequestId)                                                                                                       \
	X(NumBytesToCopy)                                                                                                  \
	X(Line)                                                                                                            \
	X(charIndex)                                                                                                       \
	X(closeCharIndex)                                                                                                  \
	X(LoadIterator)                                                                                                    \
	X(PortableImmediateAudited)                                                                                        \
	X(PortableInitAudited)                                                                                             \
	X(PortableInitViolation)

namespace snex
{
namespace mir
{
using namespace juce;
using namespace hise;

/** Recognises the instruction and property names understood by SNEX's MIR code generator. */
struct MirVocabularyHelpers
{
	/** Returns true if name identifies a supported kind of syntax-tree instruction.
	    This only recognises the name; it does not check the instruction's children or types.
	*/
	static bool isNodeName(const String& name)
	{
#define SNEX_MIR_MATCH_NAME(X)                                                                                         \
	if (name == #X)                                                                                                    \
		return true;
		SNEX_MIR_NODE_NAMES(SNEX_MIR_MATCH_NAME)
#undef SNEX_MIR_MATCH_NAME
		return false;
	}

	/** Returns true if name is a recognised instruction-property name.
	    The property's value and whether it is appropriate for a particular instruction
	    must be checked separately.
	*/
	static bool isPropertyName(const String& name)
	{
#define SNEX_MIR_MATCH_NAME(X)                                                                                         \
	if (name == #X)                                                                                                    \
		return true;
		SNEX_MIR_PROPERTY_NAMES(SNEX_MIR_MATCH_NAME)
#undef SNEX_MIR_MATCH_NAME
		return false;
	}
};
} // namespace mir
} // namespace snex
