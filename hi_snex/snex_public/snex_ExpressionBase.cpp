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
using namespace juce;
using namespace hise;

double ExpressionBase::getValue(double input) const
{
	jassert(getFloatType() == Types::ID::Double);

	if (isValid())
		return getValueUnchecked(input);
	else
		return input;
}

String ExpressionBase::wrapInFunctionCall(const String& expressionCode, Types::ID valueType)
{
	String code;

	if (valueType == Types::ID::Float)
		code << "float get(float input, float value){ return " << expressionCode << ";}";
	else
		code << "double get(double input){ return " << expressionCode << ";}";

	if (valueType == Types::ID::Float)
	{
		code << "\nvoid process(dyn<float>& data, float value)";
		code << "{ for (auto& input : data) { input = " << expressionCode << "; } }";
	}

	return code;
}

void ExpressionBase::process(dyn<float>& data, float value) const
{
	if (isValid() && getFloatType() == Types::ID::Float)
	{
		processUnchecked(data, value);
	}
}

float ExpressionBase::getFloatValueWithInput(float input, float value) const
{
	jassert(getFloatType() == Types::ID::Float);

	if (isValid())
		return getFloatValueWithInputUnchecked(input, value);
	else
		return input;
}


}