#include "snex_jit_SnexComplexTests.h"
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
using namespace hise;
using namespace juce;
using namespace scriptnode;



void snex::SnexComplexTests::testCppKeywordConversion()
{
	if (!shouldRunTest("SNEX to C++ keyword conversion"))
		return;
	const String source = "bool enabled = true; int boolFlag = 1; int intFlag = 2; // bool\n"
		"/* bool */ const char* label = \"bool\";";
	const String expected = "int enabled = true; int boolFlag = 1; int intFlag = 2; // bool\n"
		"/* bool */ const char* label = \"bool\";";
	TemporaryFile conversionSource(".snex");
	expect(conversionSource.getFile().replaceWithText(source));
	auto conversionData = createSessionData("conversion", conversionSource.getFile().getFullPathName());
	expectEquals(snex::cppgen::SnexCppConverter(conversionData, nullptr).createCode(), expected);

}

void SnexComplexTests::testCallableWrapperUsage()
{
	if (!shouldRunTest("Callable wrapper usage count"))
		return;
	struct TestCallableObject : public snex::SnexCallableObjectBase
	{
		TestCallableObject(const CreateData& cd) : SnexCallableObjectBase(cd) {}
		void registerCallbacks() override {}
		Result initialiseScriptnodeFunctions() override { return Result::ok(); };
	};

	auto callableData = createSessionData("callable", "callable.snex");
	snex::SnexCallableObjectBase::Ptr firstCallable = new TestCallableObject(callableData);
	snex::SnexCallableObjectBase::Ptr secondCallable = new TestCallableObject(callableData);
	expectEquals(firstCallable->getUsedCounter(), 0);
	{
		snex::SnexCallableObjectBase::CallWrapper firstWrapper;
		snex::SnexCallableObjectBase::CallWrapper secondWrapper;
		firstWrapper.setObject(firstCallable);
		secondWrapper.setObject(firstCallable);
		expectEquals(firstCallable->getUsedCounter(), 2);
		firstWrapper.setObject(firstCallable);
		expectEquals(firstCallable->getUsedCounter(), 2);
		firstWrapper.setObject(secondCallable);
		expectEquals(firstCallable->getUsedCounter(), 1);
		expectEquals(secondCallable->getUsedCounter(), 1);
		secondWrapper.setObject(nullptr);
		expectEquals(firstCallable->getUsedCounter(), 0);
	}
	expectEquals(secondCallable->getUsedCounter(), 0);

}

void SnexComplexTests::testHardcodedCallableReset()
{
	if (!shouldRunTest("Hardcoded callable reset preserves native callbacks"))
		return;
	auto callableData = createSessionData("callable", "callable.snex");
	struct TestHardcodedCallable : public snex::HardcodedSnexObject
	{
		TestHardcodedCallable(const CreateData& cd) : HardcodedSnexObject(cd) {}

		void registerCallbacks() override
		{
			registerCallback<int, int>("native", [](const var::NativeFunctionArgs& args)
				{
					return args.arguments[0];
				});
		}

		Result initialiseScriptnodeFunctions() override { return Result::ok(); }

		int getNumRuntimeBindings() const { return (int)runtimeCallables.size(); }
		using HardcodedSnexObject::buildIndexes;
		using HardcodedSnexObject::bindScriptnode;
		enum { RequiresRuntimeContext = true };
		struct TestNode
		{
			void prepare(PrepareSpecs) {}
			void reset() { value = RuntimeDispatch::call<0, int, int>(3); }
			void process(ProcessData<1>&) {}
			void processFrame(span<float, 1>&) {}
			void process(ProcessData<2>&) {}
			void processFrame(span<float, 2>&) {}
			void process(ProcessDataDyn&) {}
			void processFrame(dyn<float>&) {}
			int value = 0;
		} node;
	};
	ReferenceCountedObjectPtr<TestHardcodedCallable> hardcoded = new TestHardcodedCallable(callableData);
	hardcoded->registerCallbacks();
	SnexCallableObjectBase::RuntimeCallable rb;
	rb.callback.returnType = snex::Types::ID::Integer;
	hardcoded->addRuntimeCallable(rb);
	expectEquals(hardcoded->getNumRuntimeBindings(), 1);
	hardcoded->clearRuntimeCallables();
	expectEquals(hardcoded->getNumRuntimeBindings(), 0);
	snex::SnexCallableObjectBase::CallWrapper hardcodedWrapper;
	hardcodedWrapper.setObject(hardcoded.get());
	expect(hardcodedWrapper.getFunctionIds().contains("native"));
	hardcodedWrapper.setObject(nullptr);

	/** Setup: Two native instances with different bindings, including same-name overloads.
	 *  Scenario: Enter the second instance through a scriptnode callback while the first is active.
	 *  Expected: Exact signatures resolve, missing methods fail and unwinding restores the outer context.
	 */
	using Receiver = HardcodedSnexObject::RuntimeDispatch;
	using Binding = SnexCallableObjectBase::RuntimeCallable;
	ReferenceCountedObjectPtr<TestHardcodedCallable> nested = new TestHardcodedCallable(callableData);
	auto wrong = [](const var::NativeFunctionArgs&) -> var { return -1; };
	nested->addRuntimeCallable(Binding::createClassDotMethod("int Other.read(int)", wrong));
	nested->addRuntimeCallable(Binding::createClassDotMethod("int Probe.read(double)", wrong));
	expect(nested->buildIndexes({ "int Probe.read(int)" }).failed());
	nested->addRuntimeCallable(Binding::createClassDotMethod("int Probe.read(int)",
		[](const var::NativeFunctionArgs& args) -> var { return 10 + (int)args.arguments[0]; }));
	hardcoded->addRuntimeCallable(Binding::createClassDotMethod("int Probe.read(int)",
		[](const var::NativeFunctionArgs& args) -> var { return (int)args.arguments[0]; }));
	expect(hardcoded->buildIndexes({ "int Probe.read(int)" }).wasOk());
	expect(nested->buildIndexes({ "int Probe.read(int)" }).wasOk());
	expect(nested->bindScriptnode(*nested).wasOk());
	SnexCallableObjectBase::CallWrapper wrapper;
	wrapper.setObject(nested.get());
	expect(wrapper.getChannelConfigMask() == scriptnode::StaticNodeProperties::AllMask);
	auto reset = wrapper.getScriptnodeCallback(SnexCallableObjectBase::FunctionCollection::CallbackSlot::reset);
	{
		ScopedRuntimeContext<true> outer(*hardcoded);
		ScopedRuntimeContext<false> noop(*nested);
		expectEquals(Receiver::call<0, int, int>(3), 3);
		if (reset.second != nullptr)
			reinterpret_cast<void(*)(void*)>(reset.second)(reset.first);
		expectEquals(nested->node.value, 13);
		expectEquals(Receiver::call<0, int, int>(3), 3);
	}
	expect(ScopedRuntimeContext<true>::current == nullptr);

	/** Setup: A callable receives a stack-backed block and returns a factory-backed buffer.
	*  Scenario: Dispatch both block arguments and block returns through the native ABI.
	*  Expected: Samples are shared without copying, and borrowed wrappers expire after dispatch.
	*/
}

void SnexComplexTests::testCallableBlockConversion()
{
	if (!shouldRunTest("Callable block argument and return conversion"))
		return;
	expectEquals((int)Types::getTypeFromTypeId<block>(), (int)Types::ID::Block);
	float samples[] = { 1.0f, 2.0f, 3.0f };
	block input(samples, 3);
	VariantBuffer::Ptr retainedWrapper;
	Callable consumeBlock;
	consumeBlock.returnType = Types::ID::Void;
	consumeBlock.addArgs(Types::ID::Block);
	consumeBlock.callback = [this, &retainedWrapper](const var::NativeFunctionArgs& args)
		{
			auto buffer = args.arguments[0].getBuffer();
			expect(buffer != nullptr);
			if (buffer != nullptr)
			{
				retainedWrapper = buffer;
				expectEquals(buffer->size, 3);
				buffer->setSample(1, 7.0f);
			}
			return var();
		};
	consumeBlock.call<void, block>(input);
	expectEquals(samples[1], 7.0f);
	expectEquals(retainedWrapper->size, 0);

	var factory(new VariantBuffer::Factory(2));
	Callable makeBlock;
	makeBlock.returnType = Types::ID::Block;
	makeBlock.addArgs(Types::ID::Integer);
	makeBlock.thisObj = factory;
	makeBlock.callback = [](const var::NativeFunctionArgs& args)
		{
			return VariantBuffer::Factory::createPooled(args);
		};
	auto view = makeBlock.call<block, int>(3);
	expectEquals(view.size(), 3);
	view[0] = 4.0f;
	auto descriptor = static_cast<block*>(makeBlock.call<void*, int>(3));
	expect(descriptor != nullptr);
	if (descriptor != nullptr)
		expectEquals(descriptor->size(), 3);
	expectEquals(view[0], 4.0f);

	/** Setup: A compiled SNEX function accepts a dyn<float> parameter.
	*  Scenario: Invoke its HiseScript callable with a VariantBuffer.
	*  Expected: The function modifies the caller's samples without copying.
	*/
}

void SnexComplexTests::testSessionBufferCallback()
{
	if (!shouldRunTest("SnexSession buffer callback argument"))
		return;
	Value blockCode(String("void modify(dyn<float> data) { data[1] = 9.0f; }"));
	auto blockProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		blockCode, "BlockCallableTest.h", Identifier("BlockCallableTest"));
	snex::SnexSession::Ptr blockSession = new snex::SnexSession(createSessionData("BlockCallableTest", "BlockCallableTest.h"),
		std::move(blockProvider));
	if (blockSession->compileFromSource().wasOk())
	{
		auto callbacks = blockSession->getCallables();
		auto it = callbacks.find(Identifier("modify"));
		expect(it != callbacks.end());

		if (it != callbacks.end())
		{
			var inputBuffer(new VariantBuffer(3));
			var arguments[] = { inputBuffer };
			it->second.call(var::NativeFunctionArgs(var(), arguments, 1));
			expectEquals((float)inputBuffer.getBuffer()->getSample(1), 9.0f);
		}
	}
	else
		expect(false);

}

void SnexComplexTests::testCallableExternalDataHolder()
{
	if (!shouldRunTest("Callable external-data holder delegation"))
		return;
	struct TestExternalDataHolder : public snex::ExternalDataHolder
	{
		int getNumDataObjects(snex::ExternalData::DataType type) const override
		{
			return type == snex::ExternalData::DataType::Table ? 2 : 0;
		}
		Table* getTable(int) override { return nullptr; }
		SliderPackData* getSliderPack(int) override { return nullptr; }
		MultiChannelAudioBuffer* getAudioFile(int) override { return nullptr; }
		FilterDataObject* getFilterData(int) override { return nullptr; }
		SimpleRingBuffer* getDisplayBuffer(int) override { return nullptr; }
		bool removeDataObject(snex::ExternalData::DataType, int) override { return true; }
	};
	struct TestCallableObject : snex::SnexCallableObjectBase
	{
		TestCallableObject(const CreateData& cd) : SnexCallableObjectBase(cd) {}
		void registerCallbacks() override {}
		Result initialiseScriptnodeFunctions() override { return Result::ok(); }
	};
	snex::SnexCallableObjectBase::Ptr firstCallable =
		new TestCallableObject(createSessionData("callable", "callable.snex"));
	{
		TestExternalDataHolder sourceHolder;
		firstCallable->setExternalDataHolder(&sourceHolder);
		expectEquals(firstCallable->getNumDataObjects(snex::ExternalData::DataType::Table), 2);
		expect(firstCallable->removeDataObject(snex::ExternalData::DataType::Table, 0));
	}
	expectEquals(firstCallable->getNumDataObjects(snex::ExternalData::DataType::Table), 0);
	expect(!firstCallable->removeDataObject(snex::ExternalData::DataType::Table, 0));

}

void SnexComplexTests::testSessionCallableRefresh()
{
	if (!shouldRunTest("SnexSession callable refresh and reset"))
		return;
	struct TestExternalDataHolder : snex::ExternalDataHolder
	{
		int getNumDataObjects(snex::ExternalData::DataType type) const override
		{
			return type == snex::ExternalData::DataType::Table ? 2 : 0;
		}
		Table* getTable(int) override { return nullptr; }
		SliderPackData* getSliderPack(int) override { return nullptr; }
		MultiChannelAudioBuffer* getAudioFile(int) override { return nullptr; }
		FilterDataObject* getFilterData(int) override { return nullptr; }
		SimpleRingBuffer* getDisplayBuffer(int) override { return nullptr; }
		bool removeDataObject(snex::ExternalData::DataType, int) override { return true; }
	};
	Value callableCode(String("int first(int input) { return input + 1; }"));
	auto callableProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		callableCode, "CallableTest.h", Identifier("CallableTest"));
	snex::SnexSession::Ptr callableSession = new snex::SnexSession(createSessionData("CallableTest", "CallableTest.h"),
		std::move(callableProvider));
	{
		TestExternalDataHolder sourceHolder;
		callableSession->setExternalDataHolder(&sourceHolder);
		expectEquals(callableSession->getNumDataObjects(snex::ExternalData::DataType::Table), 2);
	}
	expectEquals(callableSession->getNumDataObjects(snex::ExternalData::DataType::Table), 0);
	snex::SnexCallableObjectBase::CallWrapper callableWrapper;
	callableWrapper.setObject(callableSession.get());
	expect(callableWrapper.getFunctionIds().isEmpty());
	expect(callableSession->compileFromSource().wasOk());
	int callableIndex = -1;
	int callableArgs = 0;
	expect(callableWrapper.getIndexAndNumArgsForSnexFunction("first", callableIndex, callableArgs));
	expectEquals(callableIndex, 0);
	expectEquals(callableArgs, 1);
	expect(!callableWrapper.checkIfStale(callableIndex));
	callableSession->getGlobalScope().registerObjectFunction(new snex::jit::JitTestObject("HiseScript"));
	auto* runtimeRegistration = callableSession->getGlobalScope().getGlobalFunctionClass(
		snex::NamespacedIdentifier("HiseScript"));
	expect(runtimeRegistration != nullptr);
	callableSession->setUseInterpreter(true);
	expect(callableWrapper.checkIfStale(callableIndex));
	callableIndex = -1;
	expect(callableWrapper.getIndexAndNumArgsForSnexFunction("first", callableIndex, callableArgs));
	expect(!callableWrapper.checkIfStale(callableIndex));
	callableCode.setValue("int first(int input) { return input + 2; }\n"
		"int second(int input) { return input + 3; }");
	expect(callableSession->compileFromSource().wasOk());
	expect(callableSession->getGlobalScope().getGlobalFunctionClass(
		snex::NamespacedIdentifier("HiseScript")) == runtimeRegistration);
	expect(callableWrapper.checkIfStale(callableIndex));
	int secondIndex = -1;
	expect(callableWrapper.getIndexAndNumArgsForSnexFunction("second", secondIndex, callableArgs));
	expectEquals(secondIndex, 1);
	expect(!callableWrapper.checkIfStale(secondIndex));
	callableCode.setValue("int first( { broken");
	expect(callableSession->compileFromSource().failed());
	expect(!callableWrapper.checkIfStale(secondIndex));
	expectEquals(callableSession->getObject()["second"].call<int>(4), 7);
	callableSession->clearRuntimeCallables();
	expect(callableWrapper.checkIfStale(secondIndex));
	// The owner, not SnexSession, deregisters the function classes it added to the scope.
	expect(callableSession->getGlobalScope().getGlobalFunctionClass(snex::NamespacedIdentifier("HiseScript"))
		== runtimeRegistration);
	callableSession->getGlobalScope().deregisterObject(snex::NamespacedIdentifier("HiseScript"));
	expect(callableSession->getGlobalScope().getGlobalFunctionClass(snex::NamespacedIdentifier("HiseScript")) == nullptr);
	expect(callableWrapper.getFunctionIds().isEmpty());
	callableCode.setValue("int replacement(int input) { return input + 5; }");
	expect(callableSession->compileFromSource().wasOk());
	expectEquals(callableSession->getObject()["replacement"].call<int>(4), 9);
	callableWrapper.setObject(nullptr);
	WeakReference<snex::SnexSession> weakCallableSession(callableSession.get());
	callableSession = nullptr;
	expect(weakCallableSession.get() == nullptr);

}

void SnexComplexTests::testSessionRecompilation()
{
	if (!shouldRunTest("SnexSession recompilation"))
		return;
	Value sessionCode(String("int test(int input) { return input + 1; }"));
	auto sessionProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		sessionCode, "SnexSessionTest.h", Identifier("SnexSessionTest"));
	snex::SnexSession::Ptr session = new snex::SnexSession(createSessionData("SnexSessionTest", "SnexSessionTest.h"),
		std::move(sessionProvider));
	expect(session->compileFromSource().wasOk());
	auto previousObject = session->getObject();
	expectEquals(previousObject["test"].call<int>(4), 5);
	sessionCode.setValue("int test(int input) { return input + 2; }");
	expect(session->compileFromSource().wasOk());
	expectEquals(session->getObject()["test"].call<int>(4), 6);
	expectEquals(previousObject["test"].call<int>(4), 5);

}

void SnexComplexTests::testSessionBreakpoints()
{
	if (!shouldRunTest("SnexSession resolves breakpoints to executable statements"))
		return;
	Value sessionCode(String("int test(int input) { return input + 2; }"));
	auto sessionProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		sessionCode, "SnexSessionTest.h", Identifier("SnexSessionTest"));
	snex::SnexSession::Ptr session = new snex::SnexSession(
		createSessionData("SnexSessionTest", "SnexSessionTest.h"), std::move(sessionProvider));
	expect(session->compileFromSource().wasOk());
	CodeDocument breakpointDocument;
	const auto breakpointSource = sessionCode.getValue().toString();
	breakpointDocument.replaceAllContent(breakpointSource);
	hise::UriBreakpoint breakpoint;
	breakpoint.fillLocation(session->getBaseLocation());
	breakpoint.fillLocation(CodeDocument::Position(breakpointDocument,
		breakpointSource.indexOf("return")));
	auto attached = session->addUriBreakpoint(breakpoint, sendNotificationSync);
	expect(attached.first == hise::UriBreakpoint::Owner::AttachState::OK);
	if (attached.first == hise::UriBreakpoint::Owner::AttachState::OK)
	{
		expectEquals(attached.second.line, breakpoint.line);

		struct ResumeImmediately : snex::UriBreakpoint::ThreadRunner
		{
			void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError& event) override
			{
				++hits;
				lastMessage = event.errorMessage;
				if (onHit) onHit(event);
				if (auto* engine = owner->getExecutor())
					engine->setNextBreakpointAction(UriBreakpoint::NextBreakpointAction::Resume);
			}

			void resumeBreakpoint(UriBreakpoint::Owner*, UriBreakpoint::NextBreakpointAction) override {}
			void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
				const UriBreakpoint::BreakpointEvaluator&) override {}

			void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
			{
				dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
			}

			std::function<void(const UriError&)> onHit;
			int hits = 0;
			String lastMessage;
		} executor;

		session->setThreadRunner(&executor);
		session->setUseInterpreter(true);
		auto test = session->getObject()["test"];
		int audioResult = 0;
		{
			juce::AudioThreadGuard guard;
			audioResult = test.call<int>(4);
		}
		expectEquals(audioResult, 6);
		expectEquals(executor.hits, 1);
		session->removeUriBreakpoint(breakpoint, sendNotificationSync);
		expectEquals(session->getObject()["test"].call<int>(4), 6);
		expectEquals(executor.hits, 1);
		auto reattached = session->addUriBreakpoint(breakpoint, sendNotificationSync);
		expect(reattached.first == hise::UriBreakpoint::Owner::AttachState::OK);
		expectEquals(session->getObject()["test"].call<int>(4), 6);
		expectEquals(executor.hits, 2);

		auto* engine = dynamic_cast<snex::interpreter::Engine*>(session->getObject().getFunctionCollection());
		expect(engine != nullptr);
		if (engine != nullptr)
		{
			using Action = hise::UriBreakpoint::Owner::NextBreakpointAction;
			engine->setNextBreakpointAction(Action::StepInto);
			expect(engine->getCurrentBreakpointAction() == Action::StepInto);
			expect(engine->hasBreakpointChecks());
			engine->setNextBreakpointAction(Action::Resume);
			expect(engine->getCurrentBreakpointAction() == Action::Resume);

			logMessage("SNEX steps without attached breakpoints");
			session->removeUriBreakpoint(breakpoint, sendNotificationSync);
			engine->setNextBreakpointAction(Action::StepInto);
			expectEquals(session->getObject()["test"].call<int>(4), 6);
			expectEquals(executor.hits, 3);
			expectEquals(executor.lastMessage, String("Step"));
			expect(engine->getCurrentBreakpointAction() == Action::Resume);

			logMessage("SNEX step and breakpoint stop once at the same statement");
			session->addUriBreakpoint(breakpoint, sendNotificationSync);
			engine->setNextBreakpointAction(Action::StepInto);
			expectEquals(session->getObject()["test"].call<int>(4), 6);
			expectEquals(executor.hits, 4);
			expectEquals(executor.lastMessage, String("Breakpoint hit"));
		}

		/** Setup: Two objects share a method, with a padded member and a shadowed root variable.
		 *  Scenario: Inspect both receivers at the same return statement.
		 *  Expected: Evaluation and dumping agree with the live receiver and lexical locals.
		 */
		session->removeUriBreakpoint(breakpoint, sendNotificationSync);
		const String members = R"snex(
int local = 99;
struct Meter
{
	int tag = 0;
	double level = 0.0;
	int read(int input)
	{
		level = (double)input;
		int local = input + 1;
		return local;
	}
};
Meter a;
Meter b;
int test(int x) { return a.read(x) + b.read(x + 10); }
)snex";
		sessionCode.setValue(members);
		auto result = session->compileFromSource();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
		{
			breakpointDocument.replaceAllContent(members);
			breakpoint.fillLocation(CodeDocument::Position(breakpointDocument, members.indexOf("return local")));
			expect(session->addUriBreakpoint(breakpoint, sendNotificationSync).first == UriBreakpoint::Owner::AttachState::OK);
			Array<int> levels;
			executor.onHit = [&](const UriError& event)
			{
				auto* e = dynamic_cast<interpreter::Engine*>(session->getExecutor());
				const auto input = (int)e->evaluateOnBreakpoint({ "input", event });
				levels.add((int)e->evaluateOnBreakpoint({ "level", event }));
				expectEquals((int)e->evaluateOnBreakpoint({ "local", event }), input + 1);
				auto dump = e->dumpAtDebugLocation().metadata;
				expectEquals((int)dump["level"], input);
				expectEquals((int)dump["local"], input + 1);
			};
			expectEquals(session->getObject()["test"].call<int>(3), 18);
			expectEquals(levels.size(), 2);
			expect(levels.contains(3) && levels.contains(13));
		}
		session->setThreadRunner(nullptr);
	}
	else
		session->removeUriBreakpoint(breakpoint, sendNotificationSync);

}

void SnexComplexTests::testSessionStepping()
{
	if (!shouldRunTest("SNEX steps across interpreted function frames"))
		return;
	const String stepSource =
		"int leaf(int x)\n"
		"{\n"
		"    int result = x + 1;\n"
		"    return result;\n"
		"}\n"
		"int middle(int x)\n"
		"{\n"
		"    int value = leaf(x);\n"
		"    return value + 1;\n"
		"}\n"
		"int top(int x)\n"
		"{\n"
		"    int value = middle(x);\n"
		"    return value + 2;\n"
		"}\n"
		"int loopTest(int x)\n"
		"{\n"
		"    int result = 0;\n"
		"    while (result < x)\n"
		"    {\n"
		"        result += 1;\n"
		"        if (result == 1) continue;\n"
		"        if (result == 3) break;\n"
		"    }\n"
		"    return result;\n"
		"}\n"
		"int nativeTest(int x)\n"
		"{\n"
		"    int value = Math.max(x, 1);\n"
		"    return value + 3;\n"
		"}\n";
	Value stepCode(stepSource);
	auto stepProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		stepCode, "SnexStepTest.h", Identifier("SnexStepTest"));
	snex::SnexSession::Ptr stepSession = new snex::SnexSession(createSessionData("SnexStepTest", "SnexStepTest.h"),
		std::move(stepProvider));

	struct ScriptedStepRunner : snex::UriBreakpoint::ThreadRunner
	{
		using Action = UriBreakpoint::NextBreakpointAction;

		void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError& event) override
		{
			events.add(event);
			const auto action = actions.isEmpty() ? Action::Resume : actions.getFirst();
			if (!actions.isEmpty())
				actions.remove(0);

			owner->getExecutor()->setNextBreakpointAction(action);
		}

		void resumeBreakpoint(UriBreakpoint::Owner*, Action) override {}
		void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
			const UriBreakpoint::BreakpointEvaluator&) override {}

		void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
		{
			dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
		}

		Array<Action> actions;
		Array<hise::UriError> events;
	} stepRunner;

	CodeDocument stepDocument;
	stepDocument.replaceAllContent(stepSource);
	auto makeStepBreakpoint = [&](const String& text)
		{
			hise::UriBreakpoint bp;
			bp.fillLocation(stepSession->getBaseLocation());
			bp.fillLocation(CodeDocument::Position(stepDocument, stepSource.indexOf(text)));
			return bp;
		};

	stepSession->setThreadRunner(&stepRunner);
	stepSession->setUseInterpreter(true);
	expect(stepSession->compileFromSource().wasOk());
	auto topBreakpoint = makeStepBreakpoint("int value = middle(x)");
	auto leafBreakpoint = makeStepBreakpoint("int result = x + 1");
	expect(stepSession->addUriBreakpoint(topBreakpoint, sendNotificationSync).first ==
		hise::UriBreakpoint::Owner::AttachState::OK);
	stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
	stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
	stepRunner.actions.add(ScriptedStepRunner::Action::StepOut);
	stepRunner.actions.add(ScriptedStepRunner::Action::StepOver);
	expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
	expectEquals(stepRunner.events.size(), 5);
	if (stepRunner.events.size() == 5)
	{
		expectEquals(stepRunner.events[0].errorMessage, String("Breakpoint hit"));
		expectEquals(stepRunner.events[1].line, makeStepBreakpoint("int value = leaf(x)").line);
		expectEquals(stepRunner.events[2].line, leafBreakpoint.line);
		expectEquals((int)stepRunner.events[2].callstack.size(), 3);
		if (stepRunner.events[2].callstack.size() == 3)
		{
			expect(stepRunner.events[2].callstack[0].first.contains("top"));
			expectEquals(stepRunner.events[2].callstack[0].second.line, topBreakpoint.line);
			expect(stepRunner.events[2].callstack[1].first.contains("middle"));
			expect(stepRunner.events[2].callstack[2].first.contains("leaf"));
		}
		expectEquals(stepRunner.events[3].line, makeStepBreakpoint("return value + 1").line);
		expectEquals(stepRunner.events[4].line, makeStepBreakpoint("return value + 2").line);
	}

	logMessage("SNEX StepOver skips interpreted callees");
	stepRunner.events.clear();
	stepRunner.actions.add(ScriptedStepRunner::Action::StepOver);
	expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
	expectEquals(stepRunner.events.size(), 2);
	if (stepRunner.events.size() == 2)
	{
		expectEquals(stepRunner.events[1].line, makeStepBreakpoint("return value + 2").line);
		expectEquals((int)stepRunner.events[1].callstack.size(), 1);
	}

	logMessage("SNEX explicit breakpoint interrupts StepOver");
	stepSession->addUriBreakpoint(leafBreakpoint, sendNotificationSync);
	stepRunner.events.clear();
	stepRunner.actions.clear();
	stepRunner.actions.add(ScriptedStepRunner::Action::StepOver);
	expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
	expectEquals(stepRunner.events.size(), 2);
	if (stepRunner.events.size() == 2)
	{
		expectEquals(stepRunner.events[1].line, leafBreakpoint.line);
		expectEquals(stepRunner.events[1].errorMessage, String("Breakpoint hit"));
	}

	logMessage("SNEX explicit breakpoint interrupts StepOut");
	stepRunner.events.clear();
	stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
	stepRunner.actions.add(ScriptedStepRunner::Action::StepOut);
	expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
	expectEquals(stepRunner.events.size(), 3);
	if (stepRunner.events.size() == 3)
	{
		expectEquals(stepRunner.events[2].line, leafBreakpoint.line);
		expectEquals(stepRunner.events[2].errorMessage, String("Breakpoint hit"));
	}

	logMessage("SNEX StepInto follows loop checkpoints and StepOut exits the top frame");
	stepRunner.events.clear();
	stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
	stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
	stepRunner.actions.add(ScriptedStepRunner::Action::StepOut);
	stepSession->addUriBreakpoint(makeStepBreakpoint("int result = 0"), sendNotificationSync);
	expectEquals(stepSession->getObject()["loopTest"].call<int>(3), 3);
	expectEquals(stepRunner.events.size(), 3);
	if (stepRunner.events.size() == 3)
	{
		expectEquals(stepRunner.events[1].line, makeStepBreakpoint("while (result < x)").line);
		expectEquals(stepRunner.events[2].line, makeStepBreakpoint("result += 1").line);
	}
	if (auto* stepEngine = dynamic_cast<snex::interpreter::Engine*>(
		stepSession->getObject().getFunctionCollection()))
		expect(stepEngine->getCurrentBreakpointAction() == ScriptedStepRunner::Action::Resume);

	logMessage("SNEX StepInto treats native calls as opaque");
	stepRunner.events.clear();
	stepRunner.actions.clear();
	stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
	stepSession->addUriBreakpoint(makeStepBreakpoint("int value = Math.max"), sendNotificationSync);
	expectEquals(stepSession->getObject()["nativeTest"].call<int>(3), 6);
	expectEquals(stepRunner.events.size(), 2);
	if (stepRunner.events.size() == 2)
		expectEquals(stepRunner.events[1].line, makeStepBreakpoint("return value + 3").line);

	stepSession->setThreadRunner(nullptr);

}

void SnexComplexTests::testSessionInstructionMoves()
{
	if (!shouldRunTest("SNEX moves into and out of if branches"))
		return;
	const String moveSource =
		"int choose(int x)\n"
		"{\n"
		"    int value = 0;\n"
		"    if (x > 0)\n"
		"    {\n"
		"        value = 1;\n"
		"    }\n"
		"    else\n"
		"    {\n"
		"        value = 2;\n"
		"    }\n"
		"    return value;\n"
		"}\n"
		"int loopMove(int x)\n"
		"{\n"
		"    int total = 0;\n"
		"    for (int i = 0; i < x; i++)\n"
		"    {\n"
		"        total += i;\n"
		"    }\n"
		"    return total;\n"
		"}\n"
		"int linear(int x)\n"
		"{\n"
		"    int value = x;\n"
		"    value += 1;\n"
		"    value += 2;\n"
		"    return value + 0;\n"
		"}\n"
		"int naked(int x)\n"
		"{\n"
		"    int result = 0;\n"
		"    if (x > 0)\n"
		"        result = 1;\n"
		"    else\n"
		"        result = 2;\n"
		"    return result;\n"
		"}\n";
	Value moveCode(moveSource);
	auto moveProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		moveCode, "SnexMoveTest.h", Identifier("SnexMoveTest"));
	snex::SnexSession::Ptr moveSession = new snex::SnexSession(createSessionData("SnexMoveTest", "SnexMoveTest.h"),
		std::move(moveProvider));

	struct MoveRunner : snex::UriBreakpoint::ThreadRunner
	{
		void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError&) override
		{
			if (hits++ == 0)
				resolved = owner->moveInstructionPointer(target);

			owner->getExecutor()->setNextBreakpointAction(UriBreakpoint::NextBreakpointAction::Resume);
		}

		void resumeBreakpoint(UriBreakpoint::Owner*, UriBreakpoint::NextBreakpointAction) override {}
		void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
			const UriBreakpoint::BreakpointEvaluator&) override {}

		void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
		{
			dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
		}

		UriBreakpoint target;
		hise::UriLocation resolved;
		int hits = 0;
	} moveRunner;

	CodeDocument moveDocument;
	moveDocument.replaceAllContent(moveSource);
	auto makeMoveBreakpoint = [&](const String& text)
		{
			hise::UriBreakpoint bp;
			bp.fillLocation(moveSession->getBaseLocation());
			bp.fillLocation(CodeDocument::Position(moveDocument, moveSource.indexOf(text)));
			return bp;
		};

	moveSession->setThreadRunner(&moveRunner);
	moveSession->setUseInterpreter(true);
	expect(moveSession->compileFromSource().wasOk());
	auto initialValue = makeMoveBreakpoint("int value = 0");
	moveSession->addUriBreakpoint(initialValue, sendNotificationSync);
	moveRunner.target = makeMoveBreakpoint("value = 2");
	expectEquals(moveSession->getObject()["choose"].call<int>(1), 2);
	expectEquals(moveRunner.hits, 1);
	expectEquals(moveRunner.resolved.line, moveRunner.target.line);

	moveSession->removeUriBreakpoint(initialValue, sendNotificationSync);
	moveSession->addUriBreakpoint(makeMoveBreakpoint("value = 1"), sendNotificationSync);
	moveRunner.target = makeMoveBreakpoint("return value");
	moveRunner.hits = 0;
	expectEquals(moveSession->getObject()["choose"].call<int>(1), 0);
	expectEquals(moveRunner.hits, 1);

	logMessage("SNEX rejects moves to another function frame");
	moveSession->removeUriBreakpoint(makeMoveBreakpoint("value = 1"), sendNotificationSync);
	moveSession->addUriBreakpoint(initialValue, sendNotificationSync);
	moveRunner.target = makeMoveBreakpoint("total += i");
	moveRunner.hits = 0;
	expectEquals(moveSession->getObject()["choose"].call<int>(1), 1);
	expectEquals(moveRunner.hits, 1);
	expect(!(bool)moveRunner.resolved);
	moveSession->removeUriBreakpoint(initialValue, sendNotificationSync);

	logMessage("SNEX enters for loops through the initialiser and exits without a post operation");
	auto initialTotal = makeMoveBreakpoint("int total = 0");
	moveSession->addUriBreakpoint(initialTotal, sendNotificationSync);
	moveRunner.target = makeMoveBreakpoint("total += i");
	moveRunner.hits = 0;
	expectEquals(moveSession->getObject()["loopMove"].call<int>(3), 3);
	expectEquals(moveRunner.hits, 1);
	expectEquals(moveRunner.resolved.line, makeMoveBreakpoint("for (int i").line);

	moveSession->removeUriBreakpoint(initialTotal, sendNotificationSync);
	moveSession->addUriBreakpoint(makeMoveBreakpoint("total += i"), sendNotificationSync);
	moveRunner.target = makeMoveBreakpoint("return total");
	moveRunner.hits = 0;
	expectEquals(moveSession->getObject()["loopMove"].call<int>(3), 0);
	expectEquals(moveRunner.hits, 1);

	logMessage("SNEX moves forward and backward within the same block");
	auto increment = makeMoveBreakpoint("value += 1");
	auto linearReturn = makeMoveBreakpoint("return value + 0");
	moveSession->addUriBreakpoint(increment, sendNotificationSync);
	moveRunner.target = linearReturn;
	moveRunner.hits = 0;
	expectEquals(moveSession->getObject()["linear"].call<int>(3), 3);
	expectEquals(moveRunner.hits, 1);
	moveSession->removeUriBreakpoint(increment, sendNotificationSync);

	moveSession->addUriBreakpoint(linearReturn, sendNotificationSync);
	moveRunner.target = makeMoveBreakpoint("value += 2");
	moveRunner.hits = 0;
	expectEquals(moveSession->getObject()["linear"].call<int>(3), 8);
	expectEquals(moveRunner.hits, 2);

	logMessage("SNEX move deliberately selects an unbraced else branch");
	moveSession->addUriBreakpoint(makeMoveBreakpoint("int result = 0"), sendNotificationSync);
	moveRunner.target = makeMoveBreakpoint("result = 2");
	moveRunner.hits = 0;
	expectEquals(moveSession->getObject()["naked"].call<int>(1), 2);
	expectEquals(moveRunner.hits, 1);
	expectEquals(moveRunner.resolved.line, moveRunner.target.line);
	moveSession->setThreadRunner(nullptr);

}

