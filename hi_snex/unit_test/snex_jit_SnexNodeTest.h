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

class SnexNodeTests : public FilterableUnitTest
{
public:

	SnexNodeTests() : FilterableUnitTest("snex_node_tests", "snex_basic") {};

	void runTest() override
	{
		testParameterCreation();
		testSnobParameters();
		testOpaqueNode();
		testConstExprProperties();
		testOpaqueNodeWrapped();
		testStaticChannelProperties();
	}

	void testParameterCreation();
	void testSnobParameters();
	void testOpaqueNode();
	void testConstExprProperties();
	void testOpaqueNodeWrapped();
	void testStaticChannelProperties();

private:

	using CM = scriptnode::StaticNodeProperties::ChannelMask;
	using CD = SnexCallableObjectBase::CreateData;
	using CallbackId = SnexCallableObjectBase::FunctionCollection::CallbackSlot;
	using ParameterCall = SnexCallableObjectBase::FunctionCollection::ParameterCall;

	struct ScriptnodeCodeBuilder
	{
		ScriptnodeCodeBuilder(FilterableUnitTest& t, const String& instanceId) :
			url(instanceId, t.createBaseLocation()),
			builder(cppgen::Base::OutputType::AddTabs),
			parent(t),
			polyHandler(false)
		{
			jassert(Types::Helpers::getValidCppVariableName(instanceId) == instanceId);
			initRuntimeCallables();
		}

		std::unique_ptr<SnexCallableObjectNode> compile(UnitTest& test, const String& expectedError=String())
		{
			SnexSession::Ptr session = new SnexSession(makeCreateData(), makeCodeProvider());

#if SNEX_STANDALONE_PLAYGROUND
			if (snex::jit::Compiler::testBackendOverride.first)
				session->setUseInterpreter(snex::jit::Compiler::testBackendOverride.second);
#endif

			for (auto cb : callables)
			{
				if (!session->isUsingInterpreter())
					cb.isDebugCall = false; // deactivate this or the JIT backend strips those away

				session->addRuntimeCallable(cb);
			}

			try
			{
				session->finaliseRuntimeCallables();
			}
			catch (UriError& e) {}

			if (!session->getLastCompileResult().wasOk() && expectedError.isEmpty())
			{
				test.expect(false, "compilation failed:\n" + session->getLastCompileResult().getErrorMessage() + "\nCode:\n" + session->getCodeProvider().getContent("").second);
			}

			if (!expectedError.isNotEmpty())
			{
				test.expectEquals(session->getLastCompileResult().getErrorMessage(), expectedError, "compilation OK");
			}

			currentInterpreter = dynamic_cast<interpreter::Engine*>(session->getExecutor());

			auto node = std::make_unique<SnexCallableObjectNode>();
			node->setObject(session);
			return std::move(node);
		}

		void addParameter(const String& id, const String& code)
		{
			jassert(!flushed);
			scriptnode::parameter::pod data;
			data.setId(id);
			data.index = parameters.size();
			data.ok = true;
			parameters.push_back({ data, code });
		}

		void addInitCode(const String& initCode)
		{
			jassert(!flushed);
			initCodeLines.add(initCode);
		}

		void setBody(CallbackId id, const String& code)
		{
			jassert(!flushed);
			functionBodies[id] = code;
		}

		void setDisableBody(CallbackId id)
		{
			jassert(!flushed);
			functionBodies[id] = "omit";
		}

		void expectLogged(const String& expectedLog)
		{
			parent.expect(logs.contains(expectedLog.trim()), "not logged: " + expectedLog + "\n\tlogged: " + logs.joinIntoString(","));
		}

		void setWrapNodeTemplate(bool shouldWrap)
		{
			wrapNodeTemplate = shouldWrap;
		}

		scriptnode::PolyHandler polyHandler;

		SnexCallableObjectBase::CreateData makeCreateData()
		{
			SnexCallableObjectBase::CreateData cd;
			cd.context = wrapNodeTemplate ?
				SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode :
				SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;

			cd.url = url;

			cd.polyHandler = &polyHandler;

			for (auto p : parameters)
				cd.parameters.push_back(p.first);

			return cd;
		}

		std::unique_ptr<SnexSession::CodeProvider> makeCodeProvider()
		{
			flush();
			auto code = builder.toString();

			std::unique_ptr<SnexSession::CodeProvider> cp;
			cp.reset(new SnexSession::RawStringProvider(code, url.second.uri, url.first));
			return std::move(cp);
		}

	private:

		bool wrapNodeTemplate = false;

		void appendLocation(String& msg, const String& methodName)
		{
			if (currentInterpreter != nullptr)
				msg << methodName << "@" << currentInterpreter->getDebugLocation().toLocationString(UriLocation::UriFormat::Compact) << ": ";
		}

		StringArray logs;

		WeakReference<snex::interpreter::Engine> currentInterpreter = nullptr;
		FilterableUnitTest& parent;
		SnexCallableObjectBase::RuntimeCallableList callables;

