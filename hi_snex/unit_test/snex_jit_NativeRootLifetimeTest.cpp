namespace snex
{
namespace native_root_test
{
struct Trace
{
	int attempts = 0, destroyed = 0, payloads = 0, failAt = 0;
	bool valid = true;
	juce::Array<void*> live;
	void* expectedNext = nullptr; // Separate instances may be released in either order.
	juce::String events;
};

static thread_local Trace* trace = nullptr;

struct Owner
{
	struct Payload
	{
		Payload() { ++trace->payloads; }
		~Payload() { --trace->payloads; }
	};

	std::unique_ptr<Payload> payload = std::make_unique<Payload>();

	Owner()
	{
		trace->events << "+";
		if (++trace->attempts == trace->failAt)
			throw juce::String("Native owner initialisation failed");
		trace->valid &= !trace->live.contains(this);
		trace->live.add(this);
	}

	static void destroy(void* address)
	{
		trace->events << "-";
		++trace->destroyed;
		trace->valid &= (trace->expectedNext != nullptr ? trace->expectedNext : trace->live.getLast()) == address;
		trace->expectedNext = nullptr;
		if (trace->live.contains(address))
		{
			trace->live.removeFirstMatchingValue(address);
			static_cast<Owner*>(address)->~Owner();
		}
	}

	static int serial(void* address)
	{
		// Check the address before dereferencing: zeroed or copied storage is not a live Owner.
		return trace->live.indexOf(address) + 1;
	}
};

static void registerOwner(jit::Compiler& compiler)
{
	using namespace jit;
	auto st = new StructType(NamespacedIdentifier("NativeOwner"));
	auto add = [st](juce::Identifier name, Types::ID result, void* ptr)
	{
		FunctionData f;
		f.id = st->id.getChildId(name);
		f.returnType = result;
		if (name == juce::Identifier("serial"))
			f.setConst(true);
		st->addJitCompiledMemberFunction(f);
		st->injectMemberFunctionPointer(f, ptr);
	};
	add(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Constructor), Types::ID::Void,
	    (void*)+[](void* p) { new (p) Owner(); });
	add(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Destructor), Types::ID::Void, (void*)Owner::destroy);
	add("serial", Types::ID::Integer, (void*)Owner::serial);
	add("record", Types::ID::Void, (void*)+[](void* p) { trace->events << Owner::serial(p); });
	st->setSizeFromObjectSize(sizeof(Owner));
	compiler.registerExternalComplexType(st);
}
}

/** Setup: Pointer-sized native owners in global, nested and templated SNEX storage.
 *  Scenario: Compile, call, share or discard a program, including invalid source and failed initialisation.
 *  Expected: Live addresses match actual receivers, owners unwind once in reverse order, no payload survives.
 */