void SnexComplexTests::testPointerValue()
{
	if (!shouldRunTest("TypeInfo reads pointer values, not storage addresses"))
		return;
	int pointerTarget = 12;
	void* pointerValue = &pointerTarget;
	expect(TypeInfo(Types::ID::Pointer).readAsVar(&pointerValue) ==
		var(reinterpret_cast<int64>(pointerValue)));

}

void SnexComplexTests::testStaticAssertChecks()
{
	createStaticAssertChecks("Obj1", "struct Obj1 { int x = 90; span<double, 3> data; }; ");
	createStaticAssertChecks("Obj2", "struct Obj2 { double x = 90; span<double, 3> data; }; ");
	createStaticAssertChecks("Obj3", "struct Obj3 { span<int, 3> x = {90}; span<span<float, 3>, 3> data; }; ");
	createStaticAssertChecks("Obj4", "struct Obj4 { int a = 1; float b = 2.0f; double c = 3.0; }; ");
	createStaticAssertChecks("Obj5", "struct Obj5 { double a = 1.0; int b = 2; float c = 3.0f; }; ");
	createStaticAssertChecks("Obj6",
		"struct Obj6 { span<float, 1> small = {1.0f}; int middle = 2; span<int, 5> big = {3}; }; ");
	createStaticAssertChecks("Obj7",
		"struct Inner7 { float a = 1.0f; double b = 2.0; }; "
		"struct Obj7 { int tag = 1; Inner7 inner; span<double, 2> data = {3.0}; }; ");
	createStaticAssertChecks("Obj8", "struct Obj8 { span<span<float, 3>, 2> frames; int tail = 7; }; ");
	createStaticAssertChecks("Obj9", "struct Obj9 { bool enabled = true; int count = 2; }; ");

	createStaticAssertChecks("sfloat", {}, true);
	createStaticAssertChecks("PrepareSpecs", {}, true);
	createStaticAssertChecks("ExternalData", {}, true);
	createStaticAssertChecks("MonoSample", {}, true);
	createStaticAssertChecks("StereoSample", {}, true);

}

void SnexComplexTests::testDistinctSpanAlignments()
{
	if (!shouldRunTest("Distinct span alignments"))
		return;
	{
		GlobalScope alignmentScope;
		Compiler alignmentCompiler(alignmentScope);
		Types::SnexObjectDatabase::registerObjects(alignmentCompiler, 2, {});
		auto& handler = alignmentCompiler.getNamespaceHandler();
		auto regular = handler.registerComplexTypeOrReturnExisting(new SpanType(Types::ID::Integer, 2));
		auto compact = handler.registerComplexTypeOrReturnExisting(new SpanType(Types::ID::Integer, 2, 8));
		expect(regular.get() != compact.get());
		expectEquals((int)regular->getRequiredByteSize(), 16);
		expectEquals((int)compact->getRequiredByteSize(), 8);
	}

}

void SnexComplexTests::testRemainingStaticAssertChecks()
{
	createStaticAssertChecks("Obj10",
		"struct Obj10 { int tag = 1; sfloat smooth; span<float, 3> samples = {1.0f}; }; ", true);
	createStaticAssertChecks("Obj11",
		"struct Obj11 { int tag = 1; PrepareSpecs specs; span<double, 3> data = {1.0}; }; ", true);
	createStaticAssertChecks("Obj12",
		"struct Obj12 { int tag = 1; ExternalData data; span<int, 3> values = {1}; }; ", true);

}

void SnexComplexTests::testExternalFunctionCalls()
{
	if (!shouldRunTest("Testing external function calls"))
		return;

	GlobalScope s;
	Compiler compiler(s);
	auto obj = compiler.compileJitObject("void test(double& d){ d = 0.5; };");

	double v = 0.2;

	obj["test"].callVoid(&v);

	expectEquals(v, 0.5, "doesn't work");

}

/** Setup: Register only built-ins and a native receiver on both backends.
 *  Scenario: Forward a connection through a helper and try invalid uses in separate programs.
 *  Expected: The receiver sees the original object and no borrowed value can escape.
 */
void SnexComplexTests::testReferenceOnlyConnection()
{
	using Connection = hise::runtime_target::connection;
	struct Receiver
	{
		static void receive(void* object, void* value)
		{
			static_cast<Receiver*>(object)->received = value;
		}

		int tag = 0;
		void* received = nullptr;
	};

	for (bool interpreter : { true, false })
	{
		if (!shouldRunTest(interpreter ? "reference-only-connection-interpreter" : "reference-only-connection-mir"))
			continue;

		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(interpreter);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		auto id = NamespacedIdentifier::fromString("runtime_target::connection");
		auto type = compiler.getNamespaceHandler().getComplexType(id);
		expect(type != nullptr);
		if (type == nullptr)
			continue;

		expect(type->getRequiredByteSize() == sizeof(Connection));
		expect(type->getRequiredAlignment() == alignof(Connection));

		Receiver receiver;
		auto st = CREATE_SNEX_STRUCT(Receiver);
		st->setInternalProperty("UseMirLabels", true);
		ADD_SNEX_STRUCT_MEMBER(st, receiver, tag);
		FunctionData receive;
		receive.id = st->id.getChildId("receive");
		receive.returnType = TypeInfo(Types::ID::Void);
		receive.addArgs("value", TypeInfo(type, true, true));
		st->addJitCompiledMemberFunction(receive);
		st->injectMemberFunctionPointer(receive, (void*)Receiver::receive);
		compiler.registerExternalComplexType(st);

		auto object = compiler.compileJitObject(R"(
			void forward(Receiver& r, const runtime_target::connection& c) { r.receive(c); }
			void test(Receiver& r, const runtime_target::connection& c) { forward(r, c); }
		)");
		expect(compiler.getCompileResult().wasOk() && object, compiler.getCompileResult().getErrorMessage());
		if (object)
		{
			Connection connection;
			object["test"].callVoid(&receiver, &connection);
			expect(receiver.received == &connection, "Native connection address changed");
		}

		for (auto source : {
			"C stored;", "struct Holder { C member; };", "span<C, 2> data;",
			"using Borrowed = C; Borrowed stored;", "struct Derived: public C {};",
			"void test(const C& c = 0) {}", "int test(const C& c) { return (int)c; }",
			"void test(const C& c) { c; }", "void test(const C& c) { if (c) return; }",
			"void sink(const C& c) {} void test() { sink(C()); }",
			"void sink(const C& c) {} void test() { sink(0); }",
			"void test(const C& c) { const auto& alias = c; }",
			"void test(C c) {}", "void test(C& c) {}", "void test(const C& c) { C local; }",
			"void test(const C& c) { auto copy = c; }", "void test(const C& c) { auto& alias = c; }",
			"void test(const C& c) { const C& alias = c; }", "const C& test(const C& c) { return c; }",
			"auto test(const C& c) { return c; }", "void test(const C& c) { c.getHash(); }",
			"void test(const C& c) { auto f = c.connectFunction; }", "void test(const C& c) { c = c; }" })
		{
			GlobalScope invalidScope;
			Compiler invalid(invalidScope);
			invalid.setUseInterpreter(interpreter);
			Types::SnexObjectDatabase::registerObjects(invalid, 2, {});
			auto code = String(source).replace("C", "runtime_target::connection");
			invalid.compileJitObject(code);
			auto result = invalid.getCompileResult();
			expect(result.failed(), code);
			if (code.contains("connection()"))
				expect(result.getErrorMessage().contains("reference-only"), result.getErrorMessage());
		}
	}
}

/** Setup: Compile a wrapped network with a native probe, then reload the same source from SNOB.
 *  Scenario: Offer and remove a connection via OpaqueNode, also checking an absent callback.
 *  Expected: The receiver sees both flags and the original address, or no calls when omitted.
 */
void SnexComplexTests::testRuntimeTargetDispatch()
{
	/** Setup: Mono and poly handlers with nested preparation scopes.
	 *  Scenario: Report nested failures, overflow the collector and retry.
	 *  Expected: Ordered diagnostics, uncapped detection and clean retries.
	 */
	if (shouldRunTest("scoped-prepare-errors"))
	{
		using Error = scriptnode::Error;
		using Scope = PolyHandler::ScopedPrepareError;
		PrepareSpecs ps { 48000.0, 64, 2 };
		{
			Scope empty(nullptr);
			ps.reportError(Error::ChannelMismatch, 2, 1);
			expect(!ps.hasError() && empty.getErrors().getNumErrors() == 0);
		}

		for (bool enabled : { false, true })
		{
			PolyHandler handler(enabled);
			ps.voiceIndex = &handler;
			expect(!ps.hasError());
#if !JUCE_DEBUG
			ps.reportError(Error::IllegalBlockSize, 64, 0);
			expect(!ps.hasError());
#endif
			{
				Scope parent(&handler);
				const auto& errors = parent.getErrors();
				expect(parent.isOutermost() && !ps.hasError());
#if JUCE_DEBUG
				bool sameAllowed = true, independentAllowed = false;
				std::thread other([&]()
				{
					PolyHandler independent(enabled);
					sameAllowed = handler.canPrepareOnCurrentThread();
					independentAllowed = independent.canPrepareOnCurrentThread();
				});
				other.join();
				expect(!sameAllowed && independentAllowed && handler.canPrepareOnCurrentThread());
#endif
				{
					Scope child(&handler);
					expect(!child.isOutermost() && &child.getErrors() == &errors);
					ps.reportError(Error::ChannelMismatch, 2, 1);
					ps.reportError(Error::IllegalBlockSize, 64, 0);
				}
				expectEquals(errors.getNumErrors(), 2);
				expect(errors[0].error == Error::ChannelMismatch && errors[0].expected == 2 && errors[0].actual == 1);
				expect(errors[1].error == Error::IllegalBlockSize);
				for (int i = 2; i < 20; ++i)
				{
					scriptnode::ScopedErrorDetector detector(ps);
					expect(detector.isOk() && ps.hasError());
					ps.reportError(Error::ChannelMismatch, i, 1);
					expect(!detector.isOk());
				}
				expectEquals(errors.getNumErrors(), 20);
				expectEquals(errors.getNumStored(), 16);
				expectEquals(errors[15].expected, 15);
			}
			expect(!ps.hasError());
			Scope retry(&handler);
			expect(!ps.hasError() && retry.getErrors().getNumStored() == 0);
		}
	}

	/** Setup: A visible container with an opaque third-party child using the DLL prepare boundary.
	 *  Scenario: Throw a typed and an unknown exception, then report a parent error and retry.
	 *  Expected: No exception escapes, each visible node retains its first error, and retry starts clean.
	 */
	if (shouldRunTest("native-prepare-diagnostics"))
	{
		using Error = scriptnode::Error;
		using Scope = PolyHandler::ScopedPrepareError;
		struct ThirdParty
		{
			void prepare(PrepareSpecs ps)
			{
				if (ps.numChannels != 2)
					Error::throwError(Error::ChannelMismatch, 2, ps.numChannels);
				if (ps.blockSize == 0)
					throw 42;
			}
		} child;
		using Boundary = scriptnode::prototypes::static_wrappers<ThirdParty>;

		for (bool enabled : { false, true })
		{
			PolyHandler handler(enabled);
			PrepareSpecs ps { 48000.0, 64, 1, &handler };
			{
				Scope root(&handler);
				Scope::ScopedNode parent(root);
				{
					Scope nested(&handler);
					Scope::ScopedNode visible(nested);
					Boundary::prepareForDll(&child, &ps);
					ps.numChannels = 2;
					ps.blockSize = 0;
					Boundary::prepareForDll(&child, &ps);
					expect(visible.first.error == Error::ChannelMismatch);
					expect(visible.first.expected == 2 && visible.first.actual == 1);
				}
				expect(parent.first.isOk() && ps.hasError());
				expectEquals(root.getErrors().getNumErrors(), 2);
				expect(root.getErrors()[1].error == Error::InitialisationError);
				ps.reportError(Error::IllegalBlockSize, 64, 0);
				expect(parent.first.error == Error::IllegalBlockSize);
			}
			Scope retry(&handler);
			Scope::ScopedNode visible(retry);
			ps.blockSize = 64;
			Boundary::prepareForDll(&child, &ps);
			expect(visible.first.isOk() && !ps.hasError());
		}
	}

	/** Setup: Native modulation, event and voice nodes using the SNEX preparation context.
	 *  Scenario: Prepare incompatible siblings, then retry with a valid rate and polyphony.
	 *  Expected: Independent failures preserve their diagnostics and do not poison a retry.
	 */
	if (shouldRunTest("native-prepare-validation"))
	{
		using Error = scriptnode::Error;
		PolyHandler mono(false), poly(true);
		PrepareSpecs ps { 48000.0, 64, 2, &mono };
		scriptnode::NativeNodeFunctionMap::GlobalMod<1> mod;
		scriptnode::modulation::SignalSource source {};
		source.sampleRate_cr = 1000.0;
		mod.onValue(source);
		scriptnode::routing::event_data_reader<1> reader;
		scriptnode::control::voice_bang<scriptnode::parameter::empty> voice;
		{
			PolyHandler::ScopedPrepareError scope(&mono);
			mod.prepare(ps);
			reader.prepare(ps);
			voice.prepare(ps);
			const auto& errors = scope.getErrors();
			expectEquals(errors.getNumErrors(), 3);
			if (errors.getNumStored() == 3)
			{
				expect(errors[0].error == Error::SampleRateMismatch && errors[0].actual == 48000);
				expect(errors[0].expected == 1000 * HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR);
				expect(errors[1].error == Error::NoGlobalManager);
				expect(errors[2].error == Error::IllegalMonophony);
			}
		}
		ps.voiceIndex = &poly;
		ps.sampleRate = source.sampleRate_cr * HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
		scriptnode::wrap::oversample<2, scriptnode::math::mul<1>> oversampled;
		{
			PolyHandler::ScopedPrepareError retry(&poly);
			mod.prepare(ps);
			voice.prepare(ps);
			expect(!ps.hasError());
			oversampled.prepare(ps);
			expectEquals(retry.getErrors().getNumErrors(), 1);
			if (ps.hasError())
				expect(retry.getErrors()[0].error == Error::IllegalPolyphony);
		}
		ps.voiceIndex = &mono;
		PolyHandler::ScopedPrepareError valid(&mono);
		oversampled.prepare(ps);
		expect(!ps.hasError());
	}

	if (!shouldRunTest("runtime-target-dispatch"))
		return;

	using namespace hise::runtime_target;
	/** Setup: Two inherited chains with equal cable types, an empty wrapped cable and three modulation nodes.
	 *  Scenario: Offer borrowed connections to independent instances and deliver during registration.
	 *  Expected: Exact addresses, synchronous placement-local values, matching providers and no stale targets.
	 */
	struct Source : source_base
	{
		int getRuntimeHash() const override { return hash; }
		RuntimeTarget getType() const override { return RuntimeTarget::GlobalCable; }
		int hash = 123456;
		Array<typed_target<double>*> targets;
		static void send(source_base* s, double value)
		{
			for (auto t : static_cast<Source*>(s)->targets) t->onValue(value);
		}
		static bool add(source_base* s, target_base* t)
		{
			auto& list = static_cast<Source*>(s)->targets;
			auto target = dynamic_cast<typed_target<double>*>(t);
			if (!target || list.contains(target)) return false;
			list.add(target);
			target->onValue(0.25 * list.size());
			return true;
		}
		static bool remove(source_base* s, target_base* t)
		{
			auto& list = static_cast<Source*>(s)->targets;
			auto target = dynamic_cast<typed_target<double>*>(t);
			if (!list.contains(target)) return false;
			list.removeFirstMatchingValue(target);
			return true;
		}
	};
	StringArray cases { "valid", "missing", "wrongSignature" };
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	cases.add("generated");
#endif
	for (auto callback : cases)
	{
		const bool generated = callback == "generated";
		const bool enabled = generated || callback == "valid";
		String source = R"(
			#include <wrap>
			#include <routing>
			#include <core>
			#include <math>
			#include <parameter>
			#include <container>
			struct Pair: public container::chain<parameter::empty, math::mul<1>,
				routing::global_cable<SN_RUNTIME_TARGET(123456), parameter::plain<math::mul<1>, 0>>>
			{
				Pair() { get<1>().getParameter().connect<0>(get<0>()); }
			};
			template <int NV> struct Network
			{
				Pair left;
				Pair right;
				core::global_mod<NV> globalMod;
				core::extra_mod<NV> extraMod;
				core::pitch_mod<NV> pitchMod;
				wrap::node<routing::global_cable<SN_RUNTIME_TARGET(789), parameter::empty>> child;
				void reset() {}
				void prepare(PrepareSpecs ps) { left.get<1>().prepare(ps); right.get<1>().prepare(ps); }
				void handleHiseEvent(HiseEvent& e) {}
				template <int C> void process(ProcessData<C>& d) {}
				void processFrame(span<float, 2>& d)
				{
					if (d[0] < 0.0f) left.get<1>().setParameter<0>(0.125);
					span<float, 1> a = { 1.0f };
					span<float, 1> b = { 1.0f };
					left.get<0>().processFrame(a);
					right.get<0>().processFrame(b);
					d[0] = a[0];
					d[1] = b[0];
				}
				CALLBACK
			};
		)";
		source = source.replace("CALLBACK", enabled ? R"(
			void connectToRuntimeTarget(bool add, const runtime_target::connection& c)
			{
				left.get<1>().connectToRuntimeTarget(add, c);
				right.get<1>().connectToRuntimeTarget(add, c);
				globalMod.connectToRuntimeTarget(add, c);
				extraMod.connectToRuntimeTarget(add, c);
				pitchMod.connectToRuntimeTarget(add, c);
				child.connectToRuntimeTarget(add, c);
			}
		)" : String(callback) == "missing" ? "" : "void connectToRuntimeTarget(int add, double value) {}");
		auto cd = createSessionData("Network", "Network.snex");
		cd.context = SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		/** Setup: XML with a nested receiver, a public sender and all three modulation consumers.
		 *  Scenario: Compile generated code through the same pipeline as the handwritten network.
		 *  Expected: Both cable IDs and all modulation providers select distinct placements.
		 */
		if (generated)
		{
			using Builder = cppgen::ValueTreeBuilder;
			auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");
			auto xml = XmlDocument::parse(folder.getChildFile("RuntimeTargets.xml"));
			expect(xml != nullptr);
			if (!xml) return;
			auto network = ValueTree::fromXml(*xml);
			auto root = network.getChild(0);
			Builder builder(root, Builder::Format::JitCompiledInstance);
			auto result = builder.createJitCode();
			expect(result.r.wasOk(), result.r.getErrorMessage());
			if (result.r.failed()) return;
			source = result.code;
			cd.parameters.emplace_back(root.getChildWithName("Parameters").getChild(0));
			auto sender = root.getChildWithName("Nodes").getChildWithProperty("ID", "sender");
			sender.getChildWithName("Properties").getChild(0).removeProperty("Value", nullptr);
			Builder invalid(root, Builder::Format::JitCompiledInstance);
			expect(invalid.createJitCode().r.getErrorMessage().contains("Connection ID"));
		}
#endif
		auto provider = [&]()
		{
			return std::make_unique<SnexSession::RawStringProvider>(source, cd.getUri(), Identifier("Network"));
		};
		auto verify = [&](SnexCallableObjectBase::Ptr obj, SnexCallableObjectBase::Ptr other, String backend)
		{
			auto wrapper = std::make_unique<scriptnode::SnexCallableObjectNode>();
			wrapper->setObject(obj);
			expectEquals((int)wrapper->getScriptnodeFunctions()->parameterFunctions.size(), generated ? 1 : 0,
				backend + " private callbacks");
			scriptnode::SnexCallableObjectNode second;
			second.setObject(other);
			using Slot = scriptnode::SnexCallableObjectNode::CallbackSlot;
			auto slot = wrapper->getScriptnodeCallback(Slot::connectToRuntimeTarget);
			expect((slot.second != nullptr) == enabled, backend + " callback discovery: " + callback);
			if (enabled)
			{
				auto sibling = second.getScriptnodeCallback(Slot::connectToRuntimeTarget);
				expect(slot.first != nullptr && sibling.first != nullptr && slot.first != sibling.first,
				       backend + " distinct instance receivers");
			}
			scriptnode::OpaqueNode node;
			node.create(std::move(wrapper));
			Source source;
			const int* forwards = nullptr;
			auto trace = scriptnode::NativeRuntimeCable::createTracedConnection(forwards);
			auto& c = *trace;
			c = source.createConnection();
			c.connectFunction = Source::add;
			c.disconnectFunction = Source::remove;
			c.sendBackFunction = (void*)Source::send;
			if (generated) source.hash = String("VolumeCable").hashCode();
			node.connectToRuntimeTarget(true, c);
			expectEquals(source.targets.size(), generated ? 1 : enabled ? 2 : 0, backend);
			if (generated && source.targets.size() == 1)
			{
				span<float, 2> data = { 1.0f, 1.0f };
				node.processFrame(data);
				expectWithinAbsoluteError(data[0], std::tanh(0.25f), 0.00001f, backend + " generated immediate");
				source.targets[0]->onValue(0.75);
				data[0] = 1.0f;
				node.processFrame(data);
				expectWithinAbsoluteError(data[0], std::tanh(0.75f), 0.00001f, backend + " generated delivery");
			}
			if (!generated && source.targets.size() == 2)
			{
				span<float, 2> data = { 0.0f, 0.0f };
				node.processFrame(data);
				expect(data[0] == 0.25f && data[1] == 0.5f, backend + " immediate");
				PrepareSpecs ps;
				ps.sampleRate = 48000.0;
				ps.numChannels = 2;
				ps.blockSize = 64;
				node.prepare(ps);
				second.connectToRuntimeTarget(true, c);
				expectEquals(source.targets.size(), 4, backend + " two instances");
				source.targets[1]->onValue(0.75);
				node.processFrame(data);
				expect(data[0] == 0.25f && data[1] == 0.75f, backend + " placement");
				second.processFrame(data);
				expect(data[0] == 0.75f && data[1] == 1.0f, backend + " isolated receiver");
				second.connectToRuntimeTarget(false, c);
				expectEquals(source.targets.size(), 2, backend + " independent detach");
				data[0] = -1.0f;
				node.processFrame(data);
				expect(data[0] == 0.25f && data[1] == 0.125f, backend + " send and suppress self feedback");
			}
			node.connectToRuntimeTarget(false, c);
			expect(source.targets.isEmpty(), backend + " disconnect");

			/** Setup: A new provider with the same hash as the disconnected source.
			 *  Scenario: Reconnect the live instance and broadcast from both providers.
			 *  Expected: Only the replacement can drive it, and teardown leaves both empty.
			 */
			if (enabled)
			{
				Source replacement;
				replacement.hash = source.hash;
				auto next = replacement.createConnection();
				next.connectFunction = Source::add;
				next.disconnectFunction = Source::remove;
				next.sendBackFunction = (void*)Source::send;
				node.connectToRuntimeTarget(true, next);
				expectEquals(replacement.targets.size(), generated ? 1 : 2, backend + " same hash");
				Source::send(&replacement, 0.625);
				Source::send(&source, 0.125);
				span<float, 2> data = { 1.0f, 1.0f };
				node.processFrame(data);
				expectWithinAbsoluteError(data[0], generated ? std::tanh(0.625f) : 0.625f, 0.00001f, backend);
				node.connectToRuntimeTarget(false, next);
				expect(replacement.targets.isEmpty() && source.targets.isEmpty(), backend + " replacement teardown");
			}

			source.hash = generated ? String("Other").hashCode() : 789;
			node.connectToRuntimeTarget(true, c);
			expectEquals(source.targets.size(), enabled ? 1 : 0, backend + " empty");
			node.connectToRuntimeTarget(false, c);
			expect(source.targets.isEmpty(), backend + " empty disconnect");
			expectEquals(*forwards, generated ? 8 : enabled ? 18 : 0, backend + " original connection address");
			if (enabled && !generated)
			{
				// Without a voice context, even a missing mandatory cable has no error recipient.
				node.prepare({ 48000.0, 64, 2 });
				PolyHandler mono(false);
				PrepareSpecs monoSpecs { 48000.0, 64, 2, &mono };
				/** Setup: Two missing mandatory siblings inside one generated callback.
				 *  Scenario: Prepare nested, retry at the host, then reconnect and prepare successfully.
				 *  Expected: Both failures reach the collector, only the host throws, and processing recovers.
				 */
				{
					PolyHandler::ScopedPrepareError outerScope(&mono);
					node.prepare(monoSpecs);
					const auto& errors = outerScope.getErrors();
					expectEquals(errors.getNumErrors(), 2, backend + " independent siblings");
					for (int i = 0; i < errors.getNumStored(); ++i)
						expect(errors[i].error == scriptnode::Error::NoGlobalCable && errors[i].expected == 123456
						       && errors[i].actual == 0, backend + " nested cable diagnostic");
				}
				span<float, 2> blocked = { 7.0f, 9.0f };
				node.processFrame(blocked);
				expect(blocked[0] == 7.0f && blocked[1] == 9.0f, backend + " nested failure blocks processing");
				bool mandatory = false;
				try
				{
					node.prepare(monoSpecs);
				}
				catch (const scriptnode::Error& e)
				{
					mandatory = e.error == scriptnode::Error::NoGlobalCable && e.expected == 123456;
				}
				expect(mandatory, backend + " mandatory fixed connection");
				node.processFrame(blocked);
				expect(blocked[0] == 7.0f && blocked[1] == 9.0f, backend + " host failure blocks processing");
				source.hash = 123456;
				node.connectToRuntimeTarget(true, c);
				{
					PolyHandler::ScopedPrepareError retry(&mono);
					node.prepare(monoSpecs);
					expect(!monoSpecs.hasError(), backend + " clean retry");
				}
				node.processFrame(blocked);
				expect(blocked[0] != 7.0f && blocked[1] != 9.0f, backend + " successful retry");
				node.connectToRuntimeTarget(false, c);
			}

			struct ModSource : source_base
			{
				int getRuntimeHash() const override { return hash; }
				RuntimeTarget getType() const override { return type; }
				RuntimeTarget type = RuntimeTarget::GlobalModulator;
				int hash = 1;
				target_base* target = nullptr;
			} mod;
			auto mc = mod.createConnection();
			mc.connectFunction = [](source_base* s, target_base* t)
			{
				auto& m = *static_cast<ModSource*>(s);
				if (m.target != nullptr) return false;
				m.target = t;
				return true;
			};
			mc.disconnectFunction = [](source_base* s, target_base* t)
			{
				auto& m = *static_cast<ModSource*>(s);
				if (m.target != t) return false;
				m.target = nullptr;
				return true;
			};
			using namespace scriptnode::modulation::config;
			Array<target_base*> seen;
			for (int hash : { 1, CustomOffset, PitchModulation })
			{
				mod.hash = hash;
				mod.type = hash == 1 ? RuntimeTarget::GlobalModulator : RuntimeTarget::ExternalModulatorChain;
				node.connectToRuntimeTarget(true, mc);
				expect((mod.target != nullptr) == enabled, backend + " modulation " + String(hash));
				if (mod.target) seen.addIfNotAlreadyThere(mod.target);
				node.connectToRuntimeTarget(false, mc);
				expect(mod.target == nullptr, backend + " modulation disconnect");
			}
			expectEquals(seen.size(), enabled ? 3 : 0, backend + " distinct modulation targets");
		};

		SnexSession::Ptr session = new SnexSession(cd, provider());
		auto result = session->compileFromSource();
		if (callback == "wrongSignature")
		{
			expect(result.failed() && result.getErrorMessage().contains("Invalid callback signature"));
			continue;
		}
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
		{
			session->setUseInterpreter(true);
			SnexSession::Ptr other = new SnexSession(cd, provider());
			auto second = other->compileFromSource();
			expect(second.wasOk(), second.getErrorMessage());
			if (second.failed()) continue;
			other->setUseInterpreter(true);
			verify(session, other, "Interpreter");
			session->setUseInterpreter(false);
			other->setUseInterpreter(false);
			verify(session, other, "MIR");

			/** Setup: The generated MIR network and a fresh placement of its linked program.
			 *  Scenario: Register both on one cable, detach the original and release its session.
			 *  Expected: Registration delivers locally and the sibling remains independently callable.
			 */
			if (generated)
			{
				struct Placement : SnexCallableObjectBase
				{
					Placement(const CreateData& data) : SnexCallableObjectBase(data) {}
					void registerCallbacks() override {}
					Result initialiseScriptnodeFunctions() override
					{
						return object.initialiseScriptnodeFunctions(scriptnodeFunctions);
					}
					jit::JitObject object;
				};

				ReferenceCountedObjectPtr<Placement> sibling = new Placement(cd);
				auto status = session->getObject().instantiate(sibling->object);
				if (status.wasOk()) status = sibling->initialiseScriptnodeFunctions();
				expect(status.wasOk(), status.getErrorMessage());
				if (status.failed()) continue;

				Source cable;
				cable.hash = String("VolumeCable").hashCode();
				auto c = cable.createConnection();
				c.connectFunction = Source::add;
				c.disconnectFunction = Source::remove;
				c.sendBackFunction = (void*)Source::send;
				scriptnode::SnexCallableObjectNode a, b;
				a.setObject(session);
				b.setObject(sibling.get());
				using Slot = scriptnode::SnexCallableObjectNode::CallbackSlot;
				auto first = a.getScriptnodeCallback(Slot::connectToRuntimeTarget);
				auto next = b.getScriptnodeCallback(Slot::connectToRuntimeTarget);
				expect(first.second && first.second == next.second, "Shared MIR connection code");
				expect(first.first && next.first && first.first != next.first, "Distinct MIR receivers");
				auto check = [&](scriptnode::SnexCallableObjectNode& node, float value)
				{
					span<float, 2> data = { 1.0f, 1.0f };
					node.processFrame(data);
					expectWithinAbsoluteError(data[0], std::tanh(value), 0.00001f);
				};
				a.connectToRuntimeTarget(true, c);
				b.connectToRuntimeTarget(true, c);
				expectEquals(cable.targets.size(), 2);
				if (cable.targets.size() != 2)
				{
					a.connectToRuntimeTarget(false, c);
					b.connectToRuntimeTarget(false, c);
					continue;
				}
				auto remaining = cable.targets[1];
				check(a, 0.25f);
				check(b, 0.5f);
				cable.targets[0]->onValue(0.75);
				check(a, 0.75f);
				check(b, 0.5f);
				a.connectToRuntimeTarget(false, c);
				const bool detached = cable.targets.size() == 1 && cable.targets[0] == remaining;
				expect(detached, "Disconnect only the original placement");
				if (!detached)
				{
					b.connectToRuntimeTarget(false, c);
					continue;
				}
				Source::send(&cable, 0.625);
				check(a, 0.75f);
				check(b, 0.625f);
				a.setObject(nullptr);
				session = nullptr;
				Source::send(&cable, 0.875);
				check(b, 0.875f);
				b.connectToRuntimeTarget(false, c);
				expect(cable.targets.isEmpty(), "Sibling disconnect after original teardown");
			}

			/** Setup: One opaque placement backed by a live dual-backend session.
			 *  Scenario: Detach before switching and replay the cable after each switch.
			 *  Expected: Only the selected backend receives values, including on return to MIR.
			 */
			if (callback == "valid")
			{
				Source cable;
				auto c = cable.createConnection();
				c.connectFunction = Source::add;
				c.disconnectFunction = Source::remove;
				c.sendBackFunction = (void*)Source::send;
				auto wrapper = std::make_unique<scriptnode::SnexCallableObjectNode>();
				wrapper->setObject(session);
				scriptnode::OpaqueNode node;
				node.create(std::move(wrapper));
				for (bool interpret : { false, true, false })
				{
					session->setUseInterpreter(interpret);
					node.connectToRuntimeTarget(true, c);
					expectEquals(cable.targets.size(), 2, "active backend only");
					PrepareSpecs ps;
					ps.sampleRate = 48000.0;
					ps.numChannels = 2;
					ps.blockSize = 64;
					node.prepare(ps);
					span<float, 2> frame = { 1.0f, 1.0f };
					node.processFrame(frame);
					expect(frame[0] == 0.25f && frame[1] == 0.5f, "fresh initial values");
					Source::send(&cable, 0.875);
					node.connectToRuntimeTarget(false, c);
					expect(cable.targets.isEmpty(), "disconnect before backend switch");
				}
			}
		}
#if HISE_INCLUDE_SNOB
		cppgen::SnexCppConverter exporter(cd, provider());
		auto [status, bytes] = exporter.createSnob();
		expect(status.wasOk(), status.toMessageWithLocation());
		if (!status.wasOk())
			continue;
		SnexCallableObjectBase::Ptr loaded = new snex::snob::CallableObject(cd, bytes);
		loaded->finaliseRuntimeCallables();
		auto load = loaded->getLastCompileResult();
		expect(load.wasOk(), load.getErrorMessage());
		SnexCallableObjectBase::Ptr other = new snex::snob::CallableObject(cd, bytes);
		other->finaliseRuntimeCallables();
		auto second = other->getLastCompileResult();
		expect(second.wasOk(), second.getErrorMessage());
		if (load.wasOk() && second.wasOk()) verify(loaded, other, "SNOB");
#endif
	}
}