		void initRuntimeCallables()
		{
			using RC = SnexCallableObjectBase::RuntimeCallable;

			{
				auto callback = [this](const var::NativeFunctionArgs& a)
					{
						String msg;
						appendLocation(msg, "Console.print");
						msg << a.arguments[0].toString();
						parent.logMessage(msg);
						return var();
					};

				callables.push_back(RC::createClassDotMethod("void Console.print(double)", callback));
				callables.push_back(RC::createClassDotMethod("void Console.print(int)", callback));
				callables.push_back(RC::createClassDotMethod("void Console.print(float)", callback));
			}

			{
				auto callback = [this](const var::NativeFunctionArgs& a)
					{
						logs.add(a.arguments[0].toString());
						return var();
					};

				callables.push_back(RC::createClassDotMethod("void Console.log(double)", callback));
				callables.push_back(RC::createClassDotMethod("void Console.log(int)", callback));
				callables.push_back(RC::createClassDotMethod("void Console.log(float)", callback));
			}

			{
				auto callback = [this](const var::NativeFunctionArgs& a)
					{
						auto v = (bool)a.arguments[0];
						String msg;
						appendLocation(msg, "Console.expect");
						parent.expect(v, msg);
						return var();
					};

				callables.push_back(RC::createClassDotMethod("void Console.expect(int)", callback));
			}

			{
				auto callback = [this](const var::NativeFunctionArgs& a)
					{
						auto av = (double)a.arguments[0];
						auto ev = (double)a.arguments[1];
						String msg;
						appendLocation(msg, "Console.expectEquals");
						parent.expectWithinAbsoluteError<double>(av, ev, 0.001, msg);
						return var();
					};

				callables.push_back(RC::createClassDotMethod("void Console.expectEquals(double, double)", callback));
			}
		}

		void addCode(CallbackId id, const String& code)
		{
			auto lineSplit = code.replace("; ", ";\n");

			std::map<CallbackId, std::pair<String, String>> wildcards;

			wildcards[CallbackId::prepare] = { "$p0", "ps" };
			wildcards[CallbackId::process1] = { "$p0", "pd" };
			wildcards[CallbackId::process2] = { "$p0", "pd" };
			wildcards[CallbackId::processDyn] = { "$p0", "pd" };
			wildcards[CallbackId::processFrame1] = { "$p0", "fd" };
			wildcards[CallbackId::processFrame2] = { "$p0", "fd" };
			wildcards[CallbackId::processFrameDyn] = { "$p0", "fd" };
			wildcards[CallbackId::handleHiseEvent] = { "$p0", "e" };
			wildcards[CallbackId::handleModulation] = { "$p0", "value" };
			wildcards[CallbackId::setExternalData] = { "$p0", "ed" };

			// use for parameters:
			wildcards[CallbackId::unknown] = { "$p0", "newValue" };

			if (wildcards.find(id) != wildcards.end())
				lineSplit = lineSplit.replace(wildcards.at(id).first, wildcards.at(id).second);

			auto lines = StringArray::fromLines(lineSplit);

			for (auto l : lines)
				builder.addWithSemicolon(l);
		}

		void flush()
		{
			if (flushed)
				return;

			if (wrapNodeTemplate)
			{
				String classDefinition;
				classDefinition << "template <int NV> struct " << url.first;
				builder << classDefinition;
				builder << "{";
			}

			for (const auto& l : initCodeLines)
				builder.addWithSemicolon(l);

			for (int i = 1; i < (int)CallbackId::numCallbacks; i++)
			{
				auto id = (CallbackId)i;

				if (isOptional(id) && functionBodies.find(id) == functionBodies.end())
					continue;

				if (functionBodies[id] == "omit")
					continue;

				builder << getPrototype(id);
				cppgen::StatementBlock sb(builder, true);
				addCode(id, functionBodies[id]);
			}

			for (int i = 0; i < parameters.size(); i++)
			{
				String sig = "void setParameter" + String(i) + "(double newValue)";
				builder << sig;
				cppgen::StatementBlock sb(builder, true);
				builder.addComment(parameters[i].first.getId(), cppgen::Base::CommentType::RawWithNewLine);
				addCode(CallbackId::unknown, parameters[i].second);
			}

			if (wrapNodeTemplate)
			{
				builder << "};";
			}

			flushed = true;
		}

		static bool isOptional(CallbackId id)
		{
			return id == CallbackId::setExternalData || id == CallbackId::connectToRuntimeTarget ||
				id == CallbackId::handleModulation;
		}

		static String getPrototype(CallbackId id)
		{
			switch (id)
			{
			case CallbackId::prepare:		  return "void prepare(PrepareSpecs ps)";
			case CallbackId::handleHiseEvent: return "void handleHiseEvent(HiseEvent& e)";
			case CallbackId::reset:			  return "void reset()";
			case CallbackId::handleModulation:return "int handleModulation(double& value)";
			case CallbackId::process1:		  return "void process(ProcessData<1>& pd)";
			case CallbackId::process2:		  return "void process(ProcessData<2>& pd)";
			case CallbackId::processDyn:	  return "void process(ProcessDataDyn& pd)";
			case CallbackId::processFrame1:	  return "void processFrame(span<float, 1>& fd)";
			case CallbackId::processFrame2:	  return "void processFrame(span<float, 2>& fd)";
			case CallbackId::processFrameDyn: return "void processFrame(dyn<float>& fd)";
			case CallbackId::setExternalData: return "void setExternalData(const ExternalData& ed, int index)";
			case CallbackId::connectToRuntimeTarget:
				return "void connectToRuntimeTarget(bool add, const runtime_target::connection& c)";
			}
		}

		std::map<CallbackId, String> functionBodies;

		UriLocation::WithExpression url;
		std::vector<std::pair<parameter::pod, String>> parameters;

		StringArray initCodeLines;

		cppgen::Base builder;
		bool flushed = false;

	};
};

}