void SnexFFTTest::testNativeRootLifetime()
{
	if (!shouldRunTest("native-root-lifetime"))
		return;

	using namespace native_root_test;

	/** Setup: Two native owners with handwritten child and parent lifecycle bodies.
	 *  Scenario: Construct normally or fail during placement of the second owner.
	 *  Expected: Only completed objects run destructor bodies, before their members are destroyed.
	 */
	for (bool interpret : { false, true })
	{
		for (bool fail : { false, true })
		{
			Trace log;
			log.failAt = fail ? 2 : 0;
			juce::ScopedValueSetter<Trace*> active(trace, &log);
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);
			compiler.setUseInterpreter(interpret);
			registerOwner(compiler);
			{
				auto obj = compiler.compileJitObject(R"(
					struct Child
					{
						NativeOwner a;
						Child() { a.record(); }
						~Child() { a.record(); }
					};
					struct Parent
					{
						Child child;
						NativeOwner b;
						Parent() { b.record(); }
						~Parent() { b.record(); }
					};
					Parent parent;
					int check(int unused) { return parent.b.serial(); }
				)");
				expect((bool)obj == !fail, compiler.getCompileResult().getErrorMessage());
				if (fail) expect(compiler.getCompileResult().getErrorMessage().contains("Native owner initialisation failed"));
				else expectEquals(log.events, String("+1+2"));
			}
			expectEquals(log.events, String(fail ? "+1+1-" : "+1+22-1-"));
			expect(log.valid && log.live.isEmpty() && log.payloads == 0);
		}
	}

	/** Setup: A templated base and derived object sharing storage between MIR and the interpreter.
	 *  Scenario: End and replay the same linked program, then release it.
	 *  Expected: One placement per instance, base body before derived, reverse teardown with live receivers.
	 */
	{
		Trace log;
		juce::ScopedValueSetter<Trace*> active(trace, &log);
		{
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);
			registerOwner(compiler);
			jit::FunctionCollectionBase::InitialState initial;
			compiler.setInitialStateTarget(&initial);
			auto objects = compiler.compileJitAndInterpreter(R"(
				template <int N> struct Base
				{
					NativeOwner a;
					Base() { a.record(); }
					~Base() { a.record(); }
				};
				template <int N> struct Derived: public Base<N>
				{
					NativeOwner b;
					Derived() { b.record(); }
					~Derived() { b.record(); }
				};
				Derived<1> parent;
				int check(int unused) { return parent.b.serial(); }
			)");
			expect(objects.first && objects.second, compiler.getCompileResult().getErrorMessage());
			if (objects.first && objects.second)
			{
				expectEquals(log.events, String("+1+2"));
				expectEquals(objects.first["check"].call<int>(0), 2);
				initial.endInstance();
				expectEquals(log.events, String("+1+22-1-"));
				auto replay = initial.beginInstance();
				expect(replay.wasOk(), replay.getErrorMessage());
				if (replay.wasOk()) expectEquals(objects.second["check"].call<int>(0), 2);
			}
		}
		expectEquals(log.events, String("+1+22-1-+1+22-1-"));
		expect(log.valid && log.live.isEmpty() && log.payloads == 0);
	}

	const juce::String code = R"(
		struct Parent { int tag = 42; NativeOwner member; };
		template <typename T> struct Wrapper { T obj; NativeOwner handle; };
		NativeOwner globalOwner;
		Parent parent;
		Wrapper<Parent> wrapped;
		int check(int unused)
		{
			return globalOwner.serial() * 1000 + parent.member.serial() * 100
			     + wrapped.obj.member.serial() * 10 + wrapped.handle.serial();
		}
	)";

	/** Setup: A live instance with four owners and a destination already holding a copy of A.
	 *  Scenario: Fail on B's fourth placement, after completing the first member of its wrapper.
	 *  Expected: Only B's three completed owners unwind. Both handles still refer to the original live A.
	 */
	{
		Trace log;
		juce::ScopedValueSetter<Trace*> active(trace, &log);
		{
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);
			compiler.setUseInterpreter(false);
			registerOwner(compiler);
			auto a = compiler.compileJitObject(code);
			expect((bool)a, compiler.getCompileResult().getErrorMessage());
			if (a)
			{
				auto destination = a;
				auto original = log.live;
				log.failAt = 8;
				auto result = a.instantiate(destination);
				expect(result.failed() && result.getErrorMessage().contains("Native owner initialisation failed"),
				       result.getErrorMessage());
				expectEquals(log.attempts, 8);
				expectEquals(log.destroyed, 3);
				expectEquals(log.payloads, 4);
				expect(log.valid && log.live == original);
				expect(destination.getFunctionCollection() == a.getFunctionCollection());
				expectEquals(a["check"].call<int>(0), 1234);
				a = {};
				if (destination)
					expectEquals(destination["check"].call<int>(0), 1234);
			}
		}
		expectEquals(log.destroyed, 7);
		expect(log.valid && log.live.isEmpty() && log.payloads == 0);
	}

	/** Setup: One MIR program with a scalar counter or a heap-backed counter and native owner.
	 *  Scenario: Instantiate after mutating A, copy handles, then drop the compiler and either instance.
	 *  Expected: Code is shared, state is fresh, and the last handle to each instance controls teardown.
	 */
	for (bool native : { false, true })
	{
		for (bool releaseA : { false, true })
		{
			Trace log;
			juce::ScopedValueSetter<Trace*> active(trace, &log);
			jit::JitObject a, b;
			{
				jit::GlobalScope scope;
				jit::Compiler compiler(scope);
				compiler.setUseInterpreter(false);
				if (native)
					registerOwner(compiler);
				a = compiler.compileJitObject(native ? R"(
					NativeOwner owner;
					heap<int> values;
					int serial() { return owner.serial(); }
					int increment()
					{
						if (values.size() == 0)
						{
							values.setSize(1);
							values[0] = 0;
						}
						values[0] = values[0] + 1;
						return values[0];
					}
				)" : "int counter = 0; int increment() { return ++counter; }");
				expect((bool)a, compiler.getCompileResult().getErrorMessage());
				if (!a)
					continue;

				auto copy = a;
				expectEquals(a["increment"].call<int>(), 1);
				expectEquals(copy["increment"].call<int>(), 2);
				auto result = copy.instantiate(b);
				expect(result.wasOk() && b, result.getErrorMessage());
				if (result.failed() || !b)
					continue;

				auto first = a["increment"];
				auto second = b["increment"];
				expect(first.function != nullptr && first.function == second.function);
				expect(first.object != nullptr && second.object != nullptr && first.object != second.object);
				expectEquals(second.call<int>(), 1);
				if (native)
				{
					expectEquals(a["serial"].call<int>(), 1);
					expectEquals(b["serial"].call<int>(), 2);
					auto left = a.getVariablePtr<Types::HeapStorage>("values");
					auto right = b.getVariablePtr<Types::HeapStorage>("values");
					expect(left && right && left != right && left->data.get() != right->data.get());
				}
			}

			auto& released = releaseA ? a : b;
			auto& survivor = releaseA ? b : a;
			auto lastHandle = released;
			released = {};
			expectEquals(log.destroyed, 0);
			if (native)
			{
				expectEquals(log.payloads, 2);
				expectEquals(lastHandle["serial"].call<int>(), releaseA ? 1 : 2);
				log.expectedNext = log.live[releaseA ? 0 : 1];
			}
			lastHandle = {};
			if (native)
			{
				expectEquals(log.destroyed, 1);
				expectEquals(log.payloads, 1);
				expectEquals(survivor["serial"].call<int>(), 1);
			}
			expectEquals(survivor["increment"].call<int>(), releaseA ? 2 : 3);
			survivor = {};
			expectEquals(log.destroyed, native ? 2 : 0);
			expect(log.valid && log.live.isEmpty() && log.payloads == 0);
		}
	}

	for (int scenario = 0; scenario < 4; ++scenario)
	{
		Trace log;
		juce::ScopedValueSetter<Trace*> active(trace, &log);
		const bool shared = scenario == 1;
		const bool badSource = scenario == 2;
		const bool badInit = scenario == 3;
		if (badInit)
			log.failAt = 4; // Three live owners, including the first member of wrapped.
		{
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);
			registerOwner(compiler);
			if (shared)
			{
				auto objects = compiler.compileJitAndInterpreter(code);
				expect(objects.first && objects.second, compiler.getCompileResult().getErrorMessage());
				if (objects.first && objects.second)
				{
					expectEquals(objects.second["check"].call<int>(0), 1234);
					objects.second = {};
					expectEquals(objects.first["check"].call<int>(0), 1234);
				}
			}
			else
			{
				auto source = badSource ? code + "void broken() { parent = wrapped.obj; }" : code;
				auto obj = compiler.compileJitObject(source);
				if (badSource || badInit)
				{
					expect(!obj && compiler.getCompileResult().failed());
					const auto error = compiler.getCompileResult().getErrorMessage();
					expect(error.contains(badInit ? "Native owner initialisation failed" : "Cannot copy-assign"), error);
					expectEquals(log.payloads, 0, "cleanup before compiler destruction");
				}
				else
				{
					expect((bool)obj, compiler.getCompileResult().getErrorMessage());
					if (obj)
					{
						expectEquals(obj["check"].call<int>(0), 1234);
						expectEquals(log.payloads, 4);
					}
				}
			}
		}
		expect(log.valid, "owner address or destruction order mismatch");
		expectEquals(log.attempts, badSource ? 0 : 4);
		expectEquals(log.destroyed, badSource ? 0 : (badInit ? 3 : 4));
		expectEquals(log.payloads, 0);
		expect(log.live.isEmpty());
	}
}