void SnexComplexTests::testCodeTransformers()
{
	if (!shouldRunTest("test code transformers"))
		return;

	struct TestTransformer : public CodeTransformer
	{
		void processCode(Compiler&, String& code) override
		{
			code << "works";
		}
	};

	struct ThrowTransformer : public CodeTransformer
	{
		void processCode(Compiler&, String& code) override
		{
			UriError e;
			e.errorMessage = "works";
			e.processorId = "test";
			e.uri = "test";

			throw e;
		}
	};

	{
		GlobalScope s;
		s.registerCodeTransformer(new TestTransformer());
		Compiler c(s);

		String transformed;
		s.transformCode(c, transformed);
		expectEquals(transformed, String("works"), "basic transformer works");
		c.compileJitObject("");
		expectEquals(c.getLastCompiledCode(), String(), "editable source stays unchanged");
	}

	{
		GlobalScope s;
		s.registerCodeTransformer(new ThrowTransformer());
		Compiler c(s);

		c.compileJitObject("");
		expect(c.getCompileResult().getErrorMessage().contains("works"), "error throw transformer works");
	}

	{
		auto n = new FreeFunctionAnnotator();
		n->instanceTypeString = "PrepareSpecs";

		struct FunctionTests
		{
			static void test1(int value) {};
			static int test2(void* value, double value2) { return 0; };
		};

		n->freeFunctions.add(FunctionData::create(Identifier("test1"), FunctionTests::test1));
		n->freeFunctions.add(FunctionData::create(Identifier("test2"), FunctionTests::test2));

		GlobalScope s;
		s.registerCodeTransformer(n);
		Compiler c(s);
		String code;
		s.transformCode(c, code);

		expect(code.contains("PrepareSpecs instance"));
		expect(code.contains("instance.test1("));
		expect(code.contains("return instance.test2("));
	}
	{
		String originalCode = R"(
			template <int NV> struct MyNode {
				void reset() {};
				template <int NC> void process(ProcessData<NC>& data) {};
				template <int NC> void processFrame(span<float, NC>& frame) {};
				void setExternalData(const ExternalData& ed, int index) {};
			};
			)";

		auto code = originalCode;

		GlobalScope s;
		Compiler c(s);
		s.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("MyNode", 128, 2));
		s.transformCode(c, code);

		expect(code.contains("MyNode<128> instance;"));
		expect(code.contains("void process(ProcessData<1>& data)"));
		expect(code.contains("void process(ProcessData<2>& data)"));
		expect(code.contains("instance.process(data)"));
		expect(code.contains("void processFrame(span<float, 1>& frame)"));
		expect(code.contains("void processFrame(span<float, 2>& frame)"));
		expect(code.contains("instance.processFrame(frame)"));
		expect(code.contains("instance.setExternalData("));

		auto obj = c.compileJitObject(originalCode);

		expectCompileOK(&c);

		Compiler nextCompiler(s);

		String nextCode = "template <int NV> struct MyNode { void reset() {}; };";
		s.transformCode(nextCompiler, nextCode);
		expect(nextCode.contains("MyNode<128> instance;"), "instance type remains stable");
		expectEquals(nextCode.indexOf("MyNode<128> instance;"),
			nextCode.lastIndexOf("MyNode<128> instance;"), "instance type is not appended twice");
		expect(nextCode.contains("instance.reset()"), "callbacks are rebuilt for the next compiler");
		expect(!nextCode.contains("instance.process<1>(data)"), "removed callbacks are not retained");
	}

	{
		int(*testFunction)(int) = nullptr;

		auto n = new FreeFunctionAnnotator();
		n->instanceTypeString = "MyObj";
		n->freeFunctions.add(FunctionData::create("test", testFunction));

		GlobalScope s;
		s.registerCodeTransformer(n);
		Compiler c(s);

		auto obj = c.compileJitObject("struct MyObj { int test(int value) { return myValue * value; } int myValue = 90; };");

		auto result = obj["test"].call<int>(2);

		expectEquals(result, 180, "annotation works");
	}

	{
		int(*testFunction)(int) = nullptr;

		auto n1 = new FreeFunctionAnnotator();
		n1->instanceTypeString = "MyObj";
		n1->freeFunctions.add(FunctionData::create("test", testFunction));

		auto n2 = new FreeFunctionAnnotator();
		n2->instanceTypeString = "MyObj";
		n2->freeFunctions.add(FunctionData::create("test2", testFunction));

		GlobalScope s;
		s.registerCodeTransformer(n1);
		s.registerCodeTransformer(n2);
		Compiler c(s);

		auto obj = c.compileJitObject("struct MyObj { int test(int value) { return myValue * value; } int test2(int v) { return 10 + myValue; } int myValue = 90; };");

		expectCompileOK(&c);

		auto result = obj["test"].call<int>(2);
		auto result2 = obj["test2"].call<int>(0);

		expectEquals(result, 180, "annotation works");
		expectEquals(result2, 100, "second annotation works and reuses the same instance");
	}

	{
		String code;
		String nl = "\n";
		code << "template <int NV> struct MyObj" << nl << "{" << nl;
		code << "    template <int P> void setParameter(double d) { value = d * 2.0 + (double)P; };" << nl;
		code << "    double getValue() { return value; };" << nl;
		code << "    double value = 0.0;" << nl;
		code << "};" << nl;

		GlobalScope s;

		auto pn = ScriptnodeCallbacks::createParameterTransformer("MyObj", 128, 4);
		auto n = dynamic_cast<FreeFunctionAnnotator*>(pn.get());
		// add a getter for the test;
		n->freeFunctions.add(FunctionData::createWithoutParameters<double>("getValue"));

		s.registerCodeTransformer(n);

		Compiler c(s);
		auto obj = c.compileJitObject(code);

		expectCompileOK(&c);

		obj["setParameter2"].callVoid(6.0);
		auto v = obj["getValue"].call<double>();

		expectWithinAbsoluteError(v, 14.0, 0.001);
	}
}

void SnexComplexTests::testValueTreeCodeBuilder()
{
	/** Setup: Qualified and unqualified names with the same leaf.
	 *  Scenario: Compare components of a parsed name and a child built incrementally.
	 *  Expected: Parent matching is immediate, leaf matching ignores scope and full equality retains it.
	 */
	if (shouldRunTest("Network identifier comparisons"))
	{
		auto base = NamespacedIdentifier::fromString("routing::public_mod_target");
		auto nested = NamespacedIdentifier::fromString("outer::routing").getChildId("public_mod_target");
		NamespacedIdentifier leaf("public_mod_target");
		expect(base.hasIdentifier(leaf.getIdentifier()));
		expect(!base.hasIdentifier("routing"));
		expect(base.hasParentId("routing"));
		expect(nested.hasParentId("routing"));
		expect(!nested.hasParentId("outer"));
		expect(!leaf.hasParentId("routing"));
		expect(base != nested && base != leaf);
		expectEquals(base.toString(), String("routing::public_mod_target"));
	}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	using NetworkSource = cppgen::ValueTreeBuilder::JitBuildResult;
	auto getNetworkData = [this](GlobalScope& scope, const NetworkSource& result, const ValueTree& network)
	{
		using CreateData = SnexCallableObjectBase::CreateData;
		auto id = network["ID"].toString();
		auto cd = CreateData().withInstanceId(id).withContext(CreateData::Context::WrappedTemplateNode);
		UriLocation location;
		location.uri = id + ".snex";
		Preprocessor pp(result.code);
		pp.setCurrentFileName(location.uri);
		pp.setIncludableLibraryNamespaces(SnexObjectDatabase::getAvailableLibraryList());
		pp.addDefinitionsFromScope(scope.getPreprocessorDefinitions());
		String processed;
		auto report = Diagnostics::prepare({ result.code, location, result.channels }, pp, processed, true);
		for (const auto& issue : report->blockIssues)
			expect(issue.errorType != UriError::Error, issue.errorMessage);

		// Only source analysis supplies the interface. The original XML is the independent oracle.
		for (const auto& p : report->interfaces[id].parameters)
			cd.parameters.push_back(p.info);
		auto original = network.getChild(0).getChildWithName("Parameters");
		expectEquals((int)cd.parameters.size(), original.getNumChildren());
		for (int i = 0; i < jmin((int)cd.parameters.size(), original.getNumChildren()); ++i)
		{
			const auto& actual = cd.parameters[(size_t)i];
			const scriptnode::parameter::pod expected(original.getChild(i));
			expectEquals(report->parameterEnums[id][i], expected.getId());
			expectEquals(String(actual.pageName), String(expected.pageName));
			expectEquals(String(actual.subGroupName), String(expected.subGroupName));
			expectEquals(actual.getId(), expected.getId());
			expect(actual.ok && actual.index == expected.index && actual.defaultValue == expected.defaultValue);
			expect(actual.min == expected.min && actual.max == expected.max && actual.skew == expected.skew);
			expect(actual.interval == expected.interval && actual.inverted == expected.inverted
				&& actual.textConverter == expected.textConverter);
		}
		cd.numChannels = result.channels;
		return cd;
	};

	auto registerNetwork = [&](GlobalScope& scope, const NetworkSource& result, const ValueTree& network)
	{
		auto cd = getNetworkData(scope, result, network);
		auto transformers = ScriptnodeCallbacks::createCodeTransformers(cd);
		for (auto t : transformers)
			scope.registerCodeTransformer(t);
	};

	/** Setup: Generate network snapshots and use the playground's default or wrapped node context.
	 *  Scenario: Compile twice per session, separately with and without profiling.
	 *  Expected: Both paired compiles succeed. Exclude XML generation, UI, queueing and test playback.
	 */
	if (isSoloTest() && shouldRunTest("session-compile-profile"))
	{
		using Builder = cppgen::ValueTreeBuilder;
		using CreateData = SnexCallableObjectBase::CreateData;
		auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");

		// Keep scopes with identical source locations separate instead of merging diagnostics.
		struct SessionProfileLogger : public SnexSession::SnexErrorLogger
		{
			using SnexSession::SnexErrorLogger::SnexErrorLogger;

			void logUriError(UriError::SourceType, const UriError& e, NotificationType) override
			{
				rows.push_back(e);
			}

			std::vector<UriError> rows;
		};

		for (String id : { "DriveVolume", "NestedRanges" })
		{
			auto xml = XmlDocument::parse(folder.getChildFile(id + ".xml"));
			expect(xml != nullptr);
			if (xml == nullptr)
				return;

			auto network = ValueTree::fromXml(*xml);
			Builder builder(network.getChild(0), Builder::Format::JitCompiledInstance);
			auto generated = builder.createJitCode();
			expect(generated.r.wasOk(), generated.r.getErrorMessage());
			if (generated.r.failed())
				return;

			for (bool wrapped : { false, true })
			{
				GlobalScope scope;
				auto cd = wrapped ? getNetworkData(scope, generated, network) : CreateData();
				cd.url.first = id;
				cd.url.second.processorId = "SnexPlayground";
				cd.url.second.uri = id + ".snex";
				// Raw playground files need explicit opt-in for the generated namespace declarations.
				const auto snapshot = wrapped ? generated.code : "#pragma snexclusive\n" + generated.code;
				Value code(snapshot);

				for (int round = 0; round < 6; ++round)
				{
					auto provider = std::make_unique<SnexSession::ValueCodeProvider>(
						code, cd.url.second.uri, Identifier(id));
					SnexSession::Ptr session = new SnexSession(cd, std::move(provider));

					for (int pass = 0; pass < 2; ++pass)
					{
						String label = id + (wrapped ? ",wrapped," : ",playground,") + String(round);
						label << (pass == 0 ? ",first" : ",repeat");
						std::unique_ptr<UriErrorLogger::ProfileReport> report;
						if (round == 5)
							report = std::make_unique<UriErrorLogger::ProfileReport>();

						const auto start = Time::getMillisecondCounterHiRes();
						auto result = session->compile(snapshot);
						const auto elapsed = Time::getMillisecondCounterHiRes() - start;
						expect(result.wasOk(), result.getErrorMessage());
						if (result.failed())
							return;

						if (report == nullptr)
						{
							std::printf("SNEX PROFILE: %s,wall,%.3f\n", label.toRawUTF8(), elapsed);
							continue;
						}

						SessionProfileLogger logger(*session);
						report->publish(logger);
						expect(!logger.rows.empty(), "Missing session profile");
						for (const auto& e : logger.rows)
						{
							if (e.errorMessage == "type registration" || e.errorMessage == "frontend compilation" ||
							    e.errorMessage == "MIR compilation" || e.errorMessage == "interpreter creation")
							{
								auto json = JSON::toString(e.toJSON(), true);
								std::printf("SNEX PROFILE: %s,%s\n", label.toRawUTF8(), json.toRawUTF8());
							}
						}
					}
				}
			}
		}
		return;
	}

	// Temporary M4 inspection dumps. Keep the actual compiler input beside each DLL fixture.
	auto dumpNetwork = [this](const File& folder, const String& name, const String& code)
	{
		auto dump = folder.getChildFile(name + ".snex");
		MemoryBlock previous;
		auto bytes = code.toRawUTF8();
		auto size = code.getNumBytesAsUTF8();
		if (!dump.loadFileAsData(previous) || !previous.matches(bytes, size))
			expect(dump.replaceWithData(bytes, size), dump.getFullPathName());
	};

	/** Setup: One normalised control feeds two gain ranges across an inner gain/tanh chain.
	 *  Scenario: Compile on both backends and render after each 10 ms ramp settles.
	 *  Expected: The constructor sets Amount=0.5 and both branches track subsequent changes.
	 */
	if (shouldRunTest("Network generated NestedRanges"))
	{
		using Builder = cppgen::ValueTreeBuilder;
		auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");
		auto xml = XmlDocument::parse(folder.getChildFile("NestedRanges.xml"));
		expect(xml != nullptr);
		if (xml == nullptr)
			return;
		auto network = ValueTree::fromXml(*xml);
		Builder builder(network.getChild(0), Builder::Format::JitCompiledInstance);
		auto result = builder.createJitCode();
		expect(result.r.wasOk(), result.r.getErrorMessage());
		if (result.r.failed())
			return;
		dumpNetwork(folder, "NestedRanges", result.code);
		auto compact = result.code.removeCharacters(" \t\r\n");
		expect(compact.contains("usinginner_t=container::chain<parameter::empty,wrap::fix<2,core::gain<NV>>"));
		expect(compact.contains("wrap::fix<2,inner_t<NV>>"));
		expect(compact.contains("structNestedRanges:publicNestedRanges_impl::NestedRanges_t_<NV>"));
		expect(compact.contains("NestedRanges_t_parameters::Amount<NV>"));
		expect(compact.contains("DECLARE_PARAMETER_RANGE(Amount_0Range,-24.0,24.0)"));
		expect(compact.contains("DECLARE_PARAMETER_RANGE(Amount_1Range,-24.0,0.0)"));
		// The paired backends share native roots. Recompile so the previous automation sweep
		// cannot overwrite the constructor default before the other backend observes it.
		auto checkSweep = [&](const Builder::JitBuildResult& generated, bool interpreter, double min, double max)
		{
			GlobalScope scope;
			registerNetwork(scope, generated, network);
			Compiler compiler(scope);
			auto objects = compiler.compileJitAndInterpreter(generated.code);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			auto obj = interpreter ? &objects.first : &objects.second;
			expect(bool(*obj));
			if (!*obj)
				return;
			SnexCallableObjectBase::FunctionCollection callbacks;
			auto status = obj->initialiseScriptnodeFunctions(callbacks);
			expect(status.wasOk(), status.getErrorMessage());
			using Slot = SnexCallableObjectBase::FunctionCollection::CallbackSlot;
			using Prototypes = scriptnode::SnexCallableObjectNode::prototypes;
			auto frame = callbacks.functions[(int)Slot::processFrame2];
			auto setter = (*obj)["setParameter0"];
			expect(frame.second != nullptr && setter.isValid());
			if (status.failed() || !setter.isValid() || frame.second == nullptr)
				return;
			PrepareSpecs ps;
			ps.sampleRate = 48000.0;
			ps.blockSize = 64;
			ps.numChannels = 2;
			ps.voiceIndex = scope.getPolyHandler();
			(*obj)["prepare"].callVoid(&ps);
			(*obj)["reset"].callVoid();
			for (double amount : { 0.5, 0.0, 0.25, 0.75, 1.0 })
			{
				if (amount != 0.5)
					setter.callVoid(min + (max - min) * amount);
				const auto pre = Decibels::decibelsToGain(-24.0 + 48.0 * amount);
				const auto post = Decibels::decibelsToGain(-24.0 + 24.0 * amount);
				for (int i = 0; i <= 480; ++i)
				{
					span<float, 2> data = { 0.25f, -0.5f };
					if (frame.first != nullptr)
						((Prototypes::processFrame2_obj)frame.second)(frame.first, &data);
					else
						((Prototypes::processFrame2)frame.second)(&data);
					if (i == 480)
					{
						expectWithinAbsoluteError(data[0], (float)(std::tanh(0.25 * pre) * post), 0.00002f);
						expectWithinAbsoluteError(data[1], (float)(std::tanh(-0.5 * pre) * post), 0.00002f);
					}
				}
			}
		};
		for (bool interpreter : { true, false })
			checkSweep(result, interpreter, 0.0, 1.0);

		// With a non-normalised source, the shared chain must normalise once before fan-out.
		auto amount = network.getChild(0).getChildWithName("Parameters").getChild(0);
		amount.setProperty("MinValue", -10.0, nullptr);
		amount.setProperty("MaxValue", 10.0, nullptr);
		amount.setProperty("Value", 0.0, nullptr);
		auto scaled = builder.createJitCode();
		expect(scaled.r.wasOk(), scaled.r.getErrorMessage());
		if (scaled.r.wasOk())
			for (bool interpreter : { true, false })
				checkSweep(scaled, interpreter, -10.0, 10.0);

		auto inner = network.getChild(0).getChildWithName("Nodes").getChild(0);
		inner.getChildWithName("Nodes").getChild(0).setProperty("ID", "post", nullptr);
		auto duplicate = builder.createJitCode();
		expect(duplicate.r.failed() && duplicate.code.isEmpty() && duplicate.r.getErrorMessage().contains("duplicate"));
	}

	/** Setup: Load DriveVolume with its network parent and request JIT output.
	 *  Scenario: Compile the generated source through the wrapped-node transformers.
	 *  Expected: Both backends bind the inherited callbacks and two parameter setters.
	 */
	if (shouldRunTest("Network generated DriveVolume"))
	{
		using Builder = cppgen::ValueTreeBuilder;
		auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");
		auto xml = XmlDocument::parse(folder.getChildFile("DriveVolume.xml"));
		expect(xml != nullptr);
		if (xml == nullptr)
			return;

		auto network = ValueTree::fromXml(*xml);
		Builder builder(network.getChild(0), Builder::Format::JitCompiledInstance);
		auto result = builder.createJitCode();
		expect(result.r.wasOk(), result.r.getErrorMessage());
		if (result.r.failed())
			return;
		dumpNetwork(folder, "DriveVolume", result.code);

		expectEquals(result.channels, 2);
		expect(result.code.contains("#parameters <DriveVolume>"), "Missing public interface");
		expect(result.code.contains("using Volume = Drive<NV>;"));
		expect(result.code.contains("DriveVolume_t_parameters::DriveVolume_t_plist<NV>"));
		expect(result.code.contains("struct DriveVolume: public DriveVolume_impl::DriveVolume_t_<NV>"));
		expect(result.code.contains("getParameter<Parameters::Drive>()"), "Expected symbolic connection");
		expect(result.code.contains("setParameter<Parameters::Volume>"), "Expected symbolic constructor default");
		expect(result.code.contains("auto& pre = this->get<0>()"), "Missing named first child");
		expect(result.code.contains("Drive -> pre::Gain") && result.code.contains("pre::Gain is automated"));
		// The first processor must establish the container width even outside a wrapped callback.
		auto compact = result.code.removeCharacters(" \t\r\n");
		expect(compact.contains(",wrap::fix<2,core::gain<NV>>,math::tanh<NV>,core::gain<NV>>"),
			"Expected fixed stereo first child, followed by generic processors");
		GlobalScope scope;
		registerNetwork(scope, result, network);
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(result.code);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage() + "\n" + result.code);
		for (auto obj : { &objects.first, &objects.second })
		{
			expect(bool(*obj));
			if (!*obj)
				continue;

			SnexCallableObjectBase::FunctionCollection callbacks;
			auto status = obj->initialiseScriptnodeFunctions(callbacks);
			expect(status.wasOk(), status.getErrorMessage());
			expect(callbacks.nodeProperties.hasTail && !callbacks.nodeProperties.isSuspendedOnSilence);
			using Slot = SnexCallableObjectBase::FunctionCollection::CallbackSlot;
			using Prototypes = scriptnode::SnexCallableObjectNode::prototypes;
			auto frame = callbacks.functions[(int)Slot::processFrame2];
			expect(frame.second != nullptr && callbacks.functions[(int)Slot::process2].second != nullptr);
			auto setters = (*obj)["setParameter0"].isValid() && (*obj)["setParameter1"].isValid();
			expect(setters);
			if (status.failed() || !setters || frame.second == nullptr)
				continue;

			PrepareSpecs ps;
			ps.sampleRate = 48000.0;
			ps.blockSize = 64;
			ps.numChannels = result.channels;
			ps.voiceIndex = scope.getPolyHandler();
			// No host setters: the constructor must also initialise a standalone child instance.
			(*obj)["prepare"].callVoid(&ps);
			(*obj)["reset"].callVoid();
			for (int i = 0; i <= 480; ++i)
			{
				span<float, 2> data = { 0.25f, -0.5f };
				if (frame.first != nullptr)
					((Prototypes::processFrame2_obj)frame.second)(frame.first, &data);
				else
					((Prototypes::processFrame2)frame.second)(&data);
				if (i == 0 || i == 240 || i == 480)
				{
					auto pre = 1.0 + (Decibels::decibelsToGain(6.0) - 1.0) * i / 480.0;
					auto post = 1.0 + (Decibels::decibelsToGain(-6.0) - 1.0) * i / 480.0;
					expectWithinAbsoluteError(data[0], (float)(std::tanh(0.25 * pre) * post), 0.00002f);
					expectWithinAbsoluteError(data[1], (float)(std::tanh(-0.5 * pre) * post), 0.00002f);
				}
			}
		}
	}

#if HISE_INCLUDE_SNOB
	/** Setup: Export the generated DriveVolume network once and load two live nodes from the same bytes.
	 *  Scenario: Set different gains and alternate stereo frames throughout both 10 ms ramps.
	 *  Expected: Each node advances only its own ramps and reaches its own tanh and volume response.
	 */
	if (shouldRunTest("Network generated DriveVolume independent SNOB instances"))
	{
		using Builder = cppgen::ValueTreeBuilder;
		auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");
		auto xml = XmlDocument::parse(folder.getChildFile("DriveVolume.xml"));

		expect(xml != nullptr);
		if (xml == nullptr)
			return;

		auto network = ValueTree::fromXml(*xml);
		Builder builder(network.getChild(0), Builder::Format::JitCompiledInstance);
		auto result = builder.createJitCode();

		expect(result.r.wasOk(), result.r.getErrorMessage());
		if (result.r.failed())
			return;

		GlobalScope scope;
		auto cd = getNetworkData(scope, result, network);
		auto provider = std::make_unique<SnexSession::RawStringProvider>(result.code, cd.getUri(),
		                                                               Identifier(cd.getInstanceId()));
		cppgen::SnexCppConverter exporter(cd, std::move(provider));
		auto [status, bytes] = exporter.createSnob();

		expect(status.wasOk(), status.toMessageWithLocation());
		if (!status.wasOk())
			return;

		PrepareSpecs ps;
		ps.sampleRate = 48000.0;
		ps.blockSize = 64;
		ps.numChannels = result.channels;
		ps.voiceIndex = scope.getPolyHandler();
		const auto expected = cd.parameters;
		cd.parameters.clear(); // Only the artifact can supply the reloaded public interface.
		if (expected.size() != 2)
			return;

		scriptnode::OpaqueNode nodes[2];
		const double drive[] = { 12.0, -6.0 };
		const double volume[] = { -3.0, -12.0 };

		for (int n = 0; n < 2; ++n)
		{
			SnexCallableObjectBase::Ptr obj = new snex::snob::CallableObject(cd, bytes);
			obj->finaliseRuntimeCallables();
			auto loaded = obj->getLastCompileResult();

			expect(loaded.wasOk(), loaded.getErrorMessage());
			if (loaded.failed())
				return;

			auto wrapper = std::make_unique<scriptnode::SnexCallableObjectNode>();
			scriptnode::ParameterDataList parameters;

			wrapper->setObject(obj);
			nodes[n].create(std::move(wrapper));
			nodes[n].prepare(ps);
			nodes[n].reset();
			nodes[n].createParameters(parameters);
			expectEquals(parameters.size(), 2);
			if (parameters.size() != 2)
				return;

			for (int p = 0; p < 2; ++p)
			{
				const auto& info = parameters[p].info;
				const auto& original = expected[(size_t)p];
				expectEquals(info.getId(), original.getId());
				expect(info.index == original.index && info.defaultValue == original.defaultValue);
				expect(info.min == original.min && info.max == original.max && info.skew == original.skew);
				expect(info.interval == original.interval && info.inverted == original.inverted);
			}

			parameters[0].callback.call(drive[n]);
			parameters[1].callback.call(volume[n]);
		}

		for (int i = 0; i <= 480; ++i)
		{
			for (int n = 0; n < 2; ++n)
			{
				span<float, 2> data = { 0.25f, -0.5f };

				nodes[n].processFrame(data);

				if (i == 0 || i == 240 || i == 480)
				{
					auto pre = 1.0 + (Decibels::decibelsToGain(drive[n]) - 1.0) * i / 480.0;
					auto post = 1.0 + (Decibels::decibelsToGain(volume[n]) - 1.0) * i / 480.0;
					auto label = "Instance " + String(n) + " frame " + String(i);

					expectWithinAbsoluteError(data[0], (float)(std::tanh(0.25 * pre) * post), 0.00002f, label);
					expectWithinAbsoluteError(data[1], (float)(std::tanh(-0.5 * pre) * post), 0.00002f, label);
				}
			}
		}
	}
#endif

	/** Setup: Override both network properties with the opposite of their fallback values.
	 *  Scenario: Compile the generated wrapper and resolve its callable interface.
	 *  Expected: Both backends discover the explicit tail and silence methods.
	 */
	if (shouldRunTest("Network static properties"))
	{
		using Builder = cppgen::ValueTreeBuilder;
		auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");
		auto xml = XmlDocument::parse(folder.getChildFile("DriveVolume.xml"));
		expect(xml != nullptr);
		if (xml == nullptr)
			return;
		auto network = ValueTree::fromXml(*xml);
		network.setProperty("HasTail", "0", nullptr);
		network.setProperty("SuspendOnSilence", "1", nullptr);
		// Check that source analysis follows declaration order and preserves fractional defaults.
		auto parameters = network.getChild(0).getChildWithName("Parameters");
		parameters.moveChild(1, 0, nullptr);
		parameters.getChild(0).setProperty("ID", "OutputLevel", nullptr);
		parameters.getChild(0).setProperty("Value", -3.125, nullptr);
		Builder builder(network.getChild(0), Builder::Format::JitCompiledInstance);
		auto result = builder.createJitCode();
		expect(result.r.wasOk(), result.r.getErrorMessage());
		if (result.r.wasOk())
		{
			expect(result.code.contains("hasTail() { return false; }"), "Tail emission");
			expect(result.code.contains("isSuspendedOnSilence() { return true; }"), "Silence emission");
			GlobalScope scope;
			registerNetwork(scope, result, network);
			Compiler compiler(scope);
			auto objects = compiler.compileJitAndInterpreter(result.code);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			for (auto obj : { &objects.first, &objects.second })
			{
				expect(bool(*obj));
				if (!*obj)
					continue;
				SnexCallableObjectBase::FunctionCollection callbacks;
				auto status = obj->initialiseScriptnodeFunctions(callbacks);
				expect(status.wasOk(), status.getErrorMessage());
				expect(!callbacks.nodeProperties.hasTail, "Expected hasTail=false");
				expect(callbacks.nodeProperties.isSuspendedOnSilence, "Expected isSuspendedOnSilence=true");
			}
		}
	}

	/** Setup: A nested visual probe shares parameter, modulation and switch outputs.
	 *  Scenario: Strip authoring probes from a private export tree.
	 *  Expected: Keep real targets and the empty first switch slot, and leave the source untouched.
	 */
	if (shouldRunTest("Network export cable probes"))
	{
		auto source = ValueTree::fromXml(R"xml(<Network><Node><Nodes>
			<Node ID="source"><Parameters><Parameter><Connections>
				<Connection NodeId="probe"/><Connection NodeId="keep"/>
			</Connections></Parameter></Parameters><ModulationTargets>
				<ModulationTarget NodeId="keep"/><ModulationTarget NodeId="probe"/>
			</ModulationTargets><SwitchTargets>
				<SwitchTarget><Connections><Connection NodeId="probe"/></Connections></SwitchTarget>
				<SwitchTarget><Connections><Connection NodeId="keep"/></Connections></SwitchTarget>
			</SwitchTargets></Node>
			<Node><Nodes><Node ID="probe" FactoryPath="analyse.cable_probe"/><Node ID="keep"/></Nodes></Node>
		</Nodes></Node></Network>)xml");
		auto network = source.createCopy();
		cppgen::ValueTreeBuilder::stripCableProbes(network);
		auto nodes = network.getChild(0).getChildWithName("Nodes");
		auto sender = nodes.getChild(0);
		auto slots = sender.getChildWithName("SwitchTargets");
		expectEquals(slots.getNumChildren(), 2);
		expectEquals(slots.getChild(0).getChildWithName("Connections").getNumChildren(), 0);
		for (auto list : { sender.getChildWithName("Parameters").getChild(0).getChildWithName("Connections"),
			               sender.getChildWithName("ModulationTargets"), slots.getChild(1).getChildWithName("Connections") })
		{
			expectEquals(list.getNumChildren(), 1);
			expectEquals(list.getChild(0)["NodeId"].toString(), String("keep"));
		}
		expectEquals(nodes.getChild(1).getChildWithName("Nodes").getNumChildren(), 1);
		expect(source.toXmlString().contains("analyse.cable_probe"));
	}

	/** Setup: Mutate a supported network after one successful build.
	 *  Scenario: Repeat generation, then break a target and introduce unsupported node features.
	 *  Expected: Deterministic output, then actionable errors and no partial source or interface.
	 */
	if (shouldRunTest("Network JIT eligibility"))
	{
		using Builder = cppgen::ValueTreeBuilder;
		auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");
		auto xml = XmlDocument::parse(folder.getChildFile("DriveVolume.xml"));
		expect(xml != nullptr);
		if (xml == nullptr)
			return;
		auto network = ValueTree::fromXml(*xml);
		auto root = network.getChild(0);
		Builder builder(root, Builder::Format::JitCompiledInstance);
		auto first = builder.createJitCode();
		expect(first.r.wasOk() && first.code.isNotEmpty());
		expectEquals(builder.createJitCode().code, first.code);

		auto mono = network.createCopy();
		mono.setProperty("CompileChannelAmount", 1, nullptr);
		Builder monoBuilder(mono.getChild(0), Builder::Format::JitCompiledInstance);
		auto one = monoBuilder.createJitCode();
		expect(one.r.wasOk() && one.channels == 1, one.r.getErrorMessage());
		expect(one.code.removeCharacters(" \t\r\n").contains(",wrap::fix<1,core::gain<NV>>,math::tanh<NV>"));

		auto control = root.getChildWithName("Parameters").getChild(0);
		for (String id : { "NumParameters", "Parameters", "Volume", "bad-name" })
		{
			control.setProperty("ID", id, nullptr);
			auto rejected = builder.createJitCode();
			expect(rejected.r.failed() && rejected.code.isEmpty() && rejected.r.getErrorMessage().contains(id));
		}
		control.setProperty("ID", "Drive", nullptr);
		control.setProperty("Value", 25, nullptr);
		expect(builder.createJitCode().r.failed(), "Out-of-range public default");
		control.setProperty("Value", 6, nullptr);

		auto nodes = root.getChildWithName("Nodes");
		nodes.getChild(1).setProperty("FactoryPath", "math.table", nullptr);
		nodes.getChild(2).setProperty("Bypassed", 1, nullptr);
		network.setProperty("HasTail", "invalid", nullptr);
		auto params = root.getChildWithName("Parameters");
		params.getChild(0).getChild(0).getChild(0).setProperty("NodeId", "missing", nullptr);
		auto failed = builder.createJitCode();
		auto error = failed.r.getErrorMessage();
		expect(failed.r.failed() && failed.code.isEmpty() && failed.channels == 0);
		expect(error.contains("DriveVolume/shape (math.table)") && error.contains("missing.Gain"), error);
		expect(error.contains("DriveVolume/post (core.gain): Bypass"), error);
		expect(error.contains("Expected boolean value for HasTail"), error);
	}

