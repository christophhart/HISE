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

namespace snex {
namespace jit {
using namespace juce;


struct SyntaxTreeInlineData;

struct InlineData
{
	virtual ~InlineData() {};

	virtual bool isHighlevel() const = 0;

	SyntaxTreeInlineData* toSyntaxTreeData() const;

	Array<TemplateParameter> templateParameters;
};


struct Inliner : public ReferenceCountedObject
{
	using Ptr = ReferenceCountedObjectPtr<Inliner>;
	using List = ReferenceCountedArray<Inliner>;
	using Func = std::function<Result(InlineData* d)>;

	enum InlineType { HighLevel, Native };

	// Native operations are lowered by MIR, not by a frontend callback.
	static Inliner* createNativeInliner() { return new Inliner(Func{}); }

	static Inliner* createFromType(const NamespacedIdentifier&, InlineType type, const Func& f)
	{
		return type == Native ? createNativeInliner() : new Inliner(f);
	}

	static Inliner* createHighLevelInliner(const NamespacedIdentifier&, const Func& f)
	{
		return new Inliner(f);
	}

	explicit Inliner(const Func& f) : highLevelFunc(f) {}
	bool hasHighLevelInliner() const { return (bool)highLevelFunc; }

	Result process(InlineData* d) const;

	const Func highLevelFunc;

	// Receiver-independent queries can also fold before the normal type-checking pass.
	static Inliner* createConstantInt(int value);
	VariableStorage constantResult;

	// Optional: returns a list of all inliners that need to be compiled before this function
	Func precodeGenFunc;
	// Optional: returns a TypeInfo
	Func returnTypeFunction;
};





}
}
