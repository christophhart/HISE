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
using namespace juce;
using namespace hise;

struct ExpressionBase : public ReferenceCountedObject
{
	/** This object is reference counted, so it's recommended
		to create it using this Ptr alias.
	*/
	using Ptr = ReferenceCountedObjectPtr<ExpressionBase>;

	ExpressionBase(const UriLocation& baseLocation_) :
		baseLocation(baseLocation_)
	{};

	virtual ~ExpressionBase() {};

	virtual double getValueUnchecked(double input) const = 0;
	virtual float getFloatValueWithInputUnchecked(float input, float value) const = 0;
	virtual void processUnchecked(dyn<float>& data, float value) const = 0;
	virtual bool isValid() const = 0;
	virtual Types::ID getFloatType() const = 0;

	void process(dyn<float>& data, float value) const;

	/** Evaluates the expression with a value input. */
	float getFloatValueWithInput(float input, float value) const;

	/** Evaluates the expression and returns the value.

		If the expression is invalid, it returns the input value.
	*/
	double getValue(double input) const;

	static String wrapInFunctionCall(const String& expressionCode, Types::ID valueType);

	const UriLocation baseLocation;
};

}