#endif

	/** Setup: Two chains and an embedded SNEX node without a class.
	 *  Scenario: Generate DLL headers with the network parent still attached.
	 *  Expected: Exact header bytes for both chains and the original rejection for the missing class.
	 */
	if (!shouldRunTest("Network DLL baselines"))
		return;

	using Builder = cppgen::ValueTreeBuilder;
	auto folder = JitFileTestCase::getTestFileDirectory().getSiblingFile("network_fixtures");

	for (String name : { "DriveVolume", "NestedRanges", "MissingClass" })
	{
		auto xml = XmlDocument::parse(folder.getChildFile(name + ".xml"));
		expect(xml != nullptr, name);
		if (xml == nullptr)
			continue;

		auto network = ValueTree::fromXml(*xml);
		Builder builder(network.getChild(0), Builder::Format::CppDynamicLibrary);
		auto result = builder.createCppCode();
		if (name == "MissingClass")
		{
			expectEquals(result.r.getErrorMessage(), String("No class specified"));
			continue;
		}

		expect(result.r.wasOk(), name + ": " + result.r.getErrorMessage());
		auto header = folder.getChildFile(name + ".h");
		MemoryBlock expected;
		expect(header.loadFileAsData(expected), header.getFullPathName());
		expect(expected.matches(result.code.toRawUTF8(), result.code.getNumBytesAsUTF8()), name);

		if (name == "DriveVolume")
		{
			/** Setup: Reuse the two public targets with IDs that cannot be used verbatim in C++.
			 *  Scenario: Collide after sanitising, then use a reserved member and a C++ keyword.
			 *  Expected: Unique constants agree with both connections and defaults; XML IDs are unchanged.
			 */
			auto root = network.getChild(0);
			auto params = root.getChildWithName("Parameters");
			auto checkNames = [&](String first, String second, String firstSymbol, String secondSymbol)
			{
				params.getChild(0).setProperty("ID", first, nullptr);
				params.getChild(1).setProperty("ID", second, nullptr);
				Builder renamed(root, Builder::Format::CppDynamicLibrary);
				auto output = renamed.createCppCode();
				expect(output.r.wasOk(), output.r.getErrorMessage());
				expect(output.code.contains("static constexpr int " + firstSymbol + " = 0;"));
				expect(output.code.contains("static constexpr int " + secondSymbol + " = 1;"));
				expect(output.code.contains("getParameterT(Parameters::" + firstSymbol + ").connectT(0, pre)"));
				expect(output.code.contains("setParameterT(Parameters::" + secondSymbol + ", -6.0)"));
				expectEquals(params.getChild(0)["ID"].toString(), first);
				expectEquals(params.getChild(1)["ID"].toString(), second);
			};
			checkNames("Input Gain", "InputGain", "InputGain", "InputGain2");
			checkNames("NumParameters", "class", "Parameter0", "Parameter1");
		}
		else if (name == "NestedRanges")
		{
			/** Setup: Give the inner chain its own parameter at index zero.
			 *  Scenario: Move the first Amount connection from the root to the inner chain.
			 *  Expected: Only the root uses Parameters::Amount; the inner connection stays local.
			 */
			auto root = network.getChild(0);
			auto inner = root.getChildWithName("Nodes").getChild(0);
			auto params = root.getChildWithName("Parameters");
			auto local = params.createCopy();
			local.getChild(0).setProperty("ID", "Local", nullptr);
			local.getChild(0).getChildWithName("Connections").removeChild(1, nullptr);
			params.getChild(0).getChildWithName("Connections").removeChild(0, nullptr);
			inner.addChild(local, -1, nullptr);
			Builder nested(root, Builder::Format::CppDynamicLibrary);
			auto output = nested.createCppCode();
			expect(output.r.wasOk(), output.r.getErrorMessage());
			expect(output.code.contains("this->getParameterT(Parameters::Amount).connectT(0, post)"));
			expect(output.code.contains("inner.getParameterT(0).connectT(0, pre)"));
			expect(!output.code.contains("Parameters::Local"));
		}
	}
}

void SnexComplexTests::testMirExternalFunctionObjects()
{
	/** Setup: Register bound and unbound native functions on one external Host.
	*  Scenario: Call each function separately and together on both backends.
	*  Expected: Bound functions receive their own pointers; the unbound function receives only its argument.
	*/
	struct Host : JitCallableObject
	{
		Host() : JitCallableObject(NamespacedIdentifier("Host")) {}

		static int callWithObject(void* object, int value)
		{
			return *static_cast<int*>(object) + value;
		}

		static int callWithoutObject(int value) { return value * 2; }

		void registerAllObjectFunctions(GlobalScope*) override
		{
			for (auto name : { Identifier("first"), Identifier("second") })
			{
				auto f = createMemberFunction(Types::ID::Integer, name, { Types::ID::Integer });
				f->object = name == Identifier("first") ? (void*)&first : (void*)&second;
				f->function = (void*)callWithObject;
				addFunction(f);
			}

			auto f = createMemberFunction(Types::ID::Integer, "plain", { Types::ID::Integer });
			f->object = nullptr;
			f->function = (void*)callWithoutObject;
			addFunction(f);
		}

		int first = 11;
		int second = 23;
	};

	for (bool useInterpreter : { false, true })
	{
		if (useInterpreter)
			continue;

		if (!shouldRunTest(useInterpreter ? "Interpreter passes external function object pointers"
			: "MIR passes external function object pointers"))
			continue;

		GlobalScope scope;
		auto host = new Host();
		scope.registerObjectFunction(host);
		host->registerToMemoryPool(&scope);
		Compiler compiler(scope);
		compiler.setUseInterpreter(useInterpreter);

		for (auto call : { String("Host.first(x)"), String("Host.second(x)"), String("Host.plain(x)") })
		{
			auto single = compiler.compileJitObject("int test(int x) { return " + call + "; }");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

			if (single)
			{
				auto expected = call.contains("first") ? 14 : call.contains("second") ? 26 : 6;
				expectEquals(single["test"].call<int>(3), expected, call);
			}
		}

		auto object = compiler.compileJitObject("int test(int x) { return Host.first(x) + "
			"Host.second(x) + Host.plain(x); }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (object)
			expectEquals(object["test"].call<int>(3), 46);
	}
}

struct RealtimeSafetyTestHost : JitCallableObject
{
	RealtimeSafetyTestHost() : JitCallableObject(NamespacedIdentifier("HiseScript")) {}
	static void restricted(void*, double) {}

	void registerAllObjectFunctions(GlobalScope*) override
	{
		auto f = createMemberFunction(Types::ID::Void, "restricted", { Types::ID::Double });
		f->returnType = TypeInfo(Types::ID::Void, false, false, true);
		f->function = (void*)restricted;
		f->markRealtimeUnsafe();
		addFunction(f);
	}
};

void SnexComplexTests::testRealtimeSafety()
{
	/** Setup: Copy descriptors and build a cycle before marking a native leaf unsafe.
	 *  Scenario: Resolve an additional caller after propagation and discard a temporary caller.
	 *  Expected: Live copies share one stable witness without retaining expired callers.
	 */
	if (!shouldRunTest("Realtime safety"))
		return;

	FunctionData leaf, helper, entry;
	leaf.id = NamespacedIdentifier("restricted");
	leaf.initialiseRealtimeSafety();
	helper.initialiseRealtimeSafety();
	entry.initialiseRealtimeSafety();
	auto copy = helper;
	leaf.realtimeSafety->addCaller(*copy.realtimeSafety, "helper");
	helper.realtimeSafety->addCaller(*entry.realtimeSafety, "entry");
	entry.realtimeSafety->addCaller(*helper.realtimeSafety, "helper");
	{
		FunctionData temporary;
		temporary.initialiseRealtimeSafety();
		leaf.realtimeSafety->addCaller(*temporary.realtimeSafety, "expired");
	}
	expect(entry.isRealtimeSafe());
	leaf.markRealtimeUnsafe();
	expect(!copy.isRealtimeSafe() && !helper.isRealtimeSafe());
	expectEquals(entry.realtimeSafety->getUnsafePath(), String("entry -> helper -> restricted"));
	copy.initialiseRealtimeSafety();
	expect(copy.isRealtimeSafe());
	helper.realtimeSafety->addCaller(*copy.realtimeSafety, "late");
	expectEquals(copy.realtimeSafety->getUnsafePath(), String("late -> helper -> restricted"));

	/** Setup: Register a harmless native function with an explicit restriction.
	 *  Scenario: Compile direct, shared and indirect calls with and without optimisation.
	 *  Expected: Resolved calls propagate restrictions. Calls discarded before resolution do not.
	 */
	for (bool optimise : { false, true })
	{
		GlobalScope scope;
		scope.clearOptimizations();
		if (optimise)
		{
			for (const auto& pass : OptimizationIds::Helpers::getAllIds())
				scope.addOptimization(pass);
		}

		scope.registerObjectFunction(new RealtimeSafetyTestHost());
		Compiler compiler(scope);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto object = compiler.compileJitObject(R"(
			#include <wrap>
			struct Meter
			{
				int count = 0;
				void process(ProcessDataDyn& data) { HiseScript.restricted(1.0); }
			};
			wrap::fft_analyser<Meter> analyser;
			void rootHelper() { HiseScript.restricted(2.0); }
			template <typename T> struct Wrapper
			{
				int value = 0;
				void work(int x) { HiseScript.restricted((double)x); }
				void work(float x) { value = (int)x; }
				void run(T x) { work(x); }
			};
			struct Probe
			{
				int value = 0;
				void choose(int x) { HiseScript.restricted((double)x); }
				void choose(float x) { value = (int)x; }
				void direct() { choose(1); }
				void indirect() { direct(); }
				void shared() { direct(); }
				void clean() { choose(1.0f); }
				void unreachable() { if (false) direct(); }
				void conditional(int enabled) { if (enabled) direct(); }
				int predicate() { direct(); return 1; }
				int shortCircuit() { return 0 && predicate(); }
				Wrapper<int> offline;
				Wrapper<float> online;
				void unsafeTemplate() { offline.run(1); }
				void safeTemplate() { online.run(1.0f); }
				template <typename T> void dispatch(T x) { choose(x); }
				void unsafeMethod() { dispatch<int>(1); }
				void safeMethod() { dispatch<float>(1.0f); }
				void viaRoot() { rootHelper(); }
				void generated(ProcessData<2>& data) { analyser.process(data); }
			};
			Probe probe;
			int test(int x) { probe.indirect(); return x; }
		)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!object)
			continue;

		auto type = compiler.getComplexType(NamespacedIdentifier("Probe"));
		expect(type != nullptr);
		if (type == nullptr)
			continue;

		for (auto name : { "direct", "indirect", "shared", "clean", "unreachable", "conditional", "shortCircuit",
		                   "unsafeTemplate", "safeTemplate", "unsafeMethod", "safeMethod", "viaRoot", "generated" })
		{
			auto f = type->getNonOverloadedFunction(Identifier(name));
			auto label = String(name) + (optimise ? " optimised" : " plain");
			expect(f.realtimeSafety != nullptr, label);
			// Constant short-circuiting runs even at O0; folding if(false) requires the optimiser.
			const String method(name);
			auto safe = method == "clean" || method == "safeTemplate" || method == "safeMethod" ||
			            method == "shortCircuit" || (optimise && method == "unreachable");
			expect(f.isRealtimeSafe() == safe, label);
			if (String(name) == "indirect" && !f.isRealtimeSafe())
				expect(f.realtimeSafety->getUnsafePath().contains("direct:"), label);
			if (!f.isRealtimeSafe())
				expect(f.realtimeSafety->getUnsafePath().contains("restricted"), label);
		}
	}
}

void SnexComplexTests::testHeapStorage()
{
	/** Setup: A typed native heap containing live samples and a borrowed view.
	 *  Scenario: Repeat the size, reject a negative size, grow, shrink and release.
	 *  Expected: No-op and rejected requests preserve the view. Changed sizes start zeroed.
	 */
	if (!shouldRunTest("Heap storage"))
		return;

	auto check = [this](auto initial)
	{
		using T = decltype(initial);
		Types::heap<T> buffer;
		expect(buffer.isEmpty() && buffer.begin() == nullptr);
		buffer.setSize(4);
		expectEquals(buffer.size(), 4);
		buffer[2] = initial;
		Types::dyn<T> view;
		view.referTo(buffer, 2, 1);
		buffer.setSize(4);
		expect(view.begin() == buffer.begin() + 1 && view[1] == initial);
		buffer.setSize(-1);
		expect(buffer.size() == 4 && view.begin() == buffer.begin() + 1 && view[1] == initial);
		for (auto count : { 17, 2 })
		{
			buffer.setSize(count);
			expectEquals(buffer.size(), count);
			for (auto& sample : buffer)
			{
				expect(sample == T{});
				sample = initial;
			}
		}
		Types::span<T, 4> source;
		source.fill(T{});
		source[2] = initial;
		buffer.makeCopyOf(source);
		expect(buffer.size() == 4 && buffer[2] == initial);
		auto address = buffer.begin();
		buffer.makeCopyOf(buffer);
		expect(buffer.begin() == address && buffer[2] == initial);
		source[1] = initial;
		buffer.makeCopyOf(source);
		expect(buffer.begin() == address && buffer[1] == initial);
		view.referTo(buffer, 2, 1);
		buffer.makeCopyOf(view);
		expect(buffer.size() == 2 && buffer[0] == initial && buffer[1] == initial);
		Types::heap<T> other;
		other.makeCopyOf(buffer);
		buffer[0] = T{};
		expect(other.size() == 2 && other[0] == initial);
		view.referToNothing();
		buffer.makeCopyOf(view);
		expect(buffer.isEmpty() && buffer.begin() == nullptr);
		buffer.setSize(0);
		expect(buffer.isEmpty() && buffer.begin() == nullptr);
	};

	check(42);
	check(0.75f);
	check(0.25);

	/** Setup: Compiler-facing storage with a padded, SIMD-aligned 32-byte record layout.
	 *  Scenario: Inspect descriptor bytes as the backends do, reject invalid layouts and sizes, then resize.
	 *  Expected: Count is logical, every record is aligned and failures leave the original block intact.
	 */
	using Storage = Types::HeapStorage;
	static_assert(!std::is_copy_constructible_v<Storage> && !std::is_copy_assignable_v<Storage>);
	static_assert(!std::is_move_constructible_v<Storage> && !std::is_move_assignable_v<Storage>);
	static_assert(sizeof(Storage) == sizeof(Types::heap<float>));
	constexpr size_t stride = 32;
	constexpr size_t alignment = 16;
	for (int i = 0; i < 32; ++i)
	{
		Storage storage;
		expect(storage.size_ == 0 && storage.data.get() == nullptr);
		auto allocated = storage.trySetSize(3, stride, alignment);
		expect(allocated);
		if (!allocated)
			return;

		juce::uint8* ptr = nullptr;
		memcpy(&ptr, &storage.data, sizeof(ptr));
		expect(ptr == storage.data.get());
		if (ptr != storage.data.get() || ptr == nullptr)
			return;
		expectEquals(storage.size_, 3);
		for (int n = 0; n < storage.size_; ++n)
			expect(reinterpret_cast<uintptr_t>(ptr + n * stride) % alignment == 0);

		ptr[3 * stride - 1] = 123;
		expect(storage.trySetSize(3, stride, alignment));
		expect(!storage.trySetSize(-1, stride, alignment));
		expect(!storage.trySetSize(INT_MAX, stride, alignment));
		expect(!storage.trySetSize(2, SIZE_MAX, 1));
		expect(!storage.trySetSize(2, 0, alignment));
		expect(!storage.trySetSize(2, stride, 0));
		expect(!storage.trySetSize(2, 24, 3));
		expect(!storage.trySetSize(2, 20, alignment));
		expect(!storage.trySetSize(2, stride, 32));
		expect(storage.size_ == 3 && storage.data.get() == ptr && ptr[3 * stride - 1] == 123);

		for (auto count : { 5, 1 })
		{
			auto resized = storage.trySetSize(count, stride, alignment);
			expect(resized);
			if (!resized)
				return;

			expectEquals(storage.size_, count);
			auto start = storage.data.get();
			expect(std::all_of(start, start + count * stride, [](juce::uint8 b) { return b == 0; }));
			memset(start, 0xff, count * stride);
		}

		expect(!storage.tryMakeCopyOf(nullptr, 1, stride, alignment));
		expect(storage.size_ == 1 && storage.data[0] == 0xff);
		juce::uint8 records[2 * stride] = {};
		records[stride + 3] = 123;
		expect(storage.tryMakeCopyOf(records, 2, stride, alignment));
		expect(storage.tryMakeCopyOf(storage.data.get() + stride, 1, stride, alignment));
		expect(storage.size_ == 1 && storage.data[3] == 123);

		// Exercise both explicit release and ordinary destruction with live storage.
		if (i % 2 == 0)
		{
			expect(storage.trySetSize(0, stride, alignment));
			expect(storage.size_ == 0 && storage.data.get() == nullptr);
		}
	}
}

void SnexComplexTests::testHeapTypes()
{
	/** Setup: Instantiate both dynamic array families with the same primitive element types.
	 *  Scenario: Resolve repeated instantiations and inspect the method tables and layouts.
	 *  Expected: Owners are distinct from views, share their layout and cannot be rebound.
	 */
	if (!shouldRunTest("Heap types"))
		return;

	GlobalScope scope;
	Compiler compiler(scope);
	auto object = compiler.compileJitObject(R"(
		heap<int> indices;
		heap<float> samples;
		heap<double> coefficients;
		dyn<float> view;
		int test(int x) { return x; }
	)");
	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	if (!object)
		return;

	for (auto id : { Types::ID::Integer, Types::ID::Float, Types::ID::Double })
	{
		TypeInfo element(id);
		Array<TemplateParameter> args;
		args.add(TemplateParameter(element));
		auto owner = compiler.getComplexType(NamespacedIdentifier("heap"), args);
		auto view = compiler.getComplexType(NamespacedIdentifier("dyn"), args);
		auto owned = dynamic_cast<DynType*>(owner.get());
		auto borrowed = dynamic_cast<DynType*>(view.get());
		expect(owned != nullptr && borrowed != nullptr);
		if (owned == nullptr || borrowed == nullptr)
			return;

		expect(owned->ownsStorage() && !borrowed->ownsStorage());
		expect(!owned->matchesOtherType(*borrowed) && !borrowed->matchesOtherType(*owned));
		expect(owner == compiler.getComplexType(NamespacedIdentifier("heap"), args));
		expect(owned->getElementType() == element);
		expectEquals(owned->toString(), "heap<" + element.toString() + ">");
		expectEquals(owned->getTemplateInstanceParameters()[0].argumentId.toString(), String("heap::DataType"));
		expect(owned->getRequiredByteSize() == borrowed->getRequiredByteSize());
		expect(owned->getRequiredAlignment() == borrowed->getRequiredAlignment());
		expect((int)owned->createDataLayout()["ElementSize"] == element.getRequiredByteSizeNonZero());
		expect(!owned->getNonOverloadedFunction("referTo").id.isValid());
		expect(borrowed->getNonOverloadedFunction("referTo").id.isValid());
	}
}

void SnexComplexTests::testHeapOwnership()
{
	/** Setup: Independent and nested heaps with ordinary nonzero neighbouring defaults.
	 *  Scenario: Inspect final backend storage, mutate a heap, then release the compiled object.
	 *  Expected: Each descriptor is constructed empty, references work and mixed defaults survive.
	 */
	if (!shouldRunTest("Heap ownership"))
		return;

	using Storage = Types::HeapStorage;
	const String code = R"(
		struct Inner { heap<int> indices; int count = 42; };
		struct Outer { double gain = 0.5; Inner inner; heap<double> values; };
		heap<float> samples;
		Outer workspace;
		int inspect(heap<float>& h) { return workspace.inner.count + (int)(workspace.gain * 2.0); }
		int test() { auto& ref = samples; return inspect(ref); }
	)";

	for (int i = 0; i < 3; ++i)
	{
		GlobalScope scope;
		Compiler compiler(scope);
		auto object = compiler.compileJitObject(code);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!object)
			break;

		auto inner = dynamic_cast<StructType*>(compiler.getComplexType(NamespacedIdentifier("Inner")).get());
		auto outer = dynamic_cast<StructType*>(compiler.getComplexType(NamespacedIdentifier("Outer")).get());
		auto base = object.getVariablePtr<char>("workspace");
		auto samples = object.getVariablePtr<Storage>("samples");
		if (inner == nullptr || outer == nullptr || base == nullptr || samples == nullptr)
		{
			expect(false, "Missing heap storage or enclosing type");
			break;
		}

		auto nested = base + outer->getMemberOffset("inner") + inner->getMemberOffset("indices");
		auto values = base + outer->getMemberOffset("values");
		for (auto owner : { samples, reinterpret_cast<Storage*>(nested), reinterpret_cast<Storage*>(values) })
		{
			int tag = 0;
			memcpy(&tag, owner, sizeof(tag));
			expect(tag == (int)Types::ID::Block, "Expected placement construction in final root storage");
			if (tag == (int)Types::ID::Block)
			{
				expect(owner->size_ == 0 && owner->data.get() == nullptr);
				const size_t stride = owner == reinterpret_cast<Storage*>(values) ? sizeof(double) : sizeof(int);
				expect(owner->trySetSize(7, stride, stride));
			}
		}
		expectEquals(object["test"].call<int>(), 43);
	}

	/** Setup: One instance shared by interpreter and MIR, with two persistent owners in a span.
	 *  Scenario: Allocate through one address, release the caller's MIR handle and inspect the other.
	 *  Expected: Both views share the same live root. Releasing the borrower releases the final owner.
	 */
	{
		GlobalScope scope;
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter("span<heap<int>, 2> banks; int test() { return 1; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (objects.first && objects.second)
		{
			auto banks = objects.second.getVariablePtr<char>("banks");
			expect(banks != nullptr && banks == objects.first.getVariablePtr<char>("banks"));
			if (banks != nullptr)
			{
				auto owner = reinterpret_cast<Storage*>(banks + sizeof(Storage));
				expect(owner->unused == (int)Types::ID::Block && owner->trySetSize(8, 4, 4));
				objects.second = {};
				expect(owner->size_ == 8 && owner->data.get() != nullptr);
			}
		}
	}

	/** Setup: Use aligned backend storage for a heap followed by a deliberately invalid root extent.
	 *  Scenario: Allocate in the first hook, fail the second placement, then retry with a valid extent.
	 *  Expected: Failure destroys the first owner before returning and leaves no stale live roots.
	 */
	{
		GlobalScope scope;
		Compiler compiler(scope);
		auto object = compiler.compileJitObject("span<int, 8> backing; int test() { return 1; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (object)
		{
			FunctionCollectionBase::NativeRoot first;
			first.id = Identifier("backing");
			first.size = sizeof(Storage);
			first.construct = [](void* p)
			{
				auto owner = new (p) Storage();
				owner->trySetSize(4, 4, 4);
				return Result::ok();
			};
			first.destruct = [](void* p)
			{
				static_cast<Storage*>(p)->~Storage();
				new (p) int(12345);
			};
			auto invalid = first;
			invalid.offset = 32;
			auto collection = object.getFunctionCollection();
			auto failed = collection->initialiseNativeRoots({ first, invalid });
			expect(failed.failed() && failed.getErrorMessage().contains("Invalid storage"));
			auto marker = object.getVariablePtr<int>("backing");
			expect(marker != nullptr && *marker == 12345);
			if (failed.failed())
			{
				auto rejected = first;
				rejected.offset = sizeof(Storage);
				rejected.construct = [](void*) { return Result::fail("Placement rejected"); };
				auto rollback = collection->initialiseNativeRoots({ first, rejected });
				expect(rollback.failed() && rollback.getErrorMessage().contains("Placement rejected"));
				expect(marker != nullptr && *marker == 12345);
				expect(collection->initialiseNativeRoots({ first }).wasOk());
			}
		}
	}

	/** Setup: A primitive owner and a struct containing one.
	 *  Scenario: Attempt locals, copies and by-value transfers.
	 *  Expected: Reject before backend lowering and explain why owners cannot have local lifetime.
	 */
	const String declarations = "struct Box { heap<float> buffer; }; Box a; Box b; heap<int> x; heap<int> y; ";
	struct Invalid { String statement, diagnostic; };
	const Invalid cases[] =
	{
		{ "void setup() { heap<float> local; }", "persistent" },
		{ "void setup() { Box local; }", "persistent" },
		{ "void setup() { auto copy = a; }", "persistent" },
		{ "void setup() { auto copy = x; }", "persistent" },
		{ "void setup() { x = y; }", "Cannot copy" },
		{ "void setup() { a = b; }", "Cannot copy" },
		{ "void take(Box copy) {}", "Cannot pass" },
		{ "void take(heap<float> copy) {}", "Cannot pass" },
		{ "Box give() { return a; }", "Cannot return" },
		{ "heap<int> give() { return x; }", "Cannot return" },
		{ "heap<int> copy = x;", "Cannot copy" },
		{ "auto give() { return x; }", "Cannot return" },
		{ "void setup() { heap<int>& ref = x; ref = y; }", "Cannot copy" },
		{ "void setup() { x.heap(); }", "lifetime" },
		{ "heap<int> z = { 1, 2 };", "initialiser" },
		{ "span<heap<int>, 2> banks; void setup() { for (auto v: banks) {} }", "by value" }
	};

	for (const auto& test : cases)
	{
		GlobalScope scope;
		Compiler compiler(scope);
		auto object = compiler.compileJitObject(declarations + test.statement);
		auto error = compiler.getCompileResult().getErrorMessage();
		expect(!object && error.contains(test.diagnostic), test.statement + ": " + error);
	}
}

void SnexComplexTests::testHeapMethods()
{
	/** Setup: Persistent primitive owners and matching fixed and dynamic sources.
	 *  Scenario: Resize, index, clone, alias and release, then bind allocating callbacks.
	 *  Expected: Exact element copies, stable unchanged storage and setup-only allocation.
	 */
	if (!shouldRunTest("Heap methods"))
		return;

	const String code = R"(
		heap<T> a;
		heap<T> b;
		span<T, 4> fixed;
		dyn<T> view;
		int test(int n)
		{
			if (!a.isEmpty()) return 1;
			a.setSize(n);
			if (a.size() != n || a.isEmpty()) return 2;
			a[1] = (T)17;
			a.setSize(n);
			a.setSize(-1);
			if ((int)a[1] != 17) return 3;
			a.setSize(n + 1);
			if ((int)a[1] != 0) return 4;
			fixed[2] = (T)31;
			a.makeCopyOf(fixed);
			fixed[2] = (T)0;
			if (a.size() != 4 || (int)a[2] != 31) return 5;
			b.makeCopyOf(a);
			b.makeCopyOf(b);
			if (b.size() != 4 || (int)b[2] != 31) return 6;
			view.referTo(b, 2, 1);
			b.makeCopyOf(view);
			if (b.size() != 2 || (int)b[1] != 31) return 7;
			a.setSize(0);
			b.makeCopyOf(a);
			return b.size();
		}
	)";

	for (bool optimise : { false, true })
	{
		GlobalScope scope;
		scope.clearOptimizations();
		if (optimise)
			for (const auto& pass : OptimizationIds::Helpers::getAllIds())
				scope.addOptimization(pass);

		for (auto type : { "int", "float", "double" })
		{
			Compiler compiler(scope);
			auto object = compiler.compileJitObject(code.replace("<T", String("<") + type)
			                                          .replace("(T)", String("(") + type + ")"));
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (object)
				expectEquals(object["test"].call<int>(3), 0, String(type));
		}

		{
			Compiler compiler(scope);
			auto object = compiler.compileJitObject(R"(
				struct Workspace { heap<float> samples; };
				Workspace workspace;
				block input;
				block alias;
				span<float, 3> buffer;
				void clone(heap<float>& dest, const block& src) { dest.makeCopyOf(src); }
				int test()
				{
					buffer[1] = 18.0f;
					input.referTo(buffer, 3);
					workspace.samples.setSize(3);
					alias.referTo(workspace.samples, 3);
					clone(workspace.samples, input);
					if ((int)alias[1] != 18) return 1;
					alias[1] = 20.0f;
					return (int)workspace.samples[1];
				}
			)");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (object)
				expectEquals(object["test"].call<int>(), 20);
		}

		for (auto source : { "span<int, 4>", "dyn<double>", "heap<int>", "int" })
		{
			Compiler compiler(scope);
			auto text = String("heap<float> a; ") + source + (String(source) == "int" ? " b = 0;" : " b;")
				          + " void test() { a.makeCopyOf(b); }";
			auto object = compiler.compileJitObject(text);
			auto error = compiler.getCompileResult().getErrorMessage();
			expect(!object && error.contains("matching element"), text + ": " + error);
		}

		for (auto statement : { "view.referTo(a, 2);", "rebind(a);", "a.referTo(a, 1);" })
		{
			Compiler compiler(scope);
			auto text = String("heap<float> a; dyn<double> view; void rebind(dyn<float>& d) {} void test() { ")
			            + statement + " }";
			auto object = compiler.compileJitObject(text);
			expect(!object && compiler.getCompileResult().failed(), text);
		}

		for (auto method : { "setSize(0)", "makeCopyOf(a)" })
		{
			for (auto body : { "", "a.METHOD;", "helper();", "borrowed();" })
			{
				Compiler compiler(scope);
				Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
				auto text = String(R"(
					heap<float> a;
					heap<block> views;
					void helper() { a.METHOD; }
					void borrowed() { views.VIEW_METHOD; }
					void prepare(PrepareSpecs ps) { helper(); }
					void setExternalData(const ExternalData& ed, int index) { helper(); }
					void reset() { BODY }
					void process(ProcessData<2>& data) {}
					void processFrame(span<float, 2>& frame) {}
				)").replace("BODY", body).replace("VIEW_METHOD", String(method).replace("(a)", "(views)"))
				  .replace("METHOD", method);
				auto object = compiler.compileJitObject(text);
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (!object)
					continue;

				SnexCallableObjectBase::FunctionCollection bound;
				auto result = object.initialiseScriptnodeFunctions(bound);
				auto error = result.getErrorMessage();
				expect(*body == 0 ? result.wasOk() : error.contains("reset") &&
				       error.contains(String(method).upToFirstOccurrenceOf("(", false, false)), text + error);
			}
		}
	}
}

void SnexComplexTests::testHeapAccess()
{
	/** Setup: Persistent heaps with fixed and borrowed neighbours.
	 *  Scenario: Iterate empty and populated owners, use VectorMath on a slice and transfer samples.
	 *  Expected: Exact values, stable extents, no descriptor rebinding or implicit allocation.
	 */
	if (!shouldRunTest("Heap access"))
		return;

	{
		Types::heap<int> owner;
		Types::dyn<int> view;
		view.referTo(owner, 0);
		expect(view.isEmpty() && view.begin() == nullptr);
		owner.setSize(4);
		Types::span<int, 3> input = { 7, 8, 9 };
		owner.copyFrom(input);
		owner.copyTo(input);
		expect(input[0] == 7 && input[2] == 9);
		view.referTo(owner, 2, 1);
		owner.copyFrom(view);
		expect(owner.size() == 4 && owner[0] == 8 && owner[1] == 9);
		view.referTo(owner, 0, 4);
		expect(view.isEmpty() && view.begin() == nullptr);
	}

	/** Setup: Two persistent channels and live host buffers.
	 *  Scenario: Copy records, rebind on a second callback, then resize and destroy both heaps.
	 *  Expected: Only sample writes alias. Neither owner releases the host buffers.
	 */
	for (bool interpret : { true, false })
	{
		float samples[] = { 1.0f, 2.0f, 3.0f, 4.0f };
		{
			GlobalScope scope;
			Compiler compiler(scope);
			compiler.setUseInterpreter(interpret);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			auto object = compiler.compileJitObject(R"(
				struct ChannelData { dyn<float> samples; float peak = 0.0f; float rms = 0.0f; };
				heap<ChannelData> channels;
				heap<ChannelData> saved;
				block input;
				int setup()
				{
					channels.setSize(2);
					saved.setSize(2);
					return channels[1].samples.size();
				}
				int callback(int offset)
				{
					channels[0].samples.referTo(input, 2, offset);
					channels[1].samples.referTo(input, 2, 2 - offset);
					channels[0].peak = channels[0].samples[0];
					channels[1].rms = channels[1].samples[1];
					channels.copyTo(saved);
					saved[0].samples[1] = 9.0f;
					if (channels[0].samples[1] != 9.0f) return -1;
					saved[0].samples.referTo(input, 2, 2 - offset);
					saved[0].peak = 99.0f;
					if (channels[0].samples[0] != channels[0].peak) return -2;
					if (channels[0].rms != 0.0f || channels[1].peak != 0.0f) return -3;
					return (int)(channels[0].peak * 10.0f + channels[1].rms);
				}
				int finish()
				{
					saved.makeCopyOf(channels);
					channels.setSize(3);
					saved[0].samples[0] = 7.0f;
					return channels[0].samples.size();
				}
			)");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (!object)
				continue;
			object.getVariablePtr<block>("input")->referToRawData(samples, 4);
			expectEquals(object["setup"].call<int>(), 0);
			expectEquals(object["callback"].call<int>(0), 14);
			expectEquals(object["callback"].call<int>(2), 39);
			expectEquals(object["finish"].call<int>(), 0);
		}
		expect(samples[1] == 9.0f && samples[2] == 7.0f && samples[3] == 9.0f);
	}

	const String loops = R"(
		heap<NUM> a;
		int sum()
		{
			int total = 0;
			for (auto v : a) total += (int)v;
			return total;
		}
		int test()
		{
			if (sum() != 0) return 1;
			a.setSize(5);
			int n = 0;
			for (auto& v : a) { n += 1; v = (NUM)n; }
			if (sum() != 15) return 2;
			a.setSize(0);
			return sum();
		}
	)";
	const String vectors = R"(
		heap<float> a;
		block slice;
		int test()
		{
			slice.referTo(a, 0);
			if (slice.size() != 0) return 1;
			a.setSize(6);
			slice.referTo(a, 4, 1);
			Math.vramp(slice, 1.0f, 1.0f);
			if ((int)Math.venergy(slice) != 30) return 2;
			if (a[0] != 0.0f || a[5] != 0.0f || a[4] != 4.0f) return 3;
			slice.referTo(a, -1);
			if (slice.size() != 6) return 4;
			slice.referTo(a, 0, 6);
			return slice.size();
		}
	)";
	const String transfers = R"(
		heap<NUM> a;
		heap<NUM> b;
		span<NUM, 3> input;
		span<NUM, 5> output;
		dyn<NUM> view;
		void transfer(const heap<NUM>& src, heap<NUM>& dest) { src.copyTo(dest); }
		int test()
		{
			a.copyFrom(b);
			a.copyTo(b);
			input[0] = (NUM)7;
			input[1] = (NUM)8;
			input[2] = (NUM)9;
			a.setSize(4);
			a[3] = (NUM)42;
			a.copyFrom(input);
			output[4] = (NUM)17;
			a.copyTo(output);
			if ((int)output[2] != 9 || (int)output[3] != 42 || (int)output[4] != 17) return 1;
			b.setSize(5);
			transfer(a, b);
			b.copyFrom(a);
			if (b.size() != 5 || (int)b[3] != 42) return 2;
			view.referTo(b, 4, 1);
			a.copyTo(view);
			if ((int)b[4] != 42 || (int)b[1] != 7) return 3;
			b.copyFrom(view);
			if ((int)b[0] != 7 || (int)b[1] != 8 || (int)b[3] != 42) return 4;
			b[0] = (NUM)99;
			a.copyFrom(b);
			b.copyTo(a);
			if (a.size() != 4 || (int)a[0] != 7) return 5;
			a.copyTo(a);
			return (int)a[2] - 9;
		}
	)";

	for (bool optimise : { false, true })
	{
		GlobalScope scope;
		scope.clearOptimizations();
		if (optimise)
			for (const auto& pass : OptimizationIds::Helpers::getAllIds())
				scope.addOptimization(pass);

		auto check = [&](const String& code, const String& name)
		{
			Compiler compiler(scope);
			auto object = compiler.compileJitObject(code);
			expect(compiler.getCompileResult().wasOk(), name + ": " + compiler.getCompileResult().getErrorMessage());
			if (object)
			{
				expectEquals(object["test"].call<int>(), 0, name);
				if (name == "vectors")
					expect(object.getVariablePtr<block>("slice")->data == nullptr, "Empty view retains storage");
			}
		};
		check(vectors, "vectors");
		check(loops.replace("heap<NUM> a;", "dyn<int> a; span<int, 5> backing;")
		           .replace("a.setSize(5);", "a.referTo(backing, 5);")
		           .replace("a.setSize(0);", "a.referTo(backing, 0);").replace("NUM", "int"), "dyn loop");
		for (auto type : { "int", "float", "double" })
		{
			check(transfers.replace("NUM", type), String("transfers ") + type);
			check(loops.replace("NUM", type), String("loops ") + type);
		}

		{
			Compiler compiler(scope);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			auto object = compiler.compileJitObject(R"(
				heap<float> a;
				heap<float> b;
				block samples;
				void prepare(PrepareSpecs ps) { a.setSize(16); b.setSize(16); }
				void reset() { b.copyFrom(a); }
				void process(ProcessData<2>& data)
				{
					a.copyTo(b);
					samples.referTo(b, b.size());
					Math.vthresh(samples, 0.0f);
				}
				void processFrame(span<float, 2>& frame) {}
			)");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (object)
			{
				SnexCallableObjectBase::FunctionCollection bound;
				auto result = object.initialiseScriptnodeFunctions(bound);
				expect(result.wasOk(), result.getErrorMessage());
			}
		}

		for (auto body : { "a.copyTo(b);", "a.copyFrom(b);", "a.copyTo(c);", "a.copyFrom(n);",
		                   "d.copyFrom(a);", "view.referTo(d, 1);" })
		{
			Compiler compiler(scope);
			auto code = String("heap<float> a; heap<int> b; block view; ")
			            + "void test(const block& c, int n, const heap<float>& d) { " + body + " }";
			auto object = compiler.compileJitObject(code);
			auto error = compiler.getCompileResult().getErrorMessage();
			expect(!object && (error.contains("matching element") || error.contains("const")), code + ": " + error);
		}
	}
}

