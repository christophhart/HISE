namespace snex
{
namespace native_root_test
{
struct Trace
{
	int attempts = 0, destroyed = 0, payloads = 0, failAt = 0;
	bool valid = true;
	juce::Array<void*> live;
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
		if (++trace->attempts == trace->failAt)
			throw juce::String("Native owner initialisation failed");
		trace->valid &= !trace->live.contains(this);
		trace->live.add(this);
	}

	static void destroy(void* address)
	{
		++trace->destroyed;
		trace->valid &= trace->live.getLast() == address;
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
		st->addJitCompiledMemberFunction(f);
		st->injectMemberFunctionPointer(f, ptr);
	};
	add(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Constructor), Types::ID::Void,
	    (void*)+[](void* p) { new (p) Owner(); });
	add(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Destructor), Types::ID::Void, (void*)Owner::destroy);
	add("serial", Types::ID::Integer, (void*)Owner::serial);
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
}
