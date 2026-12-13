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
using namespace hise;
using namespace juce;
using namespace scriptnode;

struct CppExporterTest : public FilterableUnitTest
{
	using RuntimeCallable = SnexCallableObjectBase::RuntimeCallable;
	using CallableList = SnexCallableObjectBase::RuntimeCallableList;
	using BackendCollection = snex::MultiBackendFactory::Collection;

	CppExporterTest() :
		FilterableUnitTest("cpp_exporter", "snex_integration")
	{

	};

	void testURI();
	void testSimpleBackend();
	void testRootCallableParity();
	void testNonConstantError();
	void testMetaFactory();
	void testChannelConfig();
	void testCallbacks();
	void testProcessDataParity();
	void testArgumentSlots();

	void runTest() override
	{
		testURI();
		testSimpleBackend();
		testRootCallableParity();
		testNonConstantError();
		testMetaFactory();
		testChannelConfig();
		testCallbacks();
		testProcessDataParity();
		testArgumentSlots();
	}

private:

	struct SimpleLogger : public UriErrorLogger
	{
		void handleAsyncUpdate() override {};
		String getUriProcessorId() const override { return "unittest"; }
		std::pair<bool, String> getUriContent(const String& uri) const override { return { false, String() }; }
	} simpleLogger;

	RuntimeCallable makeCallable(const String& classDotMethod, const String& signature)
	{
		SnexCallableObjectBase::RuntimeCallable rb;
		auto sig = Callable::parseSignature(signature);
		rb.classId = classDotMethod.upToFirstOccurrenceOf(".", false, false);
		rb.methodName = classDotMethod.fromFirstOccurrenceOf(".", false, false);
		rb.callback.fillSignature(sig);

		rb.callback.callback = [](const var::NativeFunctionArgs& a) -> var
			{
				return var(0);
			};

		return rb;
	};

	void expectNoBackendError(const BackendCollection& c)
	{
		for (const auto& e : c.getBackendErrors())
			expectEquals(e.second.getErrorMessage(), String(), e.first.toString() + " backend compiled OK");
	};

	void expectBackendError(BackendCollection& f, const Identifier& id, const String& errorMessage)
	{
		auto errors = f.getBackendErrors();
		auto error = errors.find(id) != errors.end() ? errors.at(id) : Result::ok();

		expect(error.failed(), "no error");
		expectEquals(error.getErrorMessage(), errorMessage, "error mismatch at backend " + id);
	};

	void expectBackendParity(const BackendCollection& collection, int numExpected = 3)
	{
		expectEquals<int>((int)collection.backends.size(), numExpected, "number of backends match");

		simpleLogger.clearUriErrors(UriError::SourceType::Diagnostics);

		for (auto e : simpleLogger.getErrorList(UriError::SourceType::Diagnostics))
		{
			expectEquals(e.first.errorMessage, String(), "parity check");
		}
	};

	void expectSameResult(const BackendCollection& collection, const Identifier& functionId, const var& expected, const Array<var>& args)
	{
		Array<var> results;
		var::NativeFunctionArgs a(var(), args.getRawDataPointer(), args.size());

		for (const auto& backend : collection.backends)
			results.add(backend.second->call(functionId, a));

		for (int i = 0; i < results.size(); i++)
		{
			expectEquals(results[i].toString(), expected.toString(), "backend mismatch at function " + functionId.toString());
		}
	};

	std::vector<std::unique_ptr<TemporaryFile>> sourceFiles;

	BackendCollection compileBackends(const String& instance, const String& code, const CallableList& list = {},
		bool wrapNodeTemplate = false, int numParameters = 0, bool expectErrors = false,
		bool initialiseScriptnode = false)
	{
		auto sourceFile = std::make_unique<TemporaryFile>(".snex");
		expect(sourceFile->getFile().replaceWithText(code), "write SNEX test source");

		SnexCallableObjectBase::CreateData cd;
		cd.url.first = Types::Helpers::getValidCppVariableName(instance.replaceCharacter(' ', '_'));
		cd.url.second.processorId = "unittest";
		cd.url.second.uri = sourceFile->getFile().getFullPathName();
		cd.numChannels = 2;
		cd.context = wrapNodeTemplate ? SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode
			: initialiseScriptnode ? SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks
			: SnexCallableObjectBase::CreateData::Context::RawFunctions;
		cd = cd.withParameters(numParameters);
		sourceFiles.push_back(std::move(sourceFile));

		auto collection = MultiBackendFactory::createForAllBackends(cd);
		auto errors = collection.finalise(list, initialiseScriptnode || wrapNodeTemplate);
		if (!expectErrors)
			for (const auto& e : errors)
				expectEquals(e.second.getErrorMessage(), String(), e.first.toString() + " backend compiled OK");

		return collection;
	};
};

}