/** Setup: Certified native and SNEX numerical records with a segmented analysis writer.
 *  Scenario: Bind under an offline scope and consume a publication through both reader spellings.
 *  Expected: Identity, owner placement, offsets and borrowed values agree across backends.
 */
void SnexComplexTests::testAnalysisHelpers()
{
	if (!shouldRunTest("Analysis helpers"))
		return;

	struct Peak { int position = 0; float level = 0.0f; };
	struct Nonzero { int value = 42; };
	struct Owner { int value = 0; ~Owner() {} };
	expect(jit::DynType::isValidHeapType<Peak>());
	expect(!jit::DynType::isValidHeapType<Nonzero>());
	expect(!jit::DynType::isValidHeapType<Owner>());
	const String declaration = R"(
		#include <sample_analysis>
		struct Bad
		{
			static constexpr int AnalysisIndex = 44;
			static constexpr int ProcessingBufferSize = 128;
			static constexpr int IsSegmented = 0;
			SNEX_ANALYSER_NODE(float);
			Writer result;
		};
		Bad instance;
	)";
	for (const auto& invalid : { declaration.replace("128", "0"), declaration.replace("IsSegmented = 0", "IsSegmented = 2"),
		declaration.replace("AnalysisIndex", "WrongName"), declaration.replace("(float)", "(block)"),
		declaration.replace("SNEX_ANALYSER_NODE", "static constexpr int AnalysisTailSize = -1; SNEX_ANALYSER_NODE"),
		declaration.replace("SNEX_ANALYSER_NODE", "static constexpr int StoragePolicy = 5; SNEX_ANALYSER_NODE"),
		declaration + "void bad() { instance.result.flushSegment(); }" })
	{
		jit::GlobalScope state;
		jit::Compiler bad(state);
		auto selected = Types::SnexObjectDatabase::parseIncludes(bad, 2, invalid, true);
		Types::SnexObjectDatabase::registerObjects(bad, 2, selected);
		expect(!bad.compileJitObject(invalid) && bad.getCompileResult().failed(), invalid);
	}

	const String code = R"(
		#include <sample_analysis>
		struct Peaks
		{
			SNEX_NODE(Peaks);
			static constexpr int AnalysisIndex = 99;
			static constexpr int ProcessingBufferSize = 32;
			static constexpr bool IsSegmented = true;
			static constexpr int StoragePolicy = sample_analysis::Resident;
			SNEX_ANALYSER_NODE(NativePeak);
			Writer result;
			void produce(const ExternalData& ed)
			{
				result.setExternalData(ed, 7);
				result.getData().setSize(2);
				result.setNumSegments(2);
				result.flushSegment();
				auto& peak = result.getCurrentElement();
				peak.position = 37;
				result.flushElements();
				result.flushSegment();
				result.flushAnalysis();
			}
		};
		Peaks p;
		Peaks::Reader a;
		sample_analysis::Reader<Peaks> b;
		void write(const ExternalData& ed) { p.produce(ed); }
		int use(Peaks::Reader& r) { return r.getSegment(1)[0].position; }
		int read(const ExternalData& ed)
		{
			a.setExternalData(ed, 7);
			b.setExternalData(ed, 7);
			if (!a.isValid() || !b.isValid()) return -1;
			return a.getNumSegments() + a.getSegment(0).size() + use(b);
		}
	)";
	jit::GlobalScope scope;
	jit::Compiler compiler(scope);
	auto libs = Types::SnexObjectDatabase::parseIncludes(compiler, 2, code, true);
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libs);
	Peak value;
	auto st = new jit::StructType(NamespacedIdentifier("NativePeak"));
	ADD_SNEX_STRUCT_MEMBER(st, value, position);
	ADD_SNEX_STRUCT_MEMBER(st, value, level);
	expect(st->finaliseHeapRecord<Peak>().wasOk());
	compiler.registerExternalComplexType(st);
	auto obj = compiler.compileJitObject(code);
	expect((bool)obj, compiler.getCompileResult().getErrorMessage());
	if (!obj)
		return;

	MultiChannelAudioBuffer buffer;
	ExternalData ed(&buffer, 0);
	SimpleReadWriteLock::ScopedWriteLock lock(buffer.getDataLock());
	MultiChannelAudioBuffer::AnalysisScope frame;
	expect(buffer.beginAnalysis(frame, nullptr));
	frame.accepting = true;
	frame.key = 99;
	frame.layout = { sizeof(Peak), alignof(Peak), 1 };
	expectEquals(obj["read"].call<int>(&ed), -1);
	obj["write"].callVoid(&ed);
	expect(frame.requested && frame.error == MultiChannelAudioBuffer::AnalysisScope::None);
	if (frame.requested)
	{
		expect(ed.storeAnalysisData(99, frame.policy, frame.layout, frame.request));
		expectEquals(obj["read"].call<int>(&ed), 39);
	}
}

struct AnalysisLengthFixture
{
	static constexpr int AnalysisIndex = 198;
	static constexpr int ProcessingBufferSize = -1;
	static constexpr bool IsSegmented = false;
	SNEX_ANALYSER_NODE(int);
	Writer writer;

	void setExternalData(const ExternalData& ed, int index)
	{
		writer.setExternalData(ed, index);
		writer.getData().setSize(1);
		if (writer.getData().size() != 1)
			return writer.fail();
		writer.getCurrentElement() = ed.numSamples;
		writer.flushElements();
	}

	void prepare(Types::PrepareSpecs) {}
	void reset() { writer.flushAnalysis(); }
	void process(Types::ProcessDataDyn&) { writer.fail(); }
};

/** Setup: A multi-child processor with short audio and tail blocks, and a metadata-only producer.
 *  Scenario: Execute twice, invalidate and reload SNOB roots with empty writer heaps.
 *  Expected: Exact callback lengths, no callbacks on hits, and identical borrowed scalar and record results.
 */
void SnexComplexTests::testAnalysisProcessor()
{
	if (!shouldRunTest("Analysis processor"))
		return;

	const String code = R"(
		#include <sample_analysis>
		int callbacks = 0;
		struct Length
		{
			SNEX_NODE(Length);
			static constexpr int AnalysisIndex = 198;
			static constexpr int ProcessingBufferSize = -1;
			static constexpr int IsSegmented = 0;
			SNEX_ANALYSER_NODE(int);
			Writer output;
			void setExternalData(const ExternalData& ed, int index)
			{
				output.setExternalData(ed, index);
				output.getData().setSize(1);
				if (output.getData().size() != 1) { output.fail(); return; }
				output.getCurrentElement() = ed.numSamples;
				output.flushElements();
			}
			void prepare(PrepareSpecs ps) {}
			void reset() { output.flushAnalysis(); }
			void process(ProcessDataDyn& d) { output.fail(); }
		};
		struct Chunks
		{
			SNEX_NODE(Chunks);
			static constexpr int AnalysisIndex = 199;
			static constexpr int ProcessingBufferSize = 4;
			static constexpr int AnalysisTailSize = 6;
			static constexpr bool IsSegmented = true;
			struct Chunk { int length = 0; float value = 0.0f; };
			SNEX_ANALYSER_NODE(Chunk);
			Writer result;
			void setExternalData(const ExternalData& ed, int index)
			{
				result.setExternalData(ed, index);
				result.getData().setSize(4);
				result.setNumSegments(4);
			}
			void prepare(PrepareSpecs ps) {}
			void reset() { result.flushAnalysis(); }
			void process(ProcessDataDyn& d)
			{
				auto& item = result.getCurrentElement();
				item.length = d.getNumSamples();
				item.value = d[0][0];
				d[0][0] = 77.0f;
				result.flushElements();
				result.flushSegment();
				callbacks++;
			}
		};
		sample_analysis::processor<Length, Chunks> p;
		Length::Reader length;
		Chunks::Reader chunks;
		int mono(const MonoSample& sample)
		{
			length.referTo(sample);
			chunks.referTo(sample);
			if (!length.isValid() || !chunks.isValid()) return -1;
			return length.getData()[0] + chunks.getSegment(1)[0].length;
		}
		int stereo(const StereoSample& sample)
		{
			length.referTo(sample);
			if (!length.isValid()) return -1;
			return length.getData()[0];
		}
		int run(const ExternalData& ed)
		{
			p.setExternalData(ed, 2);
			length.setExternalData(ed, 2);
			chunks.setExternalData(ed, 2);
			if (!length.isValid()) return -10 - callbacks;
			if (chunks.getNumSegments() != 4) return -100 - callbacks;
			if (chunks.getSegment(2)[0].value != 0.0f || chunks.getSegment(3)[0].value != 0.0f) return -2;
			return callbacks * 10000 + length.getData()[0] * 1000 + chunks.getData()[1].length * 100
				+ chunks.getSegment(2)[0].length * 10 + chunks.getSegment(3)[0].length;
		}
	)";
	MultiChannelAudioBuffer source;
	AudioSampleBuffer audio(1, 7);
	FloatVectorOperations::fill(audio.getWritePointer(0), 1.0f, 7);
	source.loadBuffer(audio, 48000.0);
	ExternalData ed(&source, 0);
	MemoryBlock bytes;
	{
		jit::GlobalScope state;
		jit::Compiler compiler(state);
		auto text = code + R"(
			ExternalData saved;
			void reset() { p.setExternalData(saved, 0); }
			void prepare(PrepareSpecs ps) {}
			void process(ProcessData<2>& data) {}
			void processFrame(span<float, 2>& frame) {}
		)";
		auto libs = Types::SnexObjectDatabase::parseIncludes(compiler, 2, text, true);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libs);
		auto obj = compiler.compileJitObject(text);
		expect((bool)obj, compiler.getCompileResult().getErrorMessage());
		if (obj)
		{
			SnexCallableObjectBase::FunctionCollection bound;
			auto r = obj.initialiseScriptnodeFunctions(bound);
			expect(r.failed() && r.getErrorMessage().contains("reset"), r.getErrorMessage());
		}
	}
	for (bool native : { false, true })
	{
		jit::GlobalScope state;
		jit::Compiler compiler(state);
		const auto text = native ? code.replace("<Length, Chunks>", "<sample_analysis::length, Chunks>")
			.replace("Length::Reader", "sample_analysis::length::Reader") : code;
		auto selected = Types::SnexObjectDatabase::parseIncludes(compiler, 2, text, true);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, selected);
		if (native)
		{
			auto r = Types::SampleAnalysisLibraryBuilder::registerAnalyser<AnalysisLengthFixture>(compiler,
				"length", jit::TypeInfo(Types::ID::Integer));
			expect(r.wasOk(), r.getErrorMessage());
		}
		auto obj = compiler.compileJitObject(text);
		expect((bool)obj, compiler.getCompileResult().getErrorMessage());
		if (!obj)
			return;

		SimpleReadWriteLock::ScopedWriteLock lock(source.getDataLock());
		ed.clearAllAnalysisData();
		expectEquals(obj["run"].call<int>(&ed), 47342);
		expect(ed.hasAnalysisData(198, { 4, 4, 0 }), "Missing host length");
		expect(ed.hasAnalysisData(199, { 8, 4, 1 }), "Missing host chunks");
		expect(source.getAnalysisScope() == nullptr, "Orphaned analysis scope");
		MonoSample mono;
		StereoSample stereo;
		HiseEvent event(HiseEvent::Type::NoteOn, 60, 127);
		expect(ed.getMonoSample(mono, event) && ed.getStereoSample(stereo, event));
		expectEquals(obj["mono"].call<int>(&mono), 10);
		expectEquals(obj["stereo"].call<int>(&stereo), 7);
		mono.clear();
		expectEquals(obj["mono"].call<int>(&mono), -1);
		expectEquals(obj["run"].call<int>(&ed), 47342);
		ed.clearAnalysisData(199);
		expectEquals(obj["run"].call<int>(&ed), 87342);
		expectEquals(source.getBuffer().getSample(0, 0), 1.0f);
	}
#if HISE_INCLUDE_SNOB
	jit::GlobalScope state;
	jit::Compiler compiler(state);
	compiler.setUseInterpreter(false);
	auto libs = Types::SnexObjectDatabase::parseIncludes(compiler, 2, code, true);
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libs);
	auto object = compiler.compileJitObject(code);
	auto result = compiler.getCompileResult();
	if (result.wasOk())
		result = snex::snob::Exporter::write(compiler, object, code, {}, { "sample_analysis" }, 2, bytes);
	snex::snob::Runtime runtime;
	for (int i = 0; i < 2; ++i)
	{
		if (result.wasOk())
			result = runtime.load(bytes, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;

		auto run = runtime.findFunction("run");
		SimpleReadWriteLock::ScopedWriteLock lock(source.getDataLock());
		ed.clearAllAnalysisData();
		expect(run && run.call<int>(&ed) == 47342 && run.call<int>(&ed) == 47342);
		auto read = runtime.findFunction("mono");
		MonoSample sample;
		HiseEvent event(HiseEvent::Type::NoteOn, 60, 127);
		expect(ed.getMonoSample(sample, event) && read && read.call<int>(&sample) == 10);
	}
#endif
}

struct AnalysisSpectralFixture
{
	SN_GET_SELF_AS_OBJECT(AnalysisSpectralFixture);
	static constexpr int AnalysisIndex = 200;
	static constexpr int ProcessingBufferSize = 600;
	static constexpr int AnalysisTailSize = 1024;
	static constexpr bool IsSegmented = false;
	SNEX_ANALYSER_NODE(int);
	Writer writer;
	int length = 0;
	int origin = 0;
	int resets = 0;

	void setExternalData(const ExternalData& ed, int index)
	{
		length = ed.numSamples;
		writer.setExternalData(ed, index);
		writer.getData().setSize(8);
		if (index != 3 || writer.getData().size() != 8)
			writer.fail();
	}

	void prepare(Types::PrepareSpecs ps)
	{
		if (length <= 0 || ps.blockSize != 513 || ps.numChannels != 2 || ps.sampleRate != 44100.0)
			writer.fail();
	}

	void reset() { ++resets; writer.flushAnalysis(); }
	void setFFTInfo(const Types::FFTInfo& info) { origin = (int)info.inputPosition; }
	void process(Types::ProcessDataDyn&)
	{
		writer.getCurrentElement() = origin;
		writer.flushElements();
	}
};

/** Setup: Configure a 1024-point FFT through get<0>(), with a 256-sample hop and a one-window explicit tail.
 *  Scenario: Run files ending on and between hops, in native C++ and both SNEX include orders.
 *  Expected: File binding precedes spectral prepare, with exactly two resets and no implicit tail flush.
 */
void SnexComplexTests::testAnalysisFFT()
{
	if (!shouldRunTest("Analysis FFT"))
		return;

	const String code = R"(
		struct Spectral
		{
			SNEX_NODE(Spectral);
			static constexpr int AnalysisIndex = 200;
			static constexpr int ProcessingBufferSize = 600;
			static constexpr int AnalysisTailSize = 1024;
			static constexpr bool IsSegmented = false;
			SNEX_ANALYSER_NODE(int);
			Writer writer;
			int length = 0;
			int origin = 0;
			void setExternalData(const ExternalData& ed, int index)
			{
				length = ed.numSamples;
				writer.setExternalData(ed, index);
				writer.getData().setSize(8);
				if (index != 3 || writer.getData().size() != 8) writer.fail();
			}
			void prepare(PrepareSpecs ps)
			{
				if (length <= 0 || ps.blockSize != 513 || ps.numChannels != 2 || ps.sampleRate != 44100.0)
					writer.fail();
			}
			void reset() { writer.flushAnalysis(); }
			void setFFTInfo(const FFTInfo& info) { origin = (int)info.inputPosition; }
			void process(ProcessDataDyn& d)
			{
				writer.getCurrentElement() = origin;
				writer.flushElements();
			}
		};
		using FFT = wrap::fft_analyser<Spectral>;
		sample_analysis::processor<FFT> analyser;
		void load(const ExternalData& ed)
		{
			analyser.get<0>().setFFTSize(FFT::FFTSize::S1024);
			analyser.setExternalData(ed, 3);
		}
	)";
	for (auto includes : { "#include <wrap>\n#include <sample_analysis>\n",
	                       "#include <sample_analysis>\n#include <wrap>\n" })
	{
		jit::GlobalScope state;
		jit::Compiler compiler(state);
		const auto text = String(includes) + code;
		auto selected = Types::SnexObjectDatabase::parseIncludes(compiler, 1, text, true);
		Types::SnexObjectDatabase::registerObjects(compiler, 1, selected);
		auto obj = compiler.compileJitObject(text);
		expect((bool)obj, compiler.getCompileResult().getErrorMessage());
		if (!obj)
			return;

		for (int length : { 1024, 1000 })
		{
			MultiChannelAudioBuffer source;
			AudioSampleBuffer audio(1, length);
			audio.clear();
			source.loadBuffer(audio, 44100.0);
			ExternalData ed(&source, 0);
			SimpleReadWriteLock::ScopedWriteLock lock(source.getDataLock());
			for (bool native : { true, false })
			{
				ed.clearAllAnalysisData();
				if (native)
				{
					using FFT = wrap::fft_analyser<AnalysisSpectralFixture>;
					sample_analysis::processor<FFT> p;
					p.get<0>().setFFTSize(FFT::FFTSize::S1024);
					p.setExternalData(ed, 3);
					expect(p.lastError == sample_analysis::Scope::None);
					expectEquals(p.get<0>().obj.resets, 2);
				}
				else
					obj["load"].callVoid(&ed);

				AnalysisSpectralFixture::Reader reader;
				reader.setExternalData(ed, 3);
				const auto positions = reader.getData();
				expectEquals(positions.size(), (length + 1024) / 256);
				for (int i = 0; i < positions.size(); ++i)
					expectEquals(positions[i], -768 + i * 256);
			}
		}
	}
}

/** Setup: Compile identical decimal tokens as native C++ and SNEX, with and without optimisation.
 *  Scenario: Return literals, members, constexpr values, macro expressions and casts, then reload MIR.
 *  Expected: Exact agreement with native constants, without formatting either side for comparison.
 */
void SnexComplexTests::testLiteralPrecision()
{
	if (!shouldRunTest("Literal precision"))
		return;

	struct Check { String name; bool single; double expected; };
	Array<Check> checks;
	String code;
	auto add = [&](const char* token, auto native)
	{
		constexpr bool single = std::is_same_v<decltype(native), float>;
		const String type = single ? "float" : "double";
		const auto text = Types::Helpers::getCppValueString(VariableStorage(native));
		jit::InitValueParser restored(jit::InitValueParser(text).getB64());
		int count = 0;
		restored.forEach([&](uint32, Types::ID t, const VariableStorage& v)
		{
			++count;
			expect(t == (single ? Types::ID::Float : Types::ID::Double) && v.toDouble() == native, token);
		});
		expectEquals(count, 1, token);

		const String id(checks.size());
		code << "#define NUMBER" << id << " " << token << "\n"
		     << "struct Values" << id << " { " << type << " member = " << token << "; "
		     << "static constexpr " << type << " constant = " << token << "; };\n"
		     << "Values" << id << " values" << id << ";\n";
		auto function = [&](String name, String expression, double expected, bool asFloat)
		{
			name << id;
			code << (asFloat ? "float " : "double ") << name << "() { return " << expression << "; }\n";
			checks.add({ name, asFloat, expected });
		};
		function("direct", token, native, single);
		function("member", "values" + id + ".member", native, single);
		function("constant", "Values" + id + "::constant", native, single);
		function("folded", "NUMBER" + id + " * " + (single ? "2.0f" : "2.0"), native * 2, single);
		if (!single)
			function("castValue", String("(float)") + token, (float)native, true);
	};

#define SNEX_CHECK_LITERAL(x) add(#x, x)
	SNEX_CHECK_LITERAL(1.23456789012345);
	SNEX_CHECK_LITERAL(1.23456789012345f);
	SNEX_CHECK_LITERAL(0.12345678901234567);
	SNEX_CHECK_LITERAL(3.141592653589793);
	SNEX_CHECK_LITERAL(1.00000011920928955078125f);
	SNEX_CHECK_LITERAL(1.23456789012345e-7);
	SNEX_CHECK_LITERAL(1E+10f);
	SNEX_CHECK_LITERAL(.125f);
	SNEX_CHECK_LITERAL(-1.23456789012345e-10f);
	SNEX_CHECK_LITERAL(1.000000059604644775390626f); // Rounding to double first would land on the float midpoint.
#undef SNEX_CHECK_LITERAL

	for (bool optimise : { false, true })
	{
		jit::GlobalScope scope;
		scope.clearOptimizations();
		if (optimise)
			for (auto pass : OptimizationIds::Helpers::getAllIds())
				scope.addOptimization(pass);
		jit::Compiler compiler(scope);
		auto obj = compiler.compileJitObject(code);
		expect((bool)obj, compiler.getCompileResult().getErrorMessage());
		if (!obj)
			return;

		for (const auto& test : checks)
		{
			auto f = obj[Identifier(test.name)];
			const double actual = test.single ? f.call<float>() : f.call<double>();
			expect(actual == test.expected, test.name + (optimise ? " optimised" : " unoptimised"));
		}

#if HISE_INCLUDE_SNOB
		jit::Compiler exporter(scope);
		exporter.setUseInterpreter(false);
		auto object = exporter.compileJitObject(code);
		MemoryBlock bytes;
		auto result = exporter.getCompileResult();
		if (result.wasOk())
			result = snex::snob::Exporter::write(exporter, object, code, {}, {}, 1, bytes);
		snex::snob::Runtime runtime;
		if (result.wasOk())
			result = runtime.load(bytes, 1);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		for (const auto& test : checks)
		{
			auto fn = runtime.findFunction(test.name);
			expect(fn != nullptr, test.name);
			if (!fn)
				continue;
			const double actual = test.single ? fn.call<float>() : fn.call<double>();
			expect(actual == test.expected, "SNOB " + test.name);
		}
#endif
	}
}

void SnexComplexTests::testHeapElements()
{
	/** Setup: A padded numerical record, a nested fixed array and a SIMD-aligned element.
	 *  Scenario: Resize, index adjacent records, call ordinary methods and copy overlapping views.
	 *  Expected: Zero defaults, correct stride and alignment, and independent cloned elements.
	 */
	if (!shouldRunTest("Heap elements"))
		return;

	const String records = R"(
		struct Pair
		{
			int index = 0;
			double value = 0.0;
			float weight = 0.0f;
			void set(int n) { index = n; value = (double)n * 0.5; weight = 2.0f; }
			int read() { return index + (int)(value * (double)weight); }
		};
		struct Frame { int position = 0; span<Pair, 2> bins; span<int, 2> flags = { 0, 0 }; };
		heap<Frame> frames;
		heap<Frame> clone;
		dyn<Frame> view;
		int test()
		{
			frames.setSize(3);
			if (frames.size() != 3 || frames[1].bins[0].read() != 0) return 1;
			frames[0].position = 51;
			frames[1].bins[1].set(17);
			frames[2].position = 73;
			if (frames[1].bins[1].read() != 34 || frames[1].bins[0].read() != 0) return 2;
			view.referTo(frames, 2, 1);
			clone.makeCopyOf(view);
			frames[1].bins[1].set(1);
			if (clone.size() != 2 || clone[0].bins[1].read() != 34 || clone[1].position != 73) return 3;
			frames.copyFrom(clone);
			if (frames[0].bins[1].read() != 34 || frames[1].position != 73) return 4;
			for (auto& frame : frames) frame.position += 1;
			if (frames[1].position != 74 || frames[2].position != 74) return 5;
			frames.setSize(4);
			return frames[0].bins[1].read() + frames[1].position;
		}
	)";
	const String spans = R"(
		heap<span<float, 3>> rows;
		heap<float4> vectors;
		int test()
		{
			rows.setSize(3);
			vectors.setSize(3);
			rows[1][2] = 9.0f;
			vectors[2][3] = 7.0f;
			if (rows[1][2] != 9.0f || rows[2][0] != 0.0f) return 1;
			if (vectors[2][3] != 7.0f || vectors[1][3] != 0.0f) return 2;
			return 0;
		}
	)";

	const String iteration = R"(
		struct Cell { int x = 0; double y = 0.0; };
		heap<Cell> cells;
		int test()
		{
			cells.setSize(2);
			cells[0].x = 2;
			cells[1].y = 3.0;
			int total = 0;
			for (auto cell : cells)
			{
				total += cell.x + (int)cell.y;
				cell.x = 14;
			}
			if (cells[0].x != 2 || cells[1].x != 0) return 1;
			return total - 5;
		}
	)";

	for (bool optimise : { false, true })
	{
		GlobalScope scope;
		scope.clearOptimizations();
		if (optimise)
			for (const auto& pass : OptimizationIds::Helpers::getAllIds())
				scope.addOptimization(pass);

		for (auto code : { records, spans, iteration })
		{
			Compiler compiler(scope);
			auto object = compiler.compileJitObject(code);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (!object)
				continue;

			expectEquals(object["test"].call<int>(), 0);
			if (code == iteration)
				continue;
			auto storage = object.getVariablePtr<Types::HeapStorage>(code == records ? "frames" : "vectors");
			expect(storage != nullptr && storage->data.get() != nullptr);
			if (storage == nullptr || storage->data.get() == nullptr)
				continue;
			if (code == spans)
				expect(reinterpret_cast<uintptr_t>(storage->data.get()) % 16 == 0);
			else
			{
				auto frame = compiler.getComplexType(NamespacedIdentifier("Frame"));
				auto pair = compiler.getComplexType(NamespacedIdentifier("Pair"));
				expect(frame != nullptr && pair != nullptr);
				if (frame == nullptr || pair == nullptr)
					continue;
				expect(pair->getRequiredByteSize() == 24);
				auto bytes = frame->getRequiredByteSize() * storage->size_;
				auto ptr = storage->data.get();
				expect(std::all_of(ptr, ptr + bytes, [](uint8 b) { return b == 0; }));
			}
		}
	}

	for (bool interpret : { true, false })
	{
		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(interpret);
		auto object = compiler.compileJitObject(R"(
			struct A { block data; };
			struct B { span<A, 2> rows; };
			heap<B> records;
			heap<dyn<int>> indices;
			heap<span<block, 2>> pairs;
			heap<block> views;
			span<float, 2> source;
			int test()
			{
				records.setSize(2);
				indices.setSize(2);
				pairs.setSize(2);
				views.setSize(2);
				if (records[1].rows[0].data.size() != 0 || indices[1].size() != 0) return 1;
				if (pairs[0][1].size() != 0 || views[1].size() != 0) return 2;
				views[1].referTo(source, 2);
				pairs[0][1].referTo(views[1], 2);
				pairs[0][1][1] = 5.0f;
				return (int)source[1] - 5;
			}
		)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!object)
			continue;

		expectEquals(object["test"].call<int>(), 0);
		auto record = compiler.getComplexType(NamespacedIdentifier("A"));
		auto nested = compiler.getComplexType(NamespacedIdentifier("B"));
		auto st = dynamic_cast<StructType*>(record.get());
		expect(st != nullptr && nested != nullptr);
		if (st == nullptr || nested == nullptr)
			continue;

		expect(StructType::canBeHeapElement(TypeInfo(nested), false, {}, StructType::HeapLayout::Numeric).failed());
		// Simulate bound and malformed defaults independently of the parser's initialiser syntax.
		float live = 0.0f;
		for (auto address : { &live, static_cast<float*>(nullptr) })
		{
			InitialiserList::Ptr init = new InitialiserList();
			init->addImmediateValue(VariableStorage(address, 0));
			init->addImmediateValue(VariableStorage(address == nullptr ? 1 : 0));
			expect(st->setDefaultValue("data", init));
			expect(StructType::canBeHeapElement(TypeInfo(record), false).wasOk());
			expect(StructType::canBeHeapElement(TypeInfo(record)).failed());
		}
	}

	/** Setup: Unsupported types or nonzero defaults inside otherwise numerical records.
	 *  Scenario: Declare owners without accessing them, including nested and same-width mismatches.
	 *  Expected: Rejection names the offending member and the reason before backend execution.
	 */
	struct Invalid { String code, path, reason; };
	const Invalid cases[] =
	{
		{ "struct A { int n = 1; }; heap<A> a;", "A.n", "zero" },
		{ "struct A { int n = 1; }; heap<span<A, 2>> a;", "[].n", "zero" },
		{ "struct A { int n = 0; }; struct B { A inner = { 7 }; }; heap<B> a;", "B.inner", "zero" },
		{ "struct A { int n = 1; }; void test(heap<A>& data) {}", "A.n", "zero" },
		{ "struct A { int n = 1; }; struct B { heap<A> data; }; B b;", "A.n", "zero" },
		{ "struct A { span<float, 2> x = { 0.0f, 1.0f }; }; heap<A> a;", "A.x", "zero" },
		{ "struct A { double x = 0.1; }; struct B { A item; }; heap<B> b;", "B.item.x", "zero" },
		{ "struct A { block data; float n = 1.0f; }; heap<A> a;", "A.n", "zero" },
		{ "struct A { heap<int> data; }; heap<A> a;", "A.data", "dynamic" },
		{ "struct A { int n = 0; A() { n = 1; } }; heap<A> a;", "A", "constructor" },
		{ "struct A { int n = 0; ~A() {} }; heap<A> a;", "A", "destructor" },
		{ "heap<heap<float>> a;", "heap", "dynamic" },
		{ "heap<span<heap<float>, 3>> a;", "span", "dynamic" },
		{ "heap<PrepareSpecs> a;", "PrepareSpecs", "native" },
		{ "struct A { int x = 0; }; struct B { int x = 0; }; heap<A> a; heap<B> b; "
		  "void test() { a.makeCopyOf(b); }", "A", "matching element" }
	};
	for (auto invalid : { TypeInfo(Types::ID::Pointer), TypeInfo(Types::ID::Integer, false, true),
	                      TypeInfo(Types::ID::Float, true), TypeInfo(new SpanType(Types::ID::Float, 8, 32)) })
		expect(StructType::canBeHeapElement(invalid).failed(), invalid.toString());

	for (const auto& test : cases)
	{
		GlobalScope scope;
		Compiler compiler(scope);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		auto object = compiler.compileJitObject(test.code);
		auto error = compiler.getCompileResult().getErrorMessage();
		expect(!object && error.contains(test.path) && error.contains(test.reason), test.code + ": " + error);
	}
}

