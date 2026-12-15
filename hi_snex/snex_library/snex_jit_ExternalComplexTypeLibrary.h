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
namespace Types {
using namespace juce;




template <typename T> struct RampWrapper
{
	using Type = pimpl::_ramp<T>;

	RampWrapper() {};

	using Wrapper = snex::NativeRampWrappers<T>;


	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};


template struct RampWrapper<float>;
template struct RampWrapper<double>;

struct EventWrapper
{
	using Wrapper = scriptnode::NativeHiseEventWrappers;

	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

struct FFTInfoJIT
{
	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

struct PrepareSpecsJIT : public PrepareSpecs
{
	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

struct DataReadLockJIT : public scriptnode::NativeDataReadLock
{
	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

static_assert(sizeof(DataReadLockJIT) == sizeof(scriptnode::NativeDataReadLock),
	"The SNEX DataReadLock storage must match its native callbacks");

struct SampleDataJIT : public MonoSample
{
	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

struct ExternalDataJIT : public ExternalData
{
	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

struct ExternalFunctionJIT: public ExternalFunction
{
	using Wrapper = snex::NativeExternalFunctionWrappers;

    static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

struct ModValueJit : public ModValue
{
	using Wrapper = snex::NativeModValueWrappers;

	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};


struct OscProcessDataJit : public OscProcessData
{
	static ComplexType::Ptr createComplexType(Compiler& c, const Identifier& id);
};

struct DataLibraryBuilder: public LibraryBuilderBase
{
	DataLibraryBuilder(Compiler& c, int numChannels) :
		LibraryBuilderBase(c, numChannels)
	{};

	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("data"); }

	Result registerTypes() override;
	
};

struct InbuiltTypeLibraryBuilder : public LibraryBuilderBase
{
	InbuiltTypeLibraryBuilder(Compiler& c, int numChannels) :
		LibraryBuilderBase(c, numChannels)
	{

	}

	Identifier getFactoryId() const override { return Identifier(); }



	Result registerTypes() override;

private:

	void createExternalDataTemplates();

	void createProcessData();

	void createFrameProcessor();

	void registerBuiltInFunctions();

	void registerRangeFunctions();

	FunctionData* createRangeFunction(const Identifier& id, int numArgs, Inliner::InlineType type, const Inliner::Func& inliner);
	void addRangeFunction(FunctionClass* fc, const Identifier& id, const StringArray& parameters, const String& code);

};


}
}