/** Setup: A native owner, a containing struct and a wrapper that only owns storage transitively.
 *  Scenario: Compile copy operations separately and execute equivalent reference operations.
 *  Expected: Reject each copy before construction. Aliases never create or destroy owners.
 */
void SnexFFTTest::testNativeCopyPolicy()
{
	if (!shouldRunTest("native-copy-policy"))
		return;

	using namespace native_root_test;
	const juce::String definitions = R"(
		struct Parent { NativeOwner member; };
		template <typename T> struct Wrapper { T obj; };
	)";

	struct Rejection { const char* source; const char* diagnostic; };
	const Rejection copies[] =
	{
		{ "void test() { other = original; }", "Cannot copy-assign" },
		{ "void test() { TYPE copy = original; }", "Cannot copy-initialise" },
		{ "void test() { auto copy = original; }", "Cannot copy-initialise" },
		{ "void test() { const auto copy = original; }", "Cannot copy-initialise" },
		{ "void test(const TYPE& value) { auto copy = value; }", "Cannot copy-initialise" },
		{ "TYPE copy = original;", "Cannot copy-initialise" },
		{ "void test(TYPE value) {}", "Cannot pass" },
		{ "void test(const TYPE value) {}", "Cannot pass" },
		{ "TYPE test() { return original; }", "Cannot return" },
		{ "template <typename T> void take(T x) {} void test() { take<TYPE>(original); }", "Cannot pass" },
		{ "auto test() { return original; }", "Cannot return" },
		{ "void test(TYPE& value) { value = original; }", "Cannot copy-assign" }
	};

	for (juce::String type : { "NativeOwner", "Parent", "Wrapper<Parent>", "span<NativeOwner, 2>" })
	{
		for (auto test : copies)
		{
			Trace log;
			juce::ScopedValueSetter<Trace*> active(trace, &log);
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);
			registerOwner(compiler);
			auto code = definitions + type + " original; " + type + " other; "
			          + juce::String(test.source).replace("TYPE", type);
			auto obj = compiler.compileJitObject(code);
			auto error = compiler.getCompileResult().getErrorMessage();
			expect(!obj && error.contains(test.diagnostic), type + ": " + test.source + " -> " + error);
			expectEquals(log.attempts, 0, type + ": failed compilation constructed an owner");
		}
	}

	// Also exercise the actual native node registration, not just the instrumented owner.
	for (bool byReference : { false, true })
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		Types::LibraryBuilderBase::List libraries;
		libraries.add(new Types::CoreNodeLibrary(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		juce::String code = "#include <core>\nstruct A { core::gain<1> gain; }; struct B { A obj; };\n";
		code << "void take(B" << (byReference ? "&" : "") << " value) {}";
		auto obj = compiler.compileJitObject(code);
		auto error = compiler.getCompileResult().getErrorMessage();
		expect(byReference ? (bool)obj : (!obj && error.contains("Cannot pass")), error);
	}

	Trace log;
	juce::ScopedValueSetter<Trace*> active(trace, &log);
	{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		registerOwner(compiler);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		auto obj = compiler.compileJitObject(definitions + R"(
			Wrapper<Parent> original;
			Wrapper<Parent>& borrow(Wrapper<Parent>& value) { return value; }
			const Wrapper<Parent>& view(const Wrapper<Parent>& value) { return value; }
			int read(const Wrapper<Parent>& value) { return value.obj.member.serial(); }
			int inspect(NativeOwner& owner) { return owner.serial(); }
			int test(int input)
			{
				auto& a = original;
				const auto& b = original;
				Parent& p = a.obj;
				const NativeOwner& c = b.obj.member;
				return read(view(borrow(a))) + inspect(p.member) + c.serial();
			}
			FFTInfo frame;
			FFTInfo copyFrame(FFTInfo value) { return value; }
			int plain(int input)
			{
				frame.frameIndex = input;
				auto a = frame;
				FFTInfo b = a;
				b = copyFrame(a);
				frame.frameIndex = 0;
				return b.frameIndex;
			}
			void borrowed(block samples, PrepareSpecs specs, ExternalData data) {}
		)");
		expect((bool)obj, compiler.getCompileResult().getErrorMessage());
		if (obj)
		{
			expectEquals(obj["test"].call<int>(0), 3);
			expectEquals(obj["test"].call<int>(0), 3);
			expectEquals(obj["plain"].call<int>(12), 12);
			expectEquals(log.attempts, 1);
			expectEquals(log.destroyed, 0);
		}
	}
	expect(log.valid && log.live.isEmpty() && log.destroyed == 1 && log.payloads == 0);
}
}