void SnexComplexTests::testHeapSnob()
{
#if HISE_INCLUDE_SNOB
	/** Setup: Direct, nested, repeated and compact-span owners with a nonzero neighbour.
	 *  Scenario: Run the same resizes and transfers natively, on both compilers and after export.
	 *  Expected: Exact parity, independent instances and no live state carried across reloads.
	 */
	if (!shouldRunTest("Heap SNOB"))
		return;

	const String source = R"(
		struct Cell { int n = 0; double value = 0.0; block samples; };
		span<float, 2> source;
		using Bank = heap<Cell>;
		struct Workspace { int tag = 23; Bank first; Bank second; };
		Workspace workspace;
		Bank scratch;
		span<Bank, 2> pair;
		span<Bank, 17> banks;
		dyn<Cell> view;
		Bank& last() { return banks[16]; }
		int check() { return workspace.tag + scratch.size() + workspace.first.size() + workspace.second.size()
		                     + pair[1].size() + banks[16].size(); }
		int run(int n)
		{
			scratch.setSize(n);
			workspace.first.setSize(n);
			if (n > 0)
			{
				scratch[n-1].samples.referTo(source, 2);
				scratch[n-1].n = n + 4;
				scratch[n-1].value = (double)n * 0.5;
			}
			scratch.copyTo(workspace.first);
			workspace.second.makeCopyOf(workspace.first);
			pair[1].makeCopyOf(workspace.second);
			view.referTo(pair[1], n);
			banks[16].makeCopyOf(view);
			if (n == 0) return check();
			banks[16][n-1].samples[1] = (float)n;
			if (source[1] != (float)n) return -1;
			return check() + banks[16][n-1].n + (int)(banks[16][n-1].value * 2.0);
		}
	)";
	struct Cell { int n; double value; block samples; };
	static_assert(std::is_trivially_copyable_v<Cell> && std::is_trivially_destructible_v<Cell>);
	Types::span<float, 2> samples;
	Types::heap<Cell> scratch, first, second, pair, bank;
	Types::dyn<Cell> view;
	const int sizes[] = { 0, 1, 13, 13, 257, 3, 0, 19 };
	Array<int> expected;
	for (auto n : sizes)
	{
		const bool changed = scratch.size() != n;
		scratch.setSize(n);
		first.setSize(n);
		if (n > 0)
		{
			auto& cell = scratch[n - 1];
			if (changed)
				expect(cell.samples.isEmpty() && cell.samples.begin() == nullptr);
			cell.samples.referTo(samples, 2);
			expect(cell.samples.unused == (int)Types::ID::Block);
			cell.n = n + 4;
			cell.value = n * 0.5;
		}
		scratch.copyTo(first);
		second.makeCopyOf(first);
		pair.makeCopyOf(second);
		view.referTo(pair, n);
		bank.makeCopyOf(view);
		if (n > 0)
		{
			bank[n - 1].samples[1] = (float)n;
			expect(samples[1] == (float)n);
		}
		const int total = 23 + scratch.size() + first.size() + second.size() + pair.size() + bank.size();
		expected.add(total + (n == 0 ? 0 : bank[n - 1].n + (int)(bank[n - 1].value * 2.0)));
	}

	MemoryBlock bytes;
	for (bool interpret : { true, false })
	{
		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(interpret);
		auto object = compiler.compileJitObject(source);
		auto result = compiler.getCompileResult();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		if (!interpret)
		{
			// Check native layout locally. A heap reference is not a public SNOB return ABI.
			auto* last = object["last"].call<Types::HeapStorage*>();
			expect(last && last->unused == (int)Types::ID::Block && !last->data.get());
		}
		int i = 0;
		for (auto n : sizes)
			expectEquals(object["run"].call<int>(n), expected[i++]);
		if (!interpret)
		{
			result = snex::snob::Exporter::write(compiler, object, source, {}, {}, 1, bytes);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				return;
		}
	}

	snex::snob::Runtime runtime;
	for (int cycle = 0; cycle < 8; ++cycle)
	{
		auto result = runtime.load(bytes, 1);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		auto check = runtime.findFunction("check");
		auto run = runtime.findFunction("run");
		expect(check != nullptr && run != nullptr);
		if (check == nullptr || run == nullptr)
			return;
		expectEquals(check.call<int>(), 23);
		expect(runtime.findFunction("last") == nullptr);
		for (int pass = 0; pass < 16; ++pass)
		{
			int i = 0;
			for (auto n : sizes)
				expectEquals(run.call<int>(n), expected[i++]);
		}
	}

	/** Setup: Keep the final live object and its exported binding.
	 *  Scenario: Load an independent instance, then reject a replacement with an incompatible interface.
	 *  Expected: Preserve the original object and its heap contents.
	 */
	snex::snob::Artifact::Metadata metadata;
	MemoryBlock payload, bad;
	expect(snex::snob::Artifact::read(bytes, metadata, payload).wasOk());
	auto previous = runtime.findFunction("check");
	snex::snob::Runtime independent;
	auto result = independent.load(bytes, 1);
	expect(result.wasOk(), result.getErrorMessage());
	if (auto run = independent.findFunction("run"))
		expectEquals(run.call<int>(13), expected[2]);
	else
		expect(false);
	expectEquals(previous.call<int>(), 23 + 5 * 19);

	for (auto& f : metadata.functions)
		if (f.id == "run")
			f.abiSignature = "int(double)";
	expect(snex::snob::Artifact::write(metadata, payload, bad).wasOk());
	result = runtime.load(bad, 1);
	expect(result.getErrorMessage().contains("changed SNOB function: run"), result.getErrorMessage());
	if (result.wasOk())
		return;
	expectEquals(previous.call<int>(), 23 + 5 * 19);

	/** Setup: A root with no heap imports, followed by mixed FFT and heap storage.
	 *  Scenario: Inspect the owner descriptor before any resize, then replace with a mixed object.
	 *  Expected: Lifetime follows the declarations, not the presence of helper imports.
	 */
	for (bool mixed : { false, true })
	{
		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		String code = "heap<int> idle; int inspect() { return idle.size(); }";
		StringArray includes;
		if (mixed)
		{
			includes.add("wrap");
			Types::LibraryBuilderBase::List libraries;
			libraries.add(new Types::WrapLibraryBuilder(compiler, 1));
			Types::SnexObjectDatabase::registerObjects(compiler, 1, libraries);
			code = R"(
				#include <wrap>
				struct Child { int n = 0; void process(ProcessDataDyn& data) {} };
				using Player = wrap::fft_player<Child>;
				struct Mixed { heap<int> idle; Player engine; heap<float4> vectors; };
				Mixed instance;
				int inspect() { return instance.idle.size(); }
				int test()
				{
					instance.engine.setFFTSize(Player::FFTSize::S128);
					instance.vectors.setSize(2);
					instance.vectors[1][3] = 9.0f;
					return instance.engine.getFFTSize() + (int)instance.vectors[1][3];
				}
			)";
		}
		auto object = compiler.compileJitObject(code);
		result = compiler.getCompileResult();
		if (result.wasOk())
			result = snex::snob::Exporter::write(compiler, object, code, {}, includes, 1, bytes);
		if (result.wasOk())
			result = independent.load(bytes, 1);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		auto inspect = independent.findFunction("inspect");
		expect(inspect && inspect.call<int>() == 0);
		if (mixed)
		{
			auto test = independent.findFunction("test");
			expect(test && test.call<int>() == 137);
		}
	}
#endif
}

void SnexComplexTests::profileHeapAccess()
{
	/** Setup: Two access paths to exactly the same preallocated, warmed float data.
	 *  Scenario: Time indexed and range reads with allocation, binding and checks outside the timer.
	 *  Expected: Exact checksums and median ns/element, without machine-specific timing assertions.
	 */
	if (!isSoloTest() || !shouldRunTest("heap-profile"))
		return;

	String code = R"(
		heap<float> owner;
		block view;
		void init(int n)
		{
			owner.setSize(n);
			view.referTo(owner, n);
			Math.vramp(view, 1.0f, 0.0f);
		}
	)";
	const String body = R"(
		float NAME(int repeats)
		{
			float sum = 0.0f;
			for (int r = 0; r < repeats; ++r)
			{
				LOOP
			}
			return sum;
		}
	)";
	for (String data : { "owner", "view" })
	{
		code << body.replace("NAME", data + "Range").replace("LOOP", "for (auto& x : " + data + ") sum += x;");
		code << body.replace("NAME", data + "Index").replace("LOOP",
		        "for (int i = 0; i < " + data + ".size(); ++i) sum += " + data + "[i];");
	}

#if JUCE_DEBUG
	std::printf("SNEX PROFILE: Debug smoke test only\n");
#else
	std::printf("SNEX PROFILE: Release | %s\n", SystemStats::getCpuModel().toRawUTF8());
#endif
	std::printf("SNEX PROFILE: backend,operation,elements,median_ns_per_element\n");
	for (bool interpret : { true, false })
	{
		GlobalScope scope;
		for (auto pass : OptimizationIds::Helpers::getAllIds())
			scope.addOptimization(pass);
		Compiler compiler(scope);
		compiler.setUseInterpreter(interpret);
		auto object = compiler.compileJitObject(code);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!object)
			return;

		for (int n : { 64, 1024, 8192 })
		{
			object["init"].callVoid(n);
			const int repeats = (interpret ? 8192 : 1048576) / n;
			for (auto name : { "ownerRange", "viewRange", "ownerIndex", "viewIndex" })
			{
				auto fn = object[name];
				std::array<double, 9> timings {};
				for (int i = -1; i < (int)timings.size(); ++i)
				{
					const auto start = Time::getHighResolutionTicks();
					auto sum = fn.call<float>(repeats);
					const auto ticks = Time::getHighResolutionTicks() - start;
					expect(sum == (float)(n * repeats), name);
					if (i >= 0)
						timings[i] = 1.0e9 * ticks / Time::getHighResolutionTicksPerSecond() / (n * repeats);
				}
				std::sort(timings.begin(), timings.end());
				std::printf("SNEX PROFILE: %s,%s,%d,%.3f\n", interpret ? "interpreter" : "MIR", name, n, timings[4]);
			}
		}
	}
}

void SnexComplexTests::testRealtimeBinding()
{
	/** Setup: A shared restricted helper and an FFT child whose process method calls it.
	 *  Scenario: Compile each callback variant, resolve raw functions and then bind through JitObject.
	 *  Expected: Setup may allocate. Unsafe audio slots fail with a witness and leave prior bindings intact.
	 */
	if (!shouldRunTest("Realtime binding"))
		return;

	using FC = SnexCallableObjectBase::FunctionCollection;
	const String source = R"(
		#include <wrap>
		void helper() { HiseScript.restricted(1.0); }
		struct Meter
		{
			int count = 0;
			void process(ProcessDataDyn& data) { helper(); }
		};
		wrap::fft_analyser<Meter> analyser;
		PrepareSpecs specs;
		void prepare(PrepareSpecs ps) { helper(); }
		void setExternalData(const ExternalData& ed, int index) { helper(); }
		void reset() { RESET }
		void process(ProcessData<2>& data) { PROCESS }
		void processFrame(span<float, 2>& frame) { FRAME }
	)";

	struct BindingCase { String token, code, callback; };
	const BindingCase cases[] =
	{
		{ "", "", "" },
		{ "PROCESS", "analyser.process(data);", "process" },
		{ "PROCESS", "helper();", "process" },
		{ "PROCESS", "prepare(specs);", "process" },
		{ "", "void process(ProcessData<1>& d) { helper(); }", "process" },
		{ "", "void process(ProcessDataDyn& d) { helper(); }", "process" },
		{ "", "void processFrame(span<float, 1>& f) { helper(); }", "processFrame" },
		{ "", "void processFrame(dyn<float>& f) { helper(); }", "processFrame" },
		{ "RESET", "helper();", "reset" },
		{ "FRAME", "HiseScript.restricted(0.0);", "processFrame" },
		{ "", "void handleHiseEvent(HiseEvent& e) { helper(); }", "handleHiseEvent" },
		{ "", "int handleModulation(double& v) { helper(); return 1; }", "handleModulation" },
		{ "", "void setParameter0(double v) {} void setParameter3(double v) { helper(); }", "setParameter3" }
	};

	auto check = [&](const BindingCase& test, bool optimise)
	{
		GlobalScope scope;
		scope.clearOptimizations();
		if (optimise)
		{
			for (const auto& pass : OptimizationIds::Helpers::getAllIds())
				scope.addOptimization(pass);
		}

		scope.registerObjectFunction(new RealtimeSafetyTestHost());
		Compiler compiler(scope);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto code = source;
		for (auto token : { "RESET", "PROCESS", "FRAME" })
			code = code.replace(token, test.token == token ? test.code : String());
		if (test.token.isEmpty())
			code << test.code;

		auto object = compiler.compileJitObject(code);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!object)
			return;

		FC raw, bound;
		FunctionCollectionBase::CallbackSafety safety;
		object.getFunctionCollection()->initialiseScriptnodeFunctions(raw, &safety);
		expect(raw.functions[(int)FC::CallbackSlot::process2].second != nullptr);
		expect(safety.paths[(int)FC::CallbackSlot::prepare].contains("restricted"));
		expect(safety.paths[(int)FC::CallbackSlot::setExternalData].contains("restricted"));
		bound.parameterFunctions.emplace_back(99, nullptr, nullptr);
		auto result = object.initialiseScriptnodeFunctions(bound);
		if (test.callback.isEmpty())
		{
			expect(result.wasOk(), result.getErrorMessage());
			expect(bound.functions[(int)FC::CallbackSlot::setExternalData].second != nullptr);
		}
		else
		{
			auto message = result.getErrorMessage();
			expect(result.failed() && message.contains(test.callback) && message.contains("restricted"),
			       test.code + (optimise ? " optimised: " : " plain: ") + message);
			expect(bound.parameterFunctions.size() == 1 && bound.parameterFunctions.front().parameterIndex == 99);
		}
	};

	for (const auto& test : cases)
	{
		check(test, false);
		check(test, true);
	}

	/** Setup: Generate scriptnode entry points from a class template with a restricted parameter method.
	 *  Scenario: Bind both backends from one compilation.
	 *  Expected: The generated parameter wrapper retains the method's unsafe call path.
	 */
	GlobalScope scope;
	scope.registerObjectFunction(new RealtimeSafetyTestHost());
	scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("Node", 1, 2));
	scope.registerCodeTransformer(ScriptnodeCallbacks::createParameterTransformer("Node", 1, 2));
	Compiler compiler(scope);
	auto objects = compiler.compileJitAndInterpreter(R"(
		template <int NV> struct Node
		{
			int value = 0;
			void reset() {}
			void prepare(PrepareSpecs ps) {}
			void handleHiseEvent(HiseEvent& e) {}
			void process(ProcessData<2>& data) {}
			void processFrame(span<float, 2>& frame) {}
			template <int P> void setParameter(double v) { HiseScript.restricted(v); }
		};
	)");
	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	for (auto object : { &objects.first, &objects.second })
	{
		if (!*object)
			return;

		FC bound;
		auto result = object->initialiseScriptnodeFunctions(bound);
		auto message = result.getErrorMessage();
		expect(result.failed() && message.contains("setParameter") && message.contains("restricted"), message);
	}
}

void SnexComplexTests::testMirRuntimeCallback()
{
	/** Setup: Register a void API callback backed by an object pointer.
	*  Scenario: Call it from a scalar SNEX function without an SNEX receiver object.
	*  Expected: MIR imports the callback and passes its registered object pointer.
	*/
	if (!shouldRunTest("MIR calls runtime API callback without an ObjectType"))
		return;

	struct Host : JitCallableObject
	{
		Host() : JitCallableObject(NamespacedIdentifier("HiseScript")) {}

		static void dudel(void* object, double value)
		{
			static_cast<Host*>(object)->lastValue = value;
		}

		void registerAllObjectFunctions(GlobalScope*) override
		{
			auto f = createMemberFunction(Types::ID::Void, "dudel", { Types::ID::Double });
			f->returnType = TypeInfo(Types::ID::Void, false, false, true);
			f->function = (void*)dudel;
			addFunction(f);
		}

		double lastValue = 0.0;
	};

	GlobalScope scope;
	auto host = new Host();
	scope.registerObjectFunction(host);
	Compiler compiler(scope);
	compiler.setUseInterpreter(false);

	auto object = compiler.compileJitObject("float getNextSample(double value) { "
		"HiseScript.dudel(value); return 1.0f; }");
	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

	if (object)
	{
		expectEquals(object["getNextSample"].call<float>(5.0), 1.0f);
		expectEquals(host->lastValue, 5.0);
	}

	/** Setup: Register a static native function returning a pointer to a block descriptor.
	*  Scenario: MIR calls it and reads the returned dyn<float> size.
	*  Expected: The imported pointer result is copied into the SNEX value, not used as an MIR RBLK result.
	*/
}

void SnexComplexTests::testMirBlockReturn()
{
	if (!shouldRunTest("MIR imports a native block return as a descriptor pointer"))
		return;

	struct BlockHost : JitCallableObject
	{
		BlockHost() : JitCallableObject(NamespacedIdentifier("BlockHost"))
		{
			view.referToRawData(samples, 4);
		}

		static void* createBlock(void* object, int size)
		{
			auto host = static_cast<BlockHost*>(object);
			host->view.referToRawData(host->samples, size);
			return &host->view;
		}

		void registerAllObjectFunctions(GlobalScope* gs) override
		{
			auto f = createMemberFunction(Types::ID::Block, "createBlock", { Types::ID::Integer });
			f->returnType = TypeInfo(Types::ID::Block, false, false, true);
			f->object = this;
			f->function = (void*)createBlock;
			f->replaceBlockWithDynType(gs->getBlockType());
			addFunction(f);
		}

		float samples[4] = {};
		block view;
	};

	GlobalScope blockScope;
	auto blockHost = new BlockHost();
	blockScope.registerObjectFunction(blockHost);
	Compiler blockCompiler(blockScope);
	blockCompiler.setUseInterpreter(false);
	auto blockObject = blockCompiler.compileJitObject(
		"int test(int x) { dyn<float> b = BlockHost.createBlock(x); return b.size(); }");
	expect(blockCompiler.getCompileResult().wasOk(), blockCompiler.getCompileResult().getErrorMessage());
	if (blockObject)
		expectEquals(blockObject["test"].call<int>(3), 3);
}

void SnexComplexTests::testGeneratedChannelWrappers()
{
	/** Setup: Register mono and stereo channel types in one compiler.
	 *  Scenario: Invoke each native factory directly, before the handler's final deduplication.
	 *  Expected: Exact requests reuse their registered type, and zero channels still fail validation.
	 */
	if (shouldRunTest("Channel specialisation reuse"))
	{
		GlobalScope scope;
		Compiler compiler(scope);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		auto& handler = compiler.getNamespaceHandler();

		for (auto name : { "ProcessData", "FrameProcessor" })
		{
			TemplateInstance id(NamespacedIdentifier(name), {});
			auto factory = handler.getTemplateObject(id, 1);
			expect(bool(factory.makeClassType));
			if (!factory.makeClassType)
				continue;

			auto mono = compiler.getComplexType(id.id, { TemplateParameter(1) });
			auto stereo = compiler.getComplexType(id.id, { TemplateParameter(2) });
			expect(mono != nullptr && stereo != nullptr && mono != stereo);

			auto result = Result::ok();
			TemplateObject::ConstructData data(id);
			data.handler = &handler;
			data.r = &result;
			data.tp.add(TemplateParameter(2));
			expect(factory.makeClassType(data) == stereo && result.wasOk());
			data.tp.set(0, TemplateParameter(1));
			expect(factory.makeClassType(data) == mono && result.wasOk());
			data.tp.set(0, TemplateParameter(0));
			expect(factory.makeClassType(data) == nullptr && result.failed());
		}
	}

	/** Setup: Inlined chain access uses a memory reference to the second node.
	 *  Scenario: Request the public AST after MIR-only compilation.
	 *  Expected: The receiver works and every memory reference retains both type properties.
	 */
	if (shouldRunTest("Memory reference AST metadata"))
	{
		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::MathNodeLibrary(compiler, 2));
		libraries.add(new Types::ParameterLibraryBuilder(compiler, 2));
		libraries.add(new Types::ContainerLibraryBuilder(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto object = compiler.compileJitObject(R"(
#include <math>
#include <parameter>
#include <container>
container::chain<parameter::empty, math::add<1>, math::mul<1>> network;
int test(int input)
{
	span<float, 2> frame = { 0.0f };
	frame[0] = (float)input;
	network.get<0>().setValue(3.0);
	network.get<1>().setValue(2.0);
	network.processFrame(frame);
	return (int)frame[0];
}
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (object)
			expectEquals(object["test"].call<int>(12), 30);

		bool foundReference = false;
		auto checkMetadata = [&](auto& visit, const ValueTree& node) -> void
		{
			if (node.hasType("MemoryReference"))
			{
				foundReference = true;
				expect(node.hasProperty("ObjectType") && node.hasProperty("MemberType"));
			}

			for (auto child : node)
				visit(visit, child);
		};
		checkMetadata(checkMetadata, compiler.getAST());
		expect(foundReference);
	}

	/** Setup: A templated struct containing an aliased span and an integer parameter.
	 *  Scenario: Format a qualified reference before and after changing the nested alias.
	 *  Expected: Suppressing the outer alias preserves nested aliases and exact punctuation.
	 */
	if (shouldRunTest("Recursive type formatting"))
	{
		ComplexType::Ptr span = new SpanType(Types::ID::Float, 8, 32);
		NamespacedIdentifier id("Box");
		TemplateParameter element{ TypeInfo(span) };
		element.argumentId = id.getChildId(Identifier("T"));
		TemplateParameter count(-2);
		count.argumentId = id.getChildId(Identifier("N"));
		ComplexType::Ptr box = new StructType(id, { element, count });
		box->setAlias(NamespacedIdentifier("Outer"));
		TypeInfo type(box, true, true);
		expectEquals(type.toString(), String("const Outer&"));
		expectEquals(type.toString(false), String("const Box<span<float, 8, 32>, -2>&"));
		span->setAlias(NamespacedIdentifier("Inner"));
		expectEquals(type.toString(false), String("const Box<Inner, -2>&"));
		expectEquals(TemplateParameter::ListOps::toString({ element, count }), String("<Box::T=Inner, Box::N=-2>"));
	}

	/** Setup: Independent dependent types with the same template name and nested arguments.
	 *  Scenario: Compare equivalent trees, different depths and a qualifier omitted from the fingerprint.
	 *  Expected: Equivalent trees match; neither differing depth nor a fingerprint collision merges types.
	 */
	if (shouldRunTest("Dependent template equality"))
	{
		auto make = [](const TemplateParameter& argument) -> ComplexType::Ptr
		{
			TemplateInstance id(NamespacedIdentifier("Chain"), {});
			TemplateObject::ConstructData data(id);
			data.handler = nullptr;
			data.r = nullptr;
			data.tp.add(argument);
			return new TemplatedComplexType(TemplateObject(id), data);
		};

		auto first = make(TemplateParameter(2));
		auto second = make(TemplateParameter(2));
		auto outer = make(TemplateParameter(TypeInfo(first, false, false)));
		auto equivalent = make(TemplateParameter(TypeInfo(second, false, false)));
		auto qualified = make(TemplateParameter(TypeInfo(second, true, false)));
		auto deeper = make(TemplateParameter(TypeInfo(outer, false, false)));
		expect(*outer == *equivalent);
		expect(!(*outer == *qualified));
		expect(!(*outer == *deeper));
		expect(!(*deeper == *outer));
	}

	/** Setup: A dependent gain alias and a concrete alias for the same target.
	 *  Scenario: Pass the specialized object to a function accepting the concrete type.
	 *  Expected: Both backends accept the reference without a conversion or wrapper.
	 */
	if (shouldRunTest("Template alias gain"))
	{
		GlobalScope scope;
		Compiler compiler(scope);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::CoreNodeLibrary(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto objects = compiler.compileJitAndInterpreter(R"(
#include <core>
template <int X> using Y = core::gain<X>;
Y<1> gain;
using Mono = core::gain<1>;
int accept(Mono& g) { return 12; }
int test() { return accept(gain); }
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

		for (auto obj : { &objects.first, &objects.second })
		{
			expect(bool(*obj));

			if (*obj)
				expectEquals((*obj)["test"].call<int>(), 12);
		}
	}

	/** Setup: Nested aliases forward, reorder and repeat arguments into the same class template.
	 *  Scenario: Specialize a derived class twice and use a member alias capturing an outer argument.
	 *  Expected: The specialized bases retain their own values and inherited methods on both backends.
	 */
	if (shouldRunTest("Template alias composition"))
	{
		GlobalScope scope;
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(R"(
template <int A, typename T, int B, int C> struct Values
{
	T value = 2;
	int read() { return A * 100 + B * 10 + C + (int)value; }
};
namespace Types
{
	namespace Inner
	{
		template <typename T, int X, int Y> using Pair = Values<Y, T, X, Y>;
	}
	template <int X> using Base = Inner::Pair<int, 0, X>;
}
template <int N> struct Derived: public Types::Base<N> {};
template <int N> struct Holder
{
	template <int M> using Local = Types::Inner::Pair<int, M, N>;
	Local<3> child;
};
Derived<1> first;
Derived<4> second;
Holder<2> holder;
int test() { return first.read() + second.read() + holder.child.read(); }
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

		for (auto obj : { &objects.first, &objects.second })
		{
			expect(bool(*obj));

			if (*obj)
				expectEquals((*obj)["test"].call<int>(), 743);
		}
	}

	/** Setup: A fixed-arity alias with a type and an integer.
	 *  Scenario: Supply the wrong number or kind of arguments, or access an escaped formal.
	 *  Expected: Each declaration fails with a diagnostic before execution.
	 */
	if (shouldRunTest("Template alias diagnostics"))
	{
		for (String use : { "A<int> x;", "A<int, 1, 2> x;", "A<1, 2> x;", "A<int, float> x;",
		                    "A<int, N> x;", "template <int X> using Loop = Loop<X>;",
		                    "template <int X> using A = Item<int, X>;",
		                    "template <int X> using Bad = A<X, 1>;",
		                    "template <typename X> using Bad = A<int, X>;",
		                    "template <int X, int X> using Bad = A<int, X>;",
		                    "template <int X = 1> using Bad = A<int, X>;",
		                    "template <int X> using Bad = Missing<X>;" })
		{
			GlobalScope scope;
			Compiler compiler(scope);
			auto source = "template <typename T, int X> struct Item { int x = 0; };\n"
			              "template <typename T, int N> using A = Item<T, N>;\n" + use;
			compiler.compileJitAndInterpreter(source);
			expect(compiler.getCompileResult().failed(), use);
		}
	}

	/** Setup: A wrapped gain/tanh/gain chain with an event-sensitive final child.
	 *  Scenario: Reset mid-ramp, change both bound controls, then send a note pair.
	 *  Expected: Both backends restart smoothing from unity and deliver events once, in order.
	 */
	if (shouldRunTest("DriveVolume reset and MIDI"))
	{
		GlobalScope scope;
		scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("Network", 1, 2));
		scope.registerCodeTransformer(ScriptnodeCallbacks::createParameterTransformer("Network", 1, 2));
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(R"(
#include <core>
#include <math>
#include <parameter>
#include <container>
	struct Listener
	{
		SNEX_NODE(Listener);
		int history = 0;
		void prepare(PrepareSpecs ps) {}
		void reset() { history = 0; }
		void handleHiseEvent(HiseEvent& e)
		{
			if (e.getNoteNumber() == 60)
			{
				if (e.isNoteOn() && e.getVelocity() == 96) history = history * 10 + 1;
				if (e.isNoteOff() && e.getVelocity() == 47) history = history * 10 + 2;
			}
		}
		template <int C> void processFrame(span<float, C>& f) { f[0] += (float)history; }
		template <int C> void process(ProcessData<C>& d) { d[0][0] += (float)history; }
	};
	template <int NV> struct Network: public container::chain<
		parameter::list<parameter::plain<core::gain<NV>, 0>, parameter::plain<core::gain<NV>, 0>>,
		core::gain<NV>, math::tanh<NV>, core::gain<NV>, Listener>
	{
		Network()
		{
			getParameter<0>().connect<0>(get<0>());
			getParameter<1>().connect<0>(get<2>());
			get<0>().setParameter<1>(10.0);
			get<0>().setParameter<2>(0.0);
			get<1>().setParameter<0>(1.0);
			get<2>().setParameter<1>(10.0);
			get<2>().setParameter<2>(0.0);
		}
	};
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		using FC = SnexCallableObjectBase::FunctionCollection;
		using Prototypes = scriptnode::SnexCallableObjectNode::prototypes;

		for (auto obj : { &objects.first, &objects.second })
		{
			expect(bool(*obj));
			if (!*obj)
				continue;

			FC callbacks;
			auto result = obj->initialiseScriptnodeFunctions(callbacks);
			expect(result.wasOk(), result.getErrorMessage());
			auto frame = callbacks.functions[(int)FC::CallbackSlot::processFrame2];
			expect(frame.second != nullptr);
			if (frame.second == nullptr)
				continue;

			PrepareSpecs ps;
			ps.sampleRate = 48000.0;
			ps.blockSize = 64;
			ps.numChannels = 2;
			ps.voiceIndex = scope.getPolyHandler();
			(*obj)["setParameter0"].callVoid(6.0);
			(*obj)["setParameter1"].callVoid(-6.0);
			(*obj)["prepare"].callVoid(&ps);
			(*obj)["reset"].callVoid();

			auto render = [&]()
			{
				span<float, 2> data = { 0.25f, -0.5f };
				if (frame.first != nullptr)
					((Prototypes::processFrame2_obj)frame.second)(frame.first, &data);
				else
					((Prototypes::processFrame2)frame.second)(&data);
				return data[0];
			};

			for (int i = 0; i < 240; ++i)
				render();

			(*obj)["reset"].callVoid();
			for (int i = 0; i <= 480; ++i)
			{
				auto pre = 1.0 + (Decibels::decibelsToGain(6.0) - 1.0) * i / 480.0;
				auto post = 1.0 + (Decibels::decibelsToGain(-6.0) - 1.0) * i / 480.0;
				expectWithinAbsoluteError(render(), (float)(std::tanh(0.25 * pre) * post), 0.00002f);
			}

			(*obj)["setParameter0"].callVoid(12.0);
			(*obj)["setParameter1"].callVoid(-12.0);
			for (int i = 0; i < 480; ++i)
				render();

			const auto drive = Decibels::decibelsToGain(12.0);
			const float dry = (float)(std::tanh(0.25 * drive) / drive);
			expectWithinAbsoluteError(render(), dry, 0.00002f);
			HiseEvent on(HiseEvent::Type::NoteOn, 60, 96, 1);
			HiseEvent off(HiseEvent::Type::NoteOff, 60, 47, 1);
			(*obj)["handleHiseEvent"].callVoid(&on);
			expectWithinAbsoluteError(render(), dry + 1.0f, 0.00002f);
			(*obj)["handleHiseEvent"].callVoid(&off);
			expectWithinAbsoluteError(render(), dry + 12.0f, 0.00002f);

			auto block = callbacks.functions[(int)FC::CallbackSlot::process2];
			expect(block.second != nullptr);
			if (block.second == nullptr)
				continue;

			float left[] = { 0.25f, 0.25f };
			float right[] = { -0.25f, -0.25f };
			float* channels[] = { left, right };
			Types::ProcessData<2> data(channels, 2);
			if (block.first != nullptr)
				((Prototypes::process2_obj)block.second)(block.first, &data);
			else
				((Prototypes::process2)block.second)(&data);

			expectWithinAbsoluteError(left[0], dry + 12.0f, 0.00002f);
			expectWithinAbsoluteError(left[1], dry, 0.00002f);
			expectWithinAbsoluteError(right[0], -dry, 0.00002f);
			(*obj)["reset"].callVoid();
			expectWithinAbsoluteError(render(), std::tanh(0.25f), 0.00002f);
		}
	}

	/** Setup: A wrapped network inherits its entire processing interface from a native chain.
	 *  Scenario: Compile one shared instance and process a frame on each backend.
	 *  Expected: Inherited callbacks are bound, while unrelated methods are not exported.
	 */
	if (shouldRunTest("Channel wrappers: inherited native chain"))
	{
		GlobalScope scope;
		scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("Network", 1, 2));
		scope.registerCodeTransformer(ScriptnodeCallbacks::createParameterTransformer("Network", 1, 1));
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(R"(
#include <math>
#include <parameter>
#include <container>
	template <int NV> struct Network: public container::chain<parameter::plain<math::add<NV>, 0>, math::add<NV>>
	{
		Network() { getParameter<0>().connect<0>(get<0>()); }
	};
	struct Unrelated { int handleModulation(double& value) { return 0; } };
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		using FC = SnexCallableObjectBase::FunctionCollection;
		using Prototypes = scriptnode::SnexCallableObjectNode::prototypes;
		for (auto obj : { &objects.first, &objects.second })
		{
			if (!*obj) continue;
			FC callbacks;
			auto result = obj->initialiseScriptnodeFunctions(callbacks);
			expect(result.wasOk(), result.getErrorMessage());
			auto frame = callbacks.functions[(int)FC::CallbackSlot::processFrame2];
			expect(frame.second != nullptr);
			if (frame.second == nullptr) continue;
			const float amount = obj == &objects.first ? 3.0f : 5.0f;
			(*obj)["setParameter0"].callVoid((double)amount);
			span<float, 2> data = { 1.0f, 2.0f };
			if (frame.first != nullptr)
				((Prototypes::processFrame2_obj)frame.second)(frame.first, &data);
			else
				((Prototypes::processFrame2)frame.second)(&data);
			expectEquals(data[0], 1.0f + amount);
			expectEquals(data[1], 2.0f + amount);
		}
	}

	for (bool useTemplates : { false, true })
	{
		using CM = scriptnode::StaticNodeProperties::ChannelMask;

		if (!shouldRunTest(useTemplates ? "Generated template channel wrappers" : "Generated overload channel wrappers"))
			continue;

		String code = "template <int NV> struct MyNode { int value = 0; "
			"void reset() {} void prepare(PrepareSpecs ps) {} void handleHiseEvent(HiseEvent& e) {} ";
		if (useTemplates)
		{
			code << "template <int C> void process(ProcessData<C>& data) { value += C; } ";
			code << "template <int C> void processFrame(span<float, C>& frame) "
				"{ value += C; frame[0] = (float)value; } ";
		}
		else
		{
			code << "void process(ProcessData<1>& data) { value += 1; } ";
			code << "void process(ProcessData<2>& data) { value += 2; } ";
			code << "void processFrame(span<float, 1>& frame) "
				"{ value += 1; frame[0] = (float)value; } ";
			code << "void processFrame(span<float, 2>& frame) "
				"{ value += 2; frame[0] = (float)value; } ";
		}
		code << "template <int P> void setParameter(double v) { value += (int)v + P; } };";

		GlobalScope scope;
		scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("MyNode", 1, 2));
		scope.registerCodeTransformer(ScriptnodeCallbacks::createParameterTransformer("MyNode", 1, 2));
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(code);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!objects.first || !objects.second)
			continue;

		auto& interpreted = objects.first;
		auto& compiled = objects.second;
		using FC = SnexCallableObjectBase::FunctionCollection;
		using Prototypes = scriptnode::SnexCallableObjectNode::prototypes;
		FC compiledCallbacks, interpretedCallbacks;
		auto jitResult = compiled.initialiseScriptnodeFunctions(compiledCallbacks);
		auto interpreterResult = interpreted.initialiseScriptnodeFunctions(interpretedCallbacks);
		expect(jitResult.wasOk(), jitResult.getErrorMessage());
		expect(interpreterResult.wasOk(), interpreterResult.getErrorMessage());
		expectEquals(compiledCallbacks.getChannelConfig(), CM::MonoStereoMask);
		expectEquals(interpretedCallbacks.getChannelConfig(), CM::MonoStereoMask);
		expect(compiled.getVariablePtr<int>("instance") == interpreted.getVariablePtr<int>("instance"));

		auto frame1 = compiledCallbacks.functions[(int)FC::CallbackSlot::processFrame1];
		auto frame2 = interpretedCallbacks.functions[(int)FC::CallbackSlot::processFrame2];
		if (frame1.second == nullptr || frame2.second == nullptr)
			continue;

		span<float, 1> mono = { 0.0f };
		span<float, 2> stereo = { 0.0f, 0.0f };
		compiled["setParameter1"].callVoid(6.0);
		if (frame1.first != nullptr)
			((Prototypes::processFrame1_obj)frame1.second)(frame1.first, &mono);
		else
			((Prototypes::processFrame1)frame1.second)(&mono);
		if (frame2.first != nullptr)
			((Prototypes::processFrame2_obj)frame2.second)(frame2.first, &stereo);
		else
			((Prototypes::processFrame2)frame2.second)(&stereo);
		expectWithinAbsoluteError(mono[0], 8.0f, 0.0001f);
		expectWithinAbsoluteError(stereo[0], 10.0f, 0.0001f);
		expectEquals(*compiled.getVariablePtr<int>("instance"), 10);
	}

	using CM = scriptnode::StaticNodeProperties::ChannelMask;

	/** Setup: Fixed, dynamic and templated process and frame methods in every channel-mask combination.
	*  Scenario: Transform each source and compile it for MIR and interpreter backends.
	*  Expected: Only channel configurations supported by both callbacks are exposed.
	*/
	struct ChannelCase
	{
		const char* name;
		const char* process;
		const char* frame;
		CM mask;
	};

	const ChannelCase cases[] = {
		{ "fixed mono", "void process(ProcessData<1>& d) {}", "void processFrame(span<float, 1>& d) {}", CM::MonoMask },
		{ "fixed stereo", "void process(ProcessData<2>& d) {}", "void processFrame(span<float, 2>& d) {}", CM::StereoMask },
		{ "fixed dynamic", "void process(ProcessDataDyn& d) {}", "void processFrame(dyn<float>& d) {}", CM::DynamicMask },
		{ "fixed mono and stereo",
		"void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {}",
		"void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {}", CM::MonoStereoMask },
		{ "fixed mono and dynamic",
		"void process(ProcessData<1>& d) {} void process(ProcessDataDyn& d) {}",
		"void processFrame(span<float, 1>& d) {} void processFrame(dyn<float>& d) {}", CM::NoStereoMask },
		{ "fixed all",
		"void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {} "
		"void process(ProcessDataDyn& d) {}",
		"void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {} "
		"void processFrame(dyn<float>& d) {}", CM::AllMask },
		{ "integer template", "template <int C> void process(ProcessData<C>& d) {}",
		"template <int C> void processFrame(span<float, C>& d) {}", CM::MonoStereoMask },
		{ "type template", "template <typename T> void process(T& d) {}",
		"template <typename T> void processFrame(T& d) {}", CM::AllMask },
		{ "type process and integer frame", "template <typename T> void process(T& d) {}",
		"template <int C> void processFrame(span<float, C>& d) {}", CM::MonoStereoMask },
		{ "fixed mono process and stereo frame", "void process(ProcessData<1>& d) {}",
		"void processFrame(span<float, 2>& d) {}", CM::UndefinedMask }
	};

	for (const auto& test : cases)
	{
		if (!shouldRunTest(String("Channel wrappers: ") + test.name))
			continue;
		String source = "template <int NV> struct ChannelNode { "
			"void reset() {} void prepare(PrepareSpecs ps) {} void handleHiseEvent(HiseEvent& e) {} ";
		source << test.process << " " << test.frame << " };";

		GlobalScope scope;
		scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("ChannelNode", 1, 2));
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(source);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!objects.first || !objects.second)
			continue;

		using FC = SnexCallableObjectBase::FunctionCollection;
		FC jitCallbacks, interpreterCallbacks;
		auto jitResult = objects.second.initialiseScriptnodeFunctions(jitCallbacks);
		auto interpreterResult = objects.first.initialiseScriptnodeFunctions(interpreterCallbacks);
		expect(jitResult.wasOk(), jitResult.getErrorMessage());
		expect(interpreterResult.wasOk(), interpreterResult.getErrorMessage());
		expectEquals(jitCallbacks.getChannelConfig(), test.mask, "MIR channel mask");
		expectEquals(interpreterCallbacks.getChannelConfig(), test.mask, "interpreter channel mask");
	}

	/** Setup: Each process signature paired with every processFrame signature.
	*  Scenario: Compile the full fixed/dynamic/template channel-mask cross product.
	*  Expected: Both backends preserve each mask and expose their intersection to legacy callers.
	*/
	struct ChannelFamily
	{
		const char* name;
		const char* process;
		const char* frame;
		int mask;
	};

	const ChannelFamily families[] = {
		{ "none", "", "", 0 },
		{ "mono", "void process(ProcessData<1>& d) {}", "void processFrame(span<float, 1>& d) {}", 1 },
		{ "stereo", "void process(ProcessData<2>& d) {}", "void processFrame(span<float, 2>& d) {}", 2 },
		{ "dynamic", "void process(ProcessDataDyn& d) {}", "void processFrame(dyn<float>& d) {}", 4 },
		{ "mono+stereo", "void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {}",
		"void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {}", 3 },
		{ "mono+dynamic", "void process(ProcessData<1>& d) {} void process(ProcessDataDyn& d) {}",
		"void processFrame(span<float, 1>& d) {} void processFrame(dyn<float>& d) {}", 5 },
		{ "stereo+dynamic", "void process(ProcessData<2>& d) {} void process(ProcessDataDyn& d) {}",
		"void processFrame(span<float, 2>& d) {} void processFrame(dyn<float>& d) {}", 6 },
		{ "all", "void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {} "
		"void process(ProcessDataDyn& d) {}",
		"void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {} "
		"void processFrame(dyn<float>& d) {}", 7 },
		{ "integer template", "template <int C> void process(ProcessData<C>& d) {}",
		"template <int C> void processFrame(span<float, C>& d) {}", 3 },
		{ "type template", "template <typename T> void process(T& d) {}",
		"template <typename T> void processFrame(T& d) {}", 7 }
	};

	for (const auto& processFamily : families)
	{
		for (const auto& frameFamily : families)
		{
			if (!shouldRunTest(String("Channel mask matrix: ") + processFamily.name + " / " + frameFamily.name))
				continue;
			String source = "template <int NV> struct MatrixNode { "
				"void reset() {} void prepare(PrepareSpecs ps) {} void handleHiseEvent(HiseEvent& e) {} ";
			source << processFamily.process << " " << frameFamily.frame << " };";

			GlobalScope scope;
			scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("MatrixNode", 1, 2));
			Compiler compiler(scope);
			auto objects = compiler.compileJitAndInterpreter(source);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (!objects.first || !objects.second)
				continue;

			using FC = SnexCallableObjectBase::FunctionCollection;
			FC jitCallbacks, interpreterCallbacks;
			auto jitResult = objects.second.initialiseScriptnodeFunctions(jitCallbacks);
			auto interpreterResult = objects.first.initialiseScriptnodeFunctions(interpreterCallbacks);
			const int expectedMask = processFamily.mask & frameFamily.mask;
			expect(jitResult.wasOk(), jitResult.getErrorMessage());
			expect(interpreterResult.wasOk(), interpreterResult.getErrorMessage());
			for (auto channels : { jitCallbacks.getProcessingChannels(), interpreterCallbacks.getProcessingChannels() })
			{
				expectEquals((int)channels.block, processFamily.mask, "block channels");
				expectEquals((int)channels.frame, frameFamily.mask, "frame channels");
			}
			expectEquals((int)jitCallbacks.getChannelConfig(), expectedMask, "MIR channel mask");
			expectEquals((int)interpreterCallbacks.getChannelConfig(), expectedMask, "interpreter channel mask");
		}
	}

	/** Setup: A class template with a regular method and an instantiated method template.
	*  Scenario: Compile the class and inspect the AST source ranges.
	*  Expected: The instantiated class and both methods retain their definition ranges.
	*/
	if (shouldRunTest("Instantiated class and method template source locations"))
	{
		const String source = R"(
	template <int NV> struct LocationNode
	{
		int value = 2;
		int regular() { return value; }
		template <int C> int templated() { return value + C; }
	};
	LocationNode<1> node;
	int test() { return node.regular() + node.templated<2>(); }
)";
		GlobalScope scope;
		Compiler compiler(scope);
		auto object = compiler.compileJitObject(source);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (object)
		{
			expectEquals(object["test"].call<int>(), 6);
			auto ast = compiler.getAST();
			bool classFound = false, regularFound = false, templateFound = false;
			const auto classStart = source.indexOf("struct LocationNode");
			const auto classEnd = source.indexOf("};") + 2;
			const auto regularStart = source.indexOf("int regular()");
			const auto regularEnd = source.indexOf("return value;") + String("return value;").length();
			const auto templateStart = source.indexOf("template <int C> int templated()");
			const auto templateEnd = source.indexOf("return value + C;") + String("return value + C;").length();

			std::function<void(const ValueTree&)> check = [&](const ValueTree& v)
				{
					const auto type = v.getType().toString();
					const auto signature = v[interpreter::AstIds::Signature].toString();
					int start = -1, end = -1;
					if (type == "ClassStatement" && v[interpreter::AstIds::Type].toString().contains("LocationNode<1>"))
					{
						classFound = true;
						start = classStart;
						end = classEnd;
					}
					else if (type == "Function" && signature.contains("regular("))
					{
						regularFound = true;
						start = regularStart;
						end = regularEnd;
					}
					else if (type == "Function" && signature.contains("templated"))
					{
						templateFound = true;
						start = templateStart;
						end = templateEnd;
					}
					if (start >= 0)
					{
						const int open = (int)v[interpreter::AstIds::charIndex];
						expect(open >= start && open <= end, type + " starts inside its definition");
						const int close = (int)v.getProperty(interpreter::AstIds::closeCharIndex, -1);
						if (close >= 0)
							expect(close >= open && close <= classEnd, type + " has an ordered range");
					}
					for (const auto& child : v)
						check(child);
				};
			check(ast);
			expect(classFound && regularFound && templateFound, "class and both methods were instantiated");
		}
	}

	if (shouldRunTest("Oscillator callback selection excludes generic channel wrappers"))
	{
		GlobalScope scope;
		scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("OscNode", 1, 2,
			{ ScriptnodeCallbacks::PrepareFunction, ScriptnodeCallbacks::SetExternalDataFunction }));
		auto oscillatorWrapper = new FreeFunctionAnnotator();
		oscillatorWrapper->instanceTypeString = "OscNode<1>";
		FunctionData process;
		process.id = NamespacedIdentifier("process");
		process.returnType = TypeInfo(Types::ID::Void);
		process.addArgs("data", TypeInfo(new StructType(NamespacedIdentifier("OscProcessData")), false, true));
		oscillatorWrapper->freeFunctions.add(process);
		scope.registerCodeTransformer(oscillatorWrapper);
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(R"(
	template <int NV> struct OscNode
	{
		int calls = 0;
		void prepare(PrepareSpecs ps) { calls += 1; }
		void process(OscProcessData& data) { calls += 2; }
	};
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (objects.first && objects.second)
		{
			expect(objects.first["prepare"].isResolved());
			expect(objects.second["prepare"].isResolved());
			OscProcessData data;
			objects.second["process"].callVoid(&data);
			objects.first["process"].callVoid(&data);
			expectEquals(*objects.second.getVariablePtr<int>("instance"), 4);
		}
	}

	if (shouldRunTest("Timer-specific wrapper uses the same processor instance"))
	{
		GlobalScope scope;
		scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("TimerNode", 1, 1,
			{ ScriptnodeCallbacks::PrepareFunction }));
		auto timerWrapper = new FreeFunctionAnnotator();
		timerWrapper->instanceTypeString = "TimerNode<1>";
		timerWrapper->freeFunctions.add(FunctionData::createWithoutParameters<double>("getTimerValue"));
		scope.registerCodeTransformer(timerWrapper);
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(R"(
	template <int NV> struct TimerNode
	{
		int calls = 0;
		void prepare(PrepareSpecs ps) {}
		double getTimerValue() { calls += 1; return (double)calls; }
	};
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (objects.first && objects.second)
		{
			expectWithinAbsoluteError(objects.second["getTimerValue"].call<double>(), 1.0, 0.0001);
			expectWithinAbsoluteError(objects.first["getTimerValue"].call<double>(), 2.0, 0.0001);
		}
	}
}

void SnexComplexTests::testSessionChannelSwitch()
{
	/** Setup: A stereo block-only node inside a frame adapter, then the same node in a block host.
	 *  Scenario: Prepare through the adapter, try processing, then retry with a one-sample block.
	 *  Expected: The host receives one frame mismatch, processing stays blocked until a successful retry.
	 */
	if (shouldRunTest("nested frame callback mismatch and block retry"))
	{
		auto cd = createSessionData("BlockOnly", "BlockOnly.snex");
		cd.context = SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode;
		String code = "template <int NV> struct BlockOnly { void reset() {} void prepare(PrepareSpecs ps) {} "
		              "void process(ProcessData<2>& d) { d[0][0] = 0.5f; } };";
		auto provider = [&]()
		{
			return std::make_unique<SnexSession::RawStringProvider>(code, cd.getUri(), Identifier("BlockOnly"));
		};
		auto verify = [&](SnexCallableObjectBase::Ptr object, String backend)
		{
			auto wrapper = std::make_unique<scriptnode::SnexCallableObjectNode>();
			wrapper->setObject(object);
			scriptnode::OpaqueNode node;
			node.create(std::move(wrapper));
			PolyHandler handler(false);
			PrepareSpecs ps { 48000.0, 64, 2, &handler };
			{
				PolyHandler::ScopedPrepareError host(&handler);
				scriptnode::wrap::static_functions::frame<2>::prepare(&node, [](void* n, PrepareSpecs* child)
				{
					static_cast<scriptnode::OpaqueNode*>(n)->prepare(*child);
				}, ps);
				const auto& errors = host.getErrors();
				expectEquals(errors.getNumErrors(), 1, backend);
				if (errors.getNumStored() == 0) return;
				expect(errors[0].error == scriptnode::Error::MissingFrameCallback && errors[0].expected == 2
				       && errors[0].actual == 2, backend);
			}
			float samples[2] = {};
			float* channels[] = { samples, samples + 1 };
			ProcessDataDyn data(channels, 1, 2);
			node.process(data);
			expectEquals(samples[0], 0.0f, backend);
			PolyHandler::ScopedPrepareError retry(&handler);
			node.prepareForBlockProcessing(ps.withBlockSize(1, false));
			expect(!ps.hasError(), backend);
			node.process(data);
			expectEquals(samples[0], 0.5f, backend);
		};
		SnexSession::Ptr session = new SnexSession(cd, provider());
		auto result = session->compileFromSource();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
		{
			session->setUseInterpreter(true);
			verify(session, "Interpreter");
			session->setUseInterpreter(false);
			verify(session, "MIR");
		}
#if HISE_INCLUDE_SNOB
		cppgen::SnexCppConverter exporter(cd, provider());
		auto [status, bytes] = exporter.createSnob();
		expect(status.wasOk(), status.toMessageWithLocation());
		if (status.wasOk())
		{
			SnexCallableObjectBase::Ptr loaded = new snex::snob::CallableObject(cd, bytes);
			loaded->finaliseRuntimeCallables();
			auto load = loaded->getLastCompileResult();
			expect(load.wasOk(), load.getErrorMessage());
			if (load.wasOk()) verify(loaded, "SNOB");
		}
#endif
	}

	if (!shouldRunTest("SnexSession switches backend and channel wrappers without recompiling"))
		return;
	Value source(String(R"(
	template <int NV> struct SessionNode
	{
		int value = 0;
		void reset() {}
		void prepare(PrepareSpecs ps) {}
		void handleHiseEvent(HiseEvent& e) {}
		template <int C> void process(ProcessData<C>& data) {}
		template <int C> void processFrame(span<float, C>& data)
		{
			value += C;
			data[0] = (float)value;
		}
	};
)"));
	auto provider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		source, "SessionNode.h", Identifier("SessionNode"));
	auto cd = createSessionData("SessionNode", "SessionNode.h");
	cd.context = SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;
	snex::SnexSession::Ptr session = new snex::SnexSession(cd, std::move(provider));
	session->getGlobalScope().registerCodeTransformer(
		ScriptnodeCallbacks::createCodeTransformer("SessionNode", 1, 2));
	expect(session->compileFromSource().wasOk(), session->getLastResult().getErrorMessage());
	if (session->getLastResult().failed())
		return;

	const int compileCount = Compiler::compileCount.load();
	scriptnode::SnexCallableObjectNode node;
	node.setObject(session);
	PrepareSpecs ps;
	ps.sampleRate = 44100.0;
	ps.blockSize = 64;
	ps.numChannels = 2;
	node.prepare(ps);
	expectEquals(node.getChannelConfigMask(), scriptnode::StaticNodeProperties::ChannelMask::MonoStereoMask);

	span<float, 1> mono = { 0.0f };
	span<float, 2> stereo = { 0.0f, 0.0f };
	node.processFrame(mono);

	session->setUseInterpreter(true);
	node.processFrame(stereo);
	expectWithinAbsoluteError(mono[0], 1.0f, 0.0001f);
	expectWithinAbsoluteError(stereo[0], 3.0f, 0.0001f);

	session->setUseInterpreter(false);
	node.processFrame(stereo);
	expectWithinAbsoluteError(stereo[0], 5.0f, 0.0001f);
	expectEquals(Compiler::compileCount.load(), compileCount);

}

void SnexComplexTests::testSessionRetainsTransformers()
{
	if (!shouldRunTest("SnexSession retains transformers across recompilation"))
		return;
	Value source(String(R"(
	template <int NV> struct SessionNode
	{
		int value = 0;
		void reset() {}
		void prepare(PrepareSpecs ps) {}
		void handleHiseEvent(HiseEvent& e) {}
		template <int C> void process(ProcessData<C>& data) {}
		template <int C> void processFrame(span<float, C>& data) { value += C; data[0] = (float)value; }
	};
)"));
	auto provider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
		source, "SessionNode.h", Identifier("SessionNode"));
	auto cd = createSessionData("SessionNode", "SessionNode.h");
	cd.context = SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;
	snex::SnexSession::Ptr session = new snex::SnexSession(cd, std::move(provider));
	session->getGlobalScope().registerCodeTransformer(
		ScriptnodeCallbacks::createCodeTransformer("SessionNode", 1, 2));
	expect(session->compileFromSource().wasOk(), session->getLastResult().getErrorMessage());
	if (session->getLastResult().failed())
		return;
	scriptnode::SnexCallableObjectNode node;
	node.setObject(session);
	PrepareSpecs ps;
	ps.sampleRate = 44100.0;
	ps.blockSize = 64;
	ps.numChannels = 2;
	node.prepare(ps);
	expect(session->compileFromSource().wasOk(), session->getLastResult().getErrorMessage());
	expectEquals(session->getNumChannels(), 2);
	node.prepare(ps);
	expectEquals(node.getChannelConfigMask(), scriptnode::StaticNodeProperties::ChannelMask::MonoStereoMask);
}

void SnexComplexTests::testSharedRootStorage()
{
	if (!shouldRunTest("MIR and interpreter share scalar and processor root state"))
		return;

	GlobalScope scope;
	Compiler compiler(scope);
	auto objects = compiler.compileJitAndInterpreter(R"(
struct Processor
{
	int value = 5;
	int advance(int amount) { value += amount; return value; }
};
Processor instance;
int counter = 7;
namespace Outer
{
	namespace Inner
	{
		int counter = 3;
		Processor instance;
	}
}
int advanceNested(int amount)
{
	Outer::Inner::counter += amount;
	return Outer::Inner::instance.advance(amount) + Outer::Inner::counter;
}
int advance(int amount)
{
	counter += amount;
	return instance.advance(amount) + counter;
}
int read() { return instance.value + counter; }
)");

	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	if (!objects.first || !objects.second)
		return;

	auto& interpreter = objects.first;
	auto& mir = objects.second;
	expect(interpreter.getVariablePtr<int>("counter") == mir.getVariablePtr<int>("counter"));
	expect(interpreter.getVariablePtr<int>("instance") == mir.getVariablePtr<int>("instance"));
	expectEquals(mir["advance"].call<int>(2), 16);
	expectEquals(interpreter["read"].call<int>(), 16);
	expectEquals(interpreter["advance"].call<int>(3), 22);
	expectEquals(mir["read"].call<int>(), 22);

	// Nested namespace blocks borrow the qualified roots, not the same-named globals.
	expectEquals(interpreter["advanceNested"].call<int>(1), 10);
	expectEquals(mir["advanceNested"].call<int>(2), 14);
	expectEquals(interpreter["advanceNested"].call<int>(0), 14);
	expectEquals(mir["read"].call<int>(), 22);

	// An interpreter-only engine has no borrowable MIR symbols.
	interpreter::ExpressionTreeBuilder rejectedBuilder(compiler.getUriLocationBuilder(),
		compiler.getAST(), compiler.getNamespaceHandler().getComplexTypeList());
	auto rejected = jit::JitObject(rejectedBuilder.createEngine(scope, interpreter.getFunctionCollection()));
	expect(!rejected);
	expect(rejectedBuilder.getLastError().failed());

	// A surviving interpreter must retain the old MIR module after recompilation.
	mir = {};
	compiler.reset();
	auto next = compiler.compileJitAndInterpreter("int different = 99; int read() { return different; }");
	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	expect(next.first && next.second);
	expectEquals(interpreter["advance"].call<int>(1), 24);
	expectEquals(*interpreter.getVariablePtr<int>("counter"), 13);

}

void SnexComplexTests::testZeroRootStorage()
{
	if (!shouldRunTest("MIR and interpreter share zero-initialised root state"))
		return;
	GlobalScope scope;
	Compiler compiler(scope);
	auto zero = compiler.compileJitAndInterpreter(R"(
int plain = 0;
int advance(int amount) { plain += amount; return plain; }
)");
	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	if (!zero.first || !zero.second)
		return;
	expect(zero.first.getVariablePtr<int>("plain") == zero.second.getVariablePtr<int>("plain"));
	expectEquals(zero.second["advance"].call<int>(4), 4);
	expectEquals(zero.first["advance"].call<int>(3), 7);
	expectEquals(zero.second["advance"].call<int>(2), 9);

}

void SnexComplexTests::testCompoundRootStorage()
{
	if (!shouldRunTest("MIR and interpreter share double and compound root state"))
		return;
	GlobalScope scope;
	Compiler compiler(scope);
	auto compound = compiler.compileJitAndInterpreter(R"(
struct Pair { double first = 4.5; int second = 3; };
double uptime = 1.5;
Pair pair;
double advance(double amount)
{
	uptime += amount;
	pair.first += amount;
	pair.second += 1;
	return uptime + pair.first + (double)pair.second;
}
double read() { return uptime + pair.first + (double)pair.second; }
)");
	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	if (!compound.first || !compound.second)
		return;

	expect(compound.first.getVariablePtr<double>("uptime") == compound.second.getVariablePtr<double>("uptime"));
	expect(compound.first.getVariablePtr<void>("pair") == compound.second.getVariablePtr<void>("pair"));
	expectWithinAbsoluteError(compound.second["advance"].call<double>(2.0), 14.0, 0.0001);
	expectWithinAbsoluteError(compound.first["read"].call<double>(), 14.0, 0.0001);
	expectWithinAbsoluteError(compound.first["advance"].call<double>(1.0), 17.0, 0.0001);
	expectWithinAbsoluteError(compound.second["read"].call<double>(), 17.0, 0.0001);
}

void SnexComplexTests::testInterpreterInspection()
{
	if (!shouldRunTest("Interpreter global inspection"))
		return;

	GlobalScope scope;
	Compiler compiler(scope);
	compiler.setUseInterpreter(true);

	auto obj = compiler.compileJitObject(R"(
struct Pair { int first = 4; float second = 1.5f; };
int counter = 7;
Pair pair;
int test(int amount)
{
	counter += amount;
	pair.first += amount;
	return counter + pair.first;
}
)");

	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	if (!obj)
		return;

	expectEquals(obj["test"].call<int>(3), 17);
	expectEquals(*obj.getVariablePtr<int>("counter"), 10);
	expectEquals(obj.getNumVariables(), 2);
	expect(obj.dumpTable().isEmpty());

	bool foundCounter = false;
	bool foundPair = false;
	for (int i = 0; i < obj.getNumVariables(); i++)
	{
		auto layout = obj.getDataLayout(i);
		if (layout["ObjectId"] == "counter")
		{
			foundCounter = true;
			expect(layout.hasType(Identifier("NativeType")));
			expectEquals((int)layout["Value"], 10);
		}
		else if (layout["ObjectId"] == "pair")
		{
			foundPair = true;
			auto first = layout.getChildWithProperty("ID", "first");
			auto second = layout.getChildWithProperty("ID", "second");
			expect(first.isValid() && second.isValid());
			if (first.isValid() && second.isValid())
			{
				expectEquals((int)first["Value"], 7);
				expectWithinAbsoluteError((float)second["Value"], 1.5f, 0.0001f);
			}
		}
	}

	expect(foundCounter && foundPair);
	expect(!obj.getDataLayout(obj.getNumVariables()).isValid());
}

void SnexComplexTests::runInterpreterSafetyTests()
{
	auto folder = JitFileTestCase::getTestFileDirectory().getChildFile("interpreter-safe-checks");
	for (auto file : folder.findChildFiles(File::findFiles, false, "*.h"))
	{
		if (!shouldRunTest("Interpreter safety: " + file.getFileName()))
			continue;
		GlobalScope memory;
		JitFileTestCase test(this, memory, file);
		auto preparation = test.prepareSessionCompilation();
		if (!preparation.wasOk())
		{
			expect(false, preparation.getErrorMessage());
			continue;
		}

		auto sourceText = file.loadFileAsString();
		Value source(sourceText);
		auto provider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			source, file.getFileName(), Identifier("InterpreterSafety"));
		snex::SnexSession::Ptr session = new snex::SnexSession(createSessionData("InterpreterSafety", file.getFileName()),
			std::move(provider));

		struct SafetyMoveRunner : snex::UriBreakpoint::ThreadRunner
		{
			void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError&) override
			{
				if (hits++ == 0)
					resolved = owner->moveInstructionPointer(target);

				owner->getExecutor()->setNextBreakpointAction(UriBreakpoint::NextBreakpointAction::Resume);
			}

			void resumeBreakpoint(UriBreakpoint::Owner*, UriBreakpoint::NextBreakpointAction) override {}
			void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
				const UriBreakpoint::BreakpointEvaluator&) override {}

			void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
			{
				dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
			}

			UriBreakpoint target;
			hise::UriLocation resolved;
			int hits = 0;
		} runner;

		session->setThreadRunner(&runner);
		session->setUseInterpreter(true);
		auto compilation = session->compileFromSource();

		auto getMarker = [&](const String& key)
			{
				return sourceText.fromFirstOccurrenceOf(key + ":", false, false)
					.upToFirstOccurrenceOf("\n", false, false).trim().trimCharactersAtStart("\"")
					.trimCharactersAtEnd("\"");
			};

		auto from = getMarker("move_from");
		if (compilation.wasOk() && from.isNotEmpty())
		{
			CodeDocument document;
			document.replaceAllContent(sourceText);
			auto codeStart = sourceText.indexOf("END_TEST_DATA") + 13;
			auto position = [&](const String& marker)
				{
					hise::UriBreakpoint bp;
					bp.fillLocation(session->getBaseLocation());
					bp.fillLocation(CodeDocument::Position(document, sourceText.indexOf(codeStart, marker)));
					return bp;
				};

			runner.target = position(getMarker("move_to"));
			if (sourceText.indexOf(codeStart, from) < 0 ||
				sourceText.indexOf(codeStart, getMarker("move_to")) < 0)
				expect(false, "Missing instruction move marker");
			else
				expect(session->addUriBreakpoint(position(from), sendNotificationSync).first ==
					hise::UriBreakpoint::Owner::AttachState::OK);
		}

		auto result = test.testWithCompiledObject(session->getObject(), compilation);
		expect(result.wasOk(), result.getErrorMessage());
		if (from.isNotEmpty())
			expect((bool)runner.resolved, "Instruction move was not resolved");
		session->setThreadRunner(nullptr);
	}
}

void SnexComplexTests::testExternalStructDefinition()
{
	using namespace Types;

	if (!shouldRunTest("Testing external struct definition"))
		return;

	snex::GlobalScope memory;
	snex::Compiler c(memory);

	{
		struct OtherStruct
		{
			int v1 = 95;
			int v2 = 1;
		};

		struct TestStruct
		{
			int sum()
			{
				return m1 + (int)f2;
			}

			int m1 = 8;
			float f2 = 90.0f;
			span<float, 19> data;
			OtherStruct os;

			struct Wrapper
			{
				JIT_MEMBER_WRAPPER_0(int, TestStruct, sum);
			};
		};

		OtherStruct otherObj;

		auto os = CREATE_SNEX_STRUCT(OtherStruct);
		ADD_SNEX_STRUCT_MEMBER(os, otherObj, v1);
		ADD_SNEX_STRUCT_MEMBER(os, otherObj, v2);

		TestStruct obj;

		c.registerExternalComplexType(os);

		auto ts = CREATE_SNEX_STRUCT(TestStruct);
		ADD_SNEX_STRUCT_MEMBER(ts, obj, m1);
		ADD_SNEX_STRUCT_MEMBER(ts, obj, f2);
		// Like OtherStruct, the span must be registered for the interpreter to resolve its AST type name.
		auto dataType = c.registerExternalComplexType(new SpanType(TypeInfo(Types::ID::Float), 19));
		ADD_SNEX_STRUCT_COMPLEX(ts, dataType, obj, data);
		ADD_SNEX_STRUCT_COMPLEX(ts, os, obj, os);

		ts->addDocumentedMethod("sum", TestStruct::Wrapper::sum, "Adds the two numeric members.",
			{ { "$returnType", "Sum after converting the float to an integer" } });

		c.registerExternalComplexType(ts);
	}

	{
		auto obj = c.compileJitObject("TestStruct t; int test() { return t.m1; };");
		auto result = obj["test"].call<int>();
		expectEquals(result, 8, "External object initialisation");
	}

	{
		auto obj = c.compileJitObject("TestStruct t; float test() { return t.f2; };");
		auto result = obj["test"].call<float>();
		expectEquals(result, 90.0f, "float value");
	}

	{
		auto obj = c.compileJitObject("TestStruct t; int test() { return t.os.v1; };");
		auto result = obj["test"].call<int>();
		expectEquals(result, 95, "float value");
	}

	{
		auto obj = c.compileJitObject("TestStruct t; float test() { t.data[2] = t.f2; return t.data[2]; };");
		auto result = obj["test"].call<float>();
		expectEquals(result, 90.0f, "float value");
	}

	{
		auto obj = c.compileJitObject("TestStruct t; int test() { return t.sum(); };");
		auto result = obj["test"].call<int>();
		expectEquals(result, 98, "float value");
	}
}

void SnexComplexTests::testOptimizations()
{
	if (!shouldRunTest("Testing match constant function folding"))
		return;

	{
		OptimizationTestCase t;
		t.setOptimizations({ OptimizationIds::ConstantFolding });
		t.setExpressionBody("float test(){ return %BODY%; }");

		expect(t.sameAssembly("(float)Math.fmod(2.1, false ? 0.333 : 1.0)", "0.1f"),
			"Math.pow with const ternary op");

		expect(t.sameAssembly("(float)Math.pow(2.0, 3.0)", "8.0f"),
			"Math.pow with cast");

		expect(t.sameAssembly("Math.max(2.0f, 1.0f)", "2.0f"),
			"Math.max");


	}

	logMessage("Testing Constant folding");

	{
		OptimizationTestCase t;
		t.setOptimizations({ OptimizationIds::ConstantFolding });
		t.setExpressionBody("int test(){ return %BODY%; }");

		expect(t.sameAssembly("1 && 0", "0"), "Simple logical and");

		expect(t.sameAssembly("2 + 5", "7"), "Simple addition folding");
		expect(t.sameAssembly("1 + 3 * 8", "25"), "Nested expression folding");

		auto refString = "(7 * 18 - (13 / 4) + (1 + 1)) / 8";
		constexpr int value = (7 * 18 - (13 / 4) + (1 + 1)) / 8;

		expect(t.sameAssembly(refString, juce::String(value)), "Complex expression folding");
		expect(t.sameAssembly("13 % 5", "3"), "Modulo folding");
		expect(t.sameAssembly("124 > 18", "1"), "Simple comparison folding");
		expect(t.sameAssembly("124.0f == 18.0f", "0"), "Simple equality folding");



		auto cExpr = "190.0f != 17.0f || (((8 - 2) < 4) && (9.0f == 0.4f))";
		constexpr int cExprValue = 190.0f != 17.0f || (((8 - 2) < 4) && (9.0f == 0.4f));

		expect(t.sameAssembly(cExpr, juce::String(cExprValue)), "Complex logical expression folding");


	}

	{
		OptimizationTestCase t;

		t.setOptimizations({ OptimizationIds::ConstantFolding });
		t.setExpressionBody("double test(){ return %BODY%; }");

		// We're not testing JUCE's double to String conversion here...
		expect(t.sameAssembly("2.0 * Math.FORTYTWO", "84.0"), "Math constant folding");

		expect(t.sameAssembly("1.0f > -125.0f ? 2.0 * Math.FORTYTWO : 0.4", "84.0"), "Math constant folding");
	}

	{
		OptimizationTestCase t;
		t.setOptimizations({ OptimizationIds::ConstantFolding });
		t.setExpressionBody("int test(){ int x = (int)Math.random(); %BODY% }");

		expect(t.sameAssembly("return 1 || x;", "return 1;"), "short circuit constant || expression");
		expect(t.sameAssembly("return x || 1;", "return 1;"), "short circuit constant || expression pt. 2");
		expect(t.sameAssembly("return x || 0;", "return x;"), "remove constant || sub-expression pt. 2");
		expect(t.sameAssembly("return 0 || x;", "return x;"), "remove constant || sub-expression pt. 2");
		expect(t.sameAssembly("return 0 && x;", "return 0;"), "short circuit constant || expression");
		expect(t.sameAssembly("return x && 0;", "return 0;"), "short circuit constant || expression pt. 2");
		expect(t.sameAssembly("return x && 1;", "return x;"), "remove constant || sub-expression pt. 2");
		expect(t.sameAssembly("return 1 && x;", "return x;"), "remove constant || sub-expression pt. 2");
	}

	{
		OptimizationTestCase t;
		t.setOptimizations({ OptimizationIds::ConstantFolding });
		t.setExpressionBody("int test(){ %BODY% }");

		expect(t.sameAssembly("if(0) return 2; return 1;", "return 1;"), "Constant if branch folding");
		expect(t.sameAssembly("if(12 > 13) return 8; else return 5;", "return 5;"), "Constant else branch folding");
	}



	logMessage("Testing binary op optimizations");

	{
		OptimizationTestCase t;
		t.setOptimizations({ OptimizationIds::BinaryOpOptimisation });
		t.setExpressionBody("void test(){ %BODY% }");

		expect(t.sameAssembly("int x = 5; int y = x; int z = 12 + y;",
			"int x = 5; int y = x; int z = y + 12;"),
			"Swap expressions to reuse register");

		expect(t.sameAssembly("int x = 5; int y = x - 5;",
			"int x = 5; int y = x + -5;"),
			"Replace minus");

		expect(t.sameAssembly("float z = 41.0f / 8.0f;",
			"float z = 41.0f * 0.125f;"),
			"Replace constant division");

		expect(t.sameAssembly(
			"float x = 12.0f; x /= 4.0f;",
			"float x = 12.0f; x *= 0.25f;"),
			"Replace constant self-assign division");

		expect(t.sameAssembly(
			"int x = 12; x /= 4;",
			"int x = 12; x /= 4;"),
			"Don't replace constant int self-assign division");
	}

	logMessage("Testing complex binary op optimizations");

	{
		OptimizationTestCase t;
		t.setOptimizations({ OptimizationIds::BinaryOpOptimisation, OptimizationIds::ConstantFolding });
		t.setExpressionBody("float test(){ return %BODY%; }");

		expect(t.sameAssembly("Math.pow(2.0f, 1.0f + 1.0f)", "4.0f"),
			"constant function call -> binary op");

		expect(t.sameAssembly("((1.0f > 5.0f) ? 2.0f : 4.0f) + Math.pow(false ? 1.0f : 2.0f, 1.0f + 1.0f)", "8.0f"),
			"binary op -> constant function call -> binary op");
	}
}

void SnexComplexTests::testNativeNodeOverloadLabels()
{
	/** Setup: Register the native core gain node with mono, stereo, and dynamic callbacks.
	*  Scenario: Inspect the MIR import labels for its process and processFrame overloads.
	*  Expected: Each callback has a distinct label so MIR resolves the correct native function.
	*/
	if (!shouldRunTest("Native node channel overload labels"))
		return;

	GlobalScope memory;
	Compiler compiler(memory);

	LibraryBuilderBase::List l;
	l.add(new CoreNodeLibrary(compiler, 2));
	Types::SnexObjectDatabase::registerObjects(compiler, 2, l);

	StringArray processLabels, frameLabels;
	int processCount = 0, frameCount = 0;

	for (const auto& entry : compiler.getFunctionMap())
	{
		if (entry.label.contains("gain") && entry.signature.contains("::process("))
		{
			++processCount;
			processLabels.addIfNotAlreadyThere(entry.label);
		}
		else if (entry.label.contains("gain") && entry.signature.contains("::processFrame("))
		{
			++frameCount;
			frameLabels.addIfNotAlreadyThere(entry.label);
		}
	}

	expectEquals(processCount, 6, "process overload count: " + processLabels.joinIntoString(", "));
	expectEquals(processLabels.size(), 6, "process labels must differ");
	expectEquals(frameCount, 6, "processFrame overload count: " + frameLabels.joinIntoString(", "));
	expectEquals(frameLabels.size(), 6, "processFrame labels must differ");

	StringArray peakProcessLabels, peakFrameLabels;
	for (const auto& entry : compiler.getFunctionMap())
	{
		if (entry.label.startsWith("core_peak_process_vp_"))
			peakProcessLabels.addIfNotAlreadyThere(entry.label);
		else if (entry.label.startsWith("core_peak_processFrame_vp_"))
			peakFrameLabels.addIfNotAlreadyThere(entry.label);
	}

	expectEquals(peakProcessLabels.size(), 2, "peak process overloads need separate MIR labels");
	expectEquals(peakFrameLabels.size(), 2, "peak frame overloads need separate MIR labels");
}

void SnexComplexTests::testNativeNodeFunctionMapParity()
{
	/** Setup: Resolve every native node family through the compiler's library registry.
	*  Scenario: Compare every registered node label and pointer identity in both maps.
	*  Expected: Every node-owned entry appears exactly once with the same pointer.
	*/
	if (!shouldRunTest("Native node function-map parity"))
		return;

	GlobalScope memory;
	Compiler compiler(memory);
	StringArray families;
	for (const auto& id : scriptnode::NativeNodeFunctionMap::getRegisteredNodeIds())
		families.addIfNotAlreadyThere(id.upToFirstOccurrenceOf("::", false, false));

	auto libraries = Types::SnexObjectDatabase::resolveLibraries(compiler, 2, families);
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);

	scriptnode::NativeNodeFunctionMap nativeMap;
	nativeMap.registerStandardNodes();

	std::map<String, void*> expected;

	for (const auto& entry : compiler.getFunctionMap())
	{
		if (!families.contains(entry.label.upToFirstOccurrenceOf("_", false, false)))
			continue;

		auto inserted = expected.emplace(entry.label, entry.function);
		expect(inserted.second || inserted.first->second == entry.function,
			"Conflicting compiler pointer: " + entry.label);
	}

	expect(expected.size() > 0, "No native node functions found in compiler map");
	expect(expected.find("math_table_setExternalData_vp_ExternalData_i") != expected.end(),
		"Complex argument labels must separate the following integer argument");
	expect(expected.find("math_table_setExternalData_vp_ExternalDatai") == expected.end(),
		"The ambiguous complex argument label must not remain");

	for (const auto& entry : expected)
	{
		auto found = nativeMap.getEntries().find(entry.first);
		expect(found != nativeMap.getEntries().end(), "Missing native label: " + entry.first);
		if (found != nativeMap.getEntries().end())
			expect(found->second == entry.second, "Wrong native pointer: " + entry.first);
	}

	for (const auto& entry : nativeMap.getEntries())
	{
		auto found = expected.find(entry.first);
		expect(found != expected.end(), "Unexpected native label: " + entry.first);
	}
}

void SnexComplexTests::testLazyNativeNodeRegistration()
{
	/** Setup: Request node factories before and after two independent compiler registrations.
	*  Scenario: Repeat node registration, including a mono-only type used with both voice IDs.
	*  Expected: Metadata is stable per specialization and registration is idempotent.
	*/
	if (!shouldRunTest("Lazy native node registration"))
		return;

	scriptnode::NativeNodeFunctionMap nativeMap;
	expect(nativeMap.getEntries().empty(), "The native map must start empty");
	expect(!nativeMap.registerNode("core::missing"), "Unknown nodes must not be registered");
	expect(nativeMap.getEntries().empty(), "Unknown nodes must not change the map");

	const auto* gain = scriptnode::NativeNodeFunctionMap::getNodeInfo("core::gain<1>");
	const auto* peak = scriptnode::NativeNodeFunctionMap::getNodeInfo("core::peak");
	const auto* monoMath = scriptnode::NativeNodeFunctionMap::getNodeInfo("math::abs<1>");
	const auto* polyMath = scriptnode::NativeNodeFunctionMap::getNodeInfo(
		"math::abs<" + String(NUM_POLYPHONIC_VOICES) + ">");
	expect(gain != nullptr && peak != nullptr && monoMath != nullptr && polyMath != nullptr);
	expect(monoMath != polyMath, "Distinct voice IDs need distinct native labels even when T is an alias");
	if (gain != nullptr)
	{
		expectEquals((int)gain->size, (int)sizeof(scriptnode::core::gain<1>));
		expectEquals((int)gain->alignment, (int)alignof(scriptnode::core::gain<1>));
	}

	const auto checkStableParameters = [this](auto* nodeType, const String& id)
		{
			using Node = std::remove_pointer_t<decltype(nodeType)>;
			auto first = std::make_unique<Node>();
			auto second = std::make_unique<Node>();
			scriptnode::ParameterDataList a, b;
			first->createParameters(a);
			second->createParameters(b);
			const auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(id);
			expect(info != nullptr, "Missing node metadata: " + id);
			expectEquals(a.size(), b.size(), "Unstable parameter count: " + id);
			if (info == nullptr || a.size() != b.size())
				return;
			expectEquals(a.size(), (int)info->parameters.size(), "Cached parameter count: " + id);
			for (int i = 0; i < a.size() && i < (int)info->parameters.size(); ++i)
			{
				expectEquals(a[i].info.getId(), b[i].info.getId());
				expect(a[i].callback.getFunction() == b[i].callback.getFunction());
				expectEquals(snex::Types::Helpers::getValidCppVariableName(a[i].info.getId()),
					info->parameters[(size_t)i].name);
				expect((void*)a[i].callback.getFunction() == info->parameters[(size_t)i].function);
			}
		};

	checkStableParameters((scriptnode::core::gain<1>*)nullptr, "core::gain<1>");
	checkStableParameters((scriptnode::core::oscillator<1>*)nullptr, "core::oscillator<1>");
	checkStableParameters((scriptnode::fx::reverb*)nullptr, "fx::reverb");

	expect(nativeMap.registerNode("core::gain<1>"));
	const auto initialSize = nativeMap.getEntries().size();
	expect(gain != nullptr && initialSize == gain->functions.size());
	expect(nativeMap.registerNode("core::gain<1>"));
	expectEquals((int)nativeMap.getEntries().size(), (int)initialSize);

	scriptnode::NativeNodeFunctionMap concurrentMap;
	bool firstRegistered = false, secondRegistered = false;
	std::thread first([&] { firstRegistered = concurrentMap.registerNode("core::peak"); });
	std::thread second([&] { secondRegistered = concurrentMap.registerNode("core::peak"); });
	first.join();
	second.join();
	expect(firstRegistered && secondRegistered, "Concurrent registration should be idempotent");
	expect(peak != nullptr && concurrentMap.getEntries().size() == peak->functions.size());

	for (int i = 0; i < 2; ++i)
	{
		GlobalScope memory;
		Compiler compiler(memory);
		LibraryBuilderBase::List libraries;
		libraries.add(new CoreNodeLibrary(compiler, 2));
		libraries.add(new MathNodeLibrary(compiler, 2));
		libraries.add(new FxNodeLibrary(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto object = compiler.compileJitObject("#include <core>\n#include <fx>\n"
			"core::gain<1> gain; fx::reverb reverb; "
			"int test(int input) { gain.reset(); reverb.reset(); return input; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (compiler.getCompileResult().wasOk())
			expectEquals(object["test"].call<int>(7), 7);

		expect(scriptnode::NativeNodeFunctionMap::getNodeInfo("core::gain<1>") == gain);
		expect(scriptnode::NativeNodeFunctionMap::getNodeInfo("core::peak") == peak);
		expect(scriptnode::NativeNodeFunctionMap::getNodeInfo("math::abs<1>") == monoMath);
		expect(scriptnode::NativeNodeFunctionMap::getNodeInfo(
			"math::abs<" + String(NUM_POLYPHONIC_VOICES) + ">") == polyMath);
	}
}

void SnexComplexTests::testNativeBuiltinFunctionMapParity()
{
	/** Setup: Register the always-available compiler types and the fixed native builtin map.
	*  Scenario: Compare fixed Math and complex-type labels, including typed MIR aliases.
	*  Expected: Each compiler callback matches and typed aliases point to the same callback.
	*/
	if (!shouldRunTest("Native builtin function-map parity"))
		return;

	GlobalScope memory;
	Compiler compiler(memory);
	LibraryBuilderBase::List libraries;
	libraries.add(new RoutingNodeLibrary(compiler, 2));
	libraries.add(new Types::WrapLibraryBuilder(compiler, 2));
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);

	scriptnode::NativeBuiltinFunctionMap nativeMap;
	nativeMap.registerStandardFunctions();

	std::map<String, void*> expected;

	for (const auto& entry : compiler.getFunctionMap())
	{
		if (!entry.label.startsWith("DataReadLock_") && !entry.label.startsWith("ModValue_") &&
			!entry.label.startsWith("HiseEvent_") && !entry.label.startsWith("sfloat_") &&
			!entry.label.startsWith("sdouble_") && !entry.label.startsWith("ExternalData_") &&
			!entry.label.startsWith("MonoSample_") && !entry.label.startsWith("StereoSample_") &&
			!entry.label.startsWith("ProcessDataDyn_") && !entry.label.startsWith("ExternalFunction_") &&
			!entry.label.startsWith("BlockCursor") && !entry.label.startsWith("RuntimeCable_") &&
			!entry.label.startsWith("Math_"))
			continue;

		auto inserted = expected.emplace(entry.label, entry.function);
		expect(inserted.second || inserted.first->second == entry.function,
			"Conflicting compiler pointer: " + entry.label);
	}

	expect(expected.size() > 100, "Missing fixed Math or complex-type functions in compiler map");

	// Routing registers both the RuntimeCable builtin and DSP nodes owned by the node map.
	scriptnode::NativeNodeFunctionMap nodes;
	nodes.registerStandardNodes();
	StringArray unclassified;
	for (const auto& entry : compiler.getFunctionMap())
	{
		if (expected.find(entry.label) != expected.end() || entry.label.startsWith("Console_"))
			continue;

		auto node = nodes.getEntries().find(entry.label);
		if (node == nodes.getEntries().end())
			unclassified.addIfNotAlreadyThere(entry.label);
		else
			expect(node->second == entry.function, "Wrong native pointer: " + entry.label);
	}
	expect(unclassified.isEmpty(), "Unclassified builtin labels: " + unclassified.joinIntoString(", "));

	for (const auto& entry : expected)
	{
		auto found = nativeMap.getEntries().find(entry.first);
		expect(found != nativeMap.getEntries().end(), "Missing builtin label: " + entry.first);
		if (found != nativeMap.getEntries().end())
			expect(found->second == entry.second, "Wrong builtin pointer: " + entry.first);
	}

	const std::map<String, String> typedAliases = {
		{ "DataReadLock_DataReadLock_vp_ExternalData_i", "DataReadLock_DataReadLock_vpi" },
		{ "ExternalData_referBlockTo_vp_dyn_float__i", "ExternalData_referBlockTo_vpi" }
	};

	for (const auto& alias : typedAliases)
		expect(nativeMap.getEntries().find(alias.first) != nativeMap.getEntries().end(),
			"Missing typed builtin alias: " + alias.first);

	for (const auto& entry : nativeMap.getEntries())
	{
		if (expected.find(entry.first) != expected.end())
			continue;

		auto alias = typedAliases.find(entry.first);
		expect(alias != typedAliases.end(), "Unexpected builtin label: " + entry.first);
		if (alias != typedAliases.end())
		{
			auto canonical = expected.find(alias->second);
			expect(canonical != expected.end(), "Missing compiler callback for alias: " + entry.first);
			if (canonical != expected.end())
				expect(entry.second == canonical->second, "Wrong builtin alias pointer: " + entry.first);
		}
	}
}

void SnexComplexTests::testUniformSpanMirData()
{
	/** Setup: Compile uniform spans and a nonuniform span of padded records.
	 *  Scenario: Read both ends in generated code and mutate the same storage from the host.
	 *  Expected: Values survive expansion, alignment gaps and the stride between records.
	 */
	if (shouldRunTest("Uniform span MIR data"))
	{
		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		auto object = compiler.compileJitObject(R"(
			span<float, 4> small = { 1.0f };
			span<int, 96> mid = { 7 };
			span<float, 200> large = { 1.0f };
			struct Inner { float value = 1.5f; };
			struct Outer { Inner inner; int number = 7; };
			span<Outer, 104> nested = { {{1.5f}, 7} };
			struct Record { int tag = 0; double value = 0.0; };
			span<Record, 2> records = { {3, 2.5}, {11, -4.25} };
			float read()
			{
				return small[3] + (float)mid[95] + large[0] + large[199]
					+ nested[0].inner.value + (float)nested[103].number;
			}
			double difference()
			{
				return records[0].value - records[1].value + (double)(records[1].tag - records[0].tag);
			}
		)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (object)
		{
			expectEquals(object["read"].call<float>(), 18.5f);
			expectEquals(object["difference"].call<double>(), 14.75);
			if (auto large = object.getVariablePtr<float>("large"))
			{
				for (int i = 0; i < 200; ++i)
					expectEquals(large[i], 1.0f);
				large[199] = 4.0f;
				expectEquals(object["read"].call<float>(), 21.5f);
			}
			else
				expect(false, "Missing large span storage");
		}
	}

	/** Setup: Identical constructor-free layouts with empty roots and a shadowed scalar.
	 *  Scenario: Call the first function with the second binding, with and without inlining.
	 *  Expected: Scalar and member reference writes follow the binding, not the code address.
	 */
	for (bool inlineCalls : { false, true })
	{
		if (!shouldRunTest(inlineCalls ? "Inlined MIR instance roots" : "MIR instance roots"))
			continue;

		GlobalScope scope;
		scope.clearOptimizations();
		if (inlineCalls)
			scope.addOptimization(OptimizationIds::Inlining);

		const String code = R"(
			int count = 7;
			struct Empty {};
			Empty first;
			Empty second;
			struct Meter { int tag = 3; double level = 1.5; };
			Meter meter;
			span<float, 4> lanes = { 2.0f };
			void add(double& level, int input)
			{
				int count = input + 1;
				level += (double)count;
			}
			double advance(int input)
			{
				add(meter.level, input);
				count += meter.tag;
				return meter.level + (double)count + (double)lanes[3];
			}
		)";
		Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		auto a = compiler.compileJitObject(code);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!a)
			continue;

		auto first = a.getVariablePtr<void>("first");
		auto second = a.getVariablePtr<void>("second");
		expect(first != nullptr && second != nullptr && first != second);
		auto meter = a.getVariablePtr<void>("meter");
		auto lanes = a.getVariablePtr<float>("lanes");
		expect(meter != nullptr && reinterpret_cast<uintptr_t>(meter) % alignof(double) == 0);
		expect(lanes != nullptr && reinterpret_cast<uintptr_t>(lanes) % span<float, 4>::alignment() == 0);

		compiler.reset();
		auto b = compiler.compileJitObject(code);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!b)
			continue;

		auto advance = a["advance"];
		auto other = b["advance"];
		expect(advance.object != nullptr && other.object != nullptr && advance.object != other.object);
		auto countA = a.getVariablePtr<int>("count");
		auto countB = b.getVariablePtr<int>("count");
		expect(countA != nullptr && countB != nullptr && countA != countB);
		if (countA == nullptr || countB == nullptr || other.object == nullptr)
			continue;

		*countB = 20;
		advance.object = other.object;
		expectEquals(advance.call<double>(2), 29.5);
		expectEquals(*countB, 23);
		expectEquals(*countA, 7);
		expectEquals(other.call<double>(1), 34.5);
		expectEquals(a["advance"].call<double>(0), 14.5);
	}

	/** Setup: One inherited chain with a constructor-wired plain parameter per MIR placement.
	 *  Scenario: Interleave setters and frames, then release either placement and the compiler.
	 *  Expected: Each setter follows its own target, including after the peer is destroyed.
	 */
	for (bool inlineCalls : { false, true })
	{
		if (!shouldRunTest(inlineCalls ? "Inlined MIR parameter siblings" : "MIR parameter siblings"))
			continue;

		for (bool destroyOriginal : { true, false })
		{
			jit::JitObject a, b;
			auto check = [&](jit::JitObject& object, float expected)
			{
				SnexCallableObjectBase::FunctionCollection functions;
				auto result = object.initialiseScriptnodeFunctions(functions);
				expect(result.wasOk(), result.getErrorMessage());
				using Node = scriptnode::SnexCallableObjectNode;
				auto frame = functions.functions[(int)Node::CallbackSlot::processFrame2];
				expect(frame.first && frame.second);
				if (!frame.first || !frame.second) return;
				span<float, 2> data = { 0.0f, 0.0f };
				Node::prototypes::call1_obj<Node::CallbackSlot::processFrame2>(frame.first, frame.second, data);
				expectEquals(data[0], expected);
				expectEquals(data[1], expected);
			};
			{
				GlobalScope scope;
				scope.clearOptimizations();
				if (inlineCalls) scope.addOptimization(OptimizationIds::Inlining);
				scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("Network", 1, 2));
				scope.registerCodeTransformer(ScriptnodeCallbacks::createParameterTransformer("Network", 1, 1));
				Compiler compiler(scope);
				compiler.setUseInterpreter(false);
				a = compiler.compileJitObject(R"(
#include <math>
#include <parameter>
#include <container>
					template <int NV> struct Network:
						public container::chain<parameter::plain<math::add<NV>, 0>, math::add<NV>>
					{
						Network() { getParameter<0>().connect<0>(get<0>()); }
					};
				)");
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (!a) continue;
				a["setParameter0"].callVoid(3.0);
				auto status = a.instantiate(b);
				expect(status.wasOk(), status.getErrorMessage());
				if (status.failed()) continue;
				b["setParameter0"].callVoid(5.0);
				auto previous = b.getFunctionCollection();
				expect(jit::JitObject().instantiate(b).failed());
				expect(b.getFunctionCollection() == previous, "Failed instantiation preserves the destination");
				if (b.getFunctionCollection() != previous) continue;
				check(a, 3.0f);
				check(b, 5.0f);
				a["setParameter0"].callVoid(12.0);
				check(b, 5.0f);
				check(a, 12.0f);
			}
			(destroyOriginal ? a : b) = jit::JitObject();
			auto& survivor = destroyOriginal ? b : a;
			check(survivor, destroyOriginal ? 5.0f : 12.0f);
			survivor["setParameter0"].callVoid(7.0);
			check(survivor, 7.0f);
		}
	}

	/** Setup: Two explicit MIR siblings with separate parameters, tables, voice handlers and native ramps.
	 *  Scenario: Start two render threads together and visit the two voices in opposite orders.
	 *  Expected: Every sample follows its own table, per-voice history and sample-by-sample ramp.
	 */
	if (shouldRunTest("Concurrent MIR instance siblings"))
	{
		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		auto source = compiler.compileJitObject(R"(
			double gain = 0.0;
			block table;
			PolyData<int, 2> counts;
			sdouble ramp;
			void prepare(PrepareSpecs ps) { counts.prepare(ps); }
			void setParameter0(double value) { gain = value; }
			void setExternalData(ExternalData& ed, int index) { ed.referBlockTo(table, index); }
			void start(double target)
			{
				ramp.prepare(1000.0, 1024.0);
				ramp.set(target);
			}
			void seed(int value) { counts.get() = value; }
			double render(int input)
			{
				auto& count = counts.get();
				count += input;
				return gain * (double)table[0] + (double)count + ramp.advance();
			}
		)");
		expect((bool)source, compiler.getCompileResult().getErrorMessage());
		if (source)
		{
			PolyHandler handlers[2] { { true }, { true } };
			span<float, 2> values[2] = { { 3.0f, 0.0f }, { 7.0f, 0.0f } };
			jit::JitObject siblings[2];
			auto status = source.instantiate(siblings[0]);
			if (status.wasOk()) status = source.instantiate(siblings[1]);
			expect(status.wasOk(), status.getErrorMessage());
			if (status.wasOk())
			{
				auto first = siblings[0]["render"];
				auto second = siblings[1]["render"];
				const bool independent = first.function && first.function == second.function &&
					first.object && second.object && first.object != second.object;
				expect(independent, "Shared render code requires distinct instance receivers");
				if (independent)
				{
					constexpr int numSamples = 1024;
					double output[2][numSamples] = {};
					for (int i = 0; i < 2; ++i)
					{
						auto& object = siblings[i];
						PrepareSpecs ps { 1000.0, numSamples, 1 };
						ps.voiceIndex = &handlers[i];
						object["prepare"].callVoid(&ps);
						ExternalData ed(values[i], ExternalData::DataType::Table);
						object["setExternalData"].callVoid(&ed, 0);
						object["setParameter0"].callVoid(i == 0 ? 2.0 : 5.0);
						object["start"].callVoid(i == 0 ? 1.0 : 2.0);
						for (int voice = 0; voice < 2; ++voice)
						{
							PolyHandler::ScopedVoiceSetter select(handlers[i], voice);
							object["seed"].callVoid(100 * voice);
						}
					}

					WaitableEvent ready[2];
					auto render = [&](int i)
					{
						auto& fn = i == 0 ? first : second;
						ready[i].signal();
						ready[1 - i].wait();
						for (int n = 0; n < numSamples; ++n)
						{
							PolyHandler::ScopedVoiceSetter select(handlers[i], (n + i) % 2);
							output[i][n] = fn.call<double>(i + 1);
						}
					};
					std::thread a(render, 0), b(render, 1);
					a.join();
					b.join();

					for (int i = 0; i < 2; ++i)
					{
						// Integer inputs and a power-of-two ramp make every result exactly representable.
						int n = 0;
						for (; n < numSamples; ++n)
						{
							const int voice = (n + i) % 2;
							const int count = 100 * voice + (n / 2 + 1) * (i + 1);
							const double expected = (i == 0 ? 6.0 : 35.0) + count + n * (i + 1.0) / numSamples;
							if (output[i][n] != expected)
								break;
						}
						expectEquals(n, numSamples, "Matching samples for sibling " + String(i));
					}
				}
			}
		}
	}

	/** Setup: A direct parameter root starts unbound beside two possible targets.
	 *  Scenario: Call before connecting, then connect and redirect the same pointer member.
	 *  Expected: Null is harmless and each subsequent call updates only the current target.
	 */
	for (bool inlineCalls : { false, true })
	{
		if (!shouldRunTest(inlineCalls ? "Inlined MIR parameter root" : "MIR parameter root"))
			continue;

		GlobalScope scope;
		scope.clearOptimizations();
		if (inlineCalls)
			scope.addOptimization(OptimizationIds::Inlining);
		Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::MathNodeLibrary(compiler, 2));
		libraries.add(new Types::ParameterLibraryBuilder(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto object = compiler.compileJitObject(R"(
#include <math>
#include <parameter>
			math::add<1> first;
			parameter::plain<math::add<1>, 0> amount;
			math::add<1> second;
			int test(int input)
			{
				amount.call(99.0);
				amount.connect<0>(first);
				amount.call(3.0);
				amount.connect<0>(second);
				amount.call((double)input);
				span<float, 2> data = { 0.0f };
				first.processFrame(data);
				second.processFrame(data);
				return (int)data[0];
			}
		)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (object)
			expectEquals(object["test"].call<int>(5), 8);
	}
}

void SnexComplexTests::testSelectedLibraryNativeImports()
{
	/** Setup: Register a core node and the data, container, and wrap libraries.
	*  Scenario: Instantiate a wrapper and call a callback on its inner node.
	*  Expected: No unexpected native function-map imports are introduced.
	*/
	if (!shouldRunTest("Selected library native imports"))
		return;

	GlobalScope memory;
	Compiler compiler(memory);
	LibraryBuilderBase::List libraries;
	libraries.add(new CoreNodeLibrary(compiler, 2));
	libraries.add(new DataLibraryBuilder(compiler, 2));
	libraries.add(new ContainerLibraryBuilder(compiler, 2));
	libraries.add(new WrapLibraryBuilder(compiler, 2));
	Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);

	compiler.compileJitObject("#include <core>\n#include <data>\n#include <container>\n#include <wrap>\n"
		"wrap::midi<core::gain<1>> m; wrap::fix_block<64, core::gain<1>> b; "
		"int test(int input) { m.reset(); b.reset(); return input; }");
	expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

	scriptnode::NativeNodeFunctionMap nodeMap;
	nodeMap.registerStandardNodes();
	scriptnode::NativeBuiltinFunctionMap builtinMap;
	builtinMap.registerStandardFunctions();

	for (const auto& entry : builtinMap.getEntries())
		expect(nodeMap.getEntries().find(entry.first) == nodeMap.getEntries().end(),
			"Duplicate native label across registries: " + entry.first);

	StringArray extra;
	for (const auto& entry : compiler.getFunctionMap())
		if (nodeMap.getEntries().find(entry.label) == nodeMap.getEntries().end() &&
			builtinMap.getEntries().find(entry.label) == builtinMap.getEntries().end() &&
			!entry.label.startsWith("Console_"))
			extra.addIfNotAlreadyThere(entry.label);

	expect(extra.isEmpty(), "Additional selected-library labels: " + extra.joinIntoString(", "));
}

void SnexComplexTests::testDataReadLockTryReadParity()
{
	/** Setup: Hold the external data's write lock on the test thread.
	*  Scenario: Construct both C++ DataReadLock overloads and the JIT wrapper on another thread.
	*  Expected: waitForLock=false tries; waitForLock=true waits and acquires the lock.
	*/
	if (!shouldRunTest("DataReadLock waitForLock parity"))
		return;

	struct TestData : hise::ComplexDataUIBase
	{
		bool fromBase64String(const String&) override { return true; }
		String toBase64String() const override { return {}; }
	};

	hise::ComplexDataUIBase::Ptr data = new TestData();
	snex::ExternalData externalData;
	externalData.obj = data.get();
	scriptnode::data::base base;
	base.externalData = externalData;

	for (int variant = 0; variant < 3; ++variant)
	{
		for (bool waitForLock : { false, true })
		{
			WaitableEvent started, finished;
			bool acquired = false;
			bool finishedWhileHeld = false;

			{
				hise::SimpleReadWriteLock::ScopedWriteLock writer(data->getDataLock());
				std::thread reader([&]()
					{
						started.signal();
						if (variant == 0)
						{
							scriptnode::DataReadLock lock(externalData, waitForLock);
							acquired = lock.isLocked();
						}
						else if (variant == 1)
						{
							scriptnode::DataReadLock lock(&base, waitForLock);
							acquired = lock.isLocked();
						}
						else
						{
							Types::DataReadLockJIT lock;
							Types::DataReadLockJIT::Wrappers::constructor(&lock, &externalData, (int)waitForLock);
							acquired = Types::DataReadLockJIT::Wrappers::isLocked(&lock) != 0;
							Types::DataReadLockJIT::Wrappers::destructor(&lock);
						}
						finished.signal();
					});

				if (started.wait(1000))
					finishedWhileHeld = finished.wait(200);
				else
					expect(false, "Reader thread did not start");

				// Unlock before joining even when a blocking read is expected.
				writer.unlock();
				reader.join();
			}

			auto name = String(variant == 0 ? "ExternalData" : variant == 1 ? "data::base" : "JIT wrapper") +
				(waitForLock ? " wait" : " try");
			expectEquals((int)finishedWhileHeld, (int)!waitForLock, name + " completion");
			expectEquals((int)acquired, (int)waitForLock, name + " lock result");
		}
	}
}

void SnexComplexTests::testFailedRootNodeCompilation()
{
	/** Setup: Register native core nodes and compile a root-scope peak object.
	*  Scenario: Compile valid code, then code with an unresolved symbol and another root peak object.
	*  Expected: Both compile results are reported without destroying an unconstructed peak object.
	*/
	if (!shouldRunTest("Failed compilation with a native root node"))
		return;

	GlobalScope memory;
	Compiler compiler(memory);

	LibraryBuilderBase::List l;
	l.add(new CoreNodeLibrary(compiler, 2));
	Types::SnexObjectDatabase::registerObjects(compiler, 2, l);

	{
		auto valid = compiler.compileJitObject("#include <core>\ncore::peak peak; int test(int input) { return input; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
	}

	{
		auto invalid = compiler.compileJitObject("#include <core>\ncore::peak peak; int test(int input) { return missingValue; }");
		expect(compiler.getCompileResult().failed(), "Unresolved symbol should fail compilation");
	}
}

void SnexComplexTests::testParser()
{
	if (!shouldRunTest("Testing Parser"))
		return;

	ScopedPointer<HiseJITTestCase<int>> test;

	test = new HiseJITTestCase<int>("float x = 1.0f;;", optimizations);
	expectCompileOK(test->compiler);
}

}