#include <optional>

namespace snex { namespace jit { namespace fft_binding
{
using namespace juce;
using namespace Types;

/** Inline native storage for wrap::fft<T>. The specialised SNEX child lives alongside it. */
struct State final : scriptnode::wrap::fft_detail::Processor
{
	explicit State(ProcessingMode m) : Processor(m) {}
	using Processor::setOutputFactor;

	// Child callbacks are emitted by the wrapper inliners, not dispatched through a native T.
	void prepareChild(PrepareSpecs ps) override
	{
		spectralSpecs = ps;
		changed = true;
	}

	void resetChild() override {}

	using Lock = hise::SimpleReadWriteLock;
	Lock callbacks;
	PrepareSpecs spectralSpecs;
	bool changed = false;

	/** Stack-only guard spanning the native operations and the inlined SNEX child callbacks.
	    Setters acquire the engine's own configuration lock internally, so use a separate outer lock. */
	struct Session
	{
		void start(State& s, int writing)
		{
			state = &s;
			if (writing)
			{
				writer.emplace(s.callbacks);
				s.changed = false;
			}
			else
				reader.emplace(s.callbacks);
		}

		int reset()
		{
			if (!reader || !*reader)
				return 0;
			state->resetEngine();
			return 1;
		}

		int next(ProcessDataDyn& data)
		{
			if (!reader)
				return 0;

			const bool input = state->needsHostInput();
			if (!*reader || state->channels == 0 || state->channels != data.getNumChannels())
			{
				if (!input)
					for (int c = 0; c < data.getNumChannels(); ++c)
						FloatVectorOperations::clear(data.getRawDataPointers()[c], data.getNumSamples());
				return 0;
			}

			// Always finish the previous frame, even when it ended exactly at the block boundary.
			if (spectrum)
				state->endFrame();

			while (offset < data.getNumSamples())
			{
				if (state->remaining > 0)
					offset += state->transfer(data.getRawDataPointers(), offset, data.getNumSamples() - offset);

				// Consume complete input windows immediately. Only prime/generate on output demand.
				if (state->remaining == 0 && (input || offset < data.getNumSamples()))
				{
					if (!input)
						state->scheduleOutputFrame();
					state->beginFrame();
					// ProcessDataDyn is non-copyable. Borrow the plan's planes for this callback.
					auto planes = state->transform.spectrum();
					spectrum.emplace(planes.getRawDataPointers(), planes.getNumSamples(), planes.getNumChannels());
					return 1;
				}
			}
			return 0;
		}

		State* state = nullptr;
		std::optional<Lock::ScopedMultiWriteLock> writer;
		std::optional<Lock::ScopedTryReadLock> reader;
		std::optional<ProcessDataDyn> spectrum;
		int offset = 0;
	};

	static void prepare(State* s, PrepareSpecs* ps) { s->rebuild(*ps, false); }
	static FFTInfo* frame(State* s) { return &s->info; }
};

using Mode = State::ProcessingMode;
using Session = State::Session;

// The synthesiser has one additional non-structural control after the four common ones.
static const char* const setters[] = { "setFFTSize", "setWindowType", "setOverlap", "setDataFormat" };
static constexpr int outputHopIndex = (int)std::size(setters);

static void bind(StructType* type, Identifier name, TypeInfo result, void* ptr,
                 TypeInfo arg = {}, bool readOnly = false)
{
	FunctionData f;
	f.id = type->id.getChildId(name);
	f.returnType = result;
	if (arg.isValid())
		f.addArgs("value", arg);
	f.setConst(readOnly);
	f.function = ptr;
	type->addExternalMemberFunction(f);
}

template <Mode M> static ComplexType::Ptr registerState(Compiler& c, const char* name, ComplexType::Ptr session)
{
	static_assert(alignof(State) <= 16, "FFT engine exceeds opaque SNEX storage alignment");
	auto st = new StructType(NamespacedIdentifier(name));
	auto method = [st](Identifier name, ID result, void* ptr, bool setter = false)
	{
		bind(st, name, result, ptr, setter ? TypeInfo(ID::Double) : TypeInfo(), result != ID::Void);
	};
	method(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Constructor), ID::Void,
	       (void*)+[](void* p) { new (p) State(M); });
	method(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Destructor), ID::Void,
	       (void*)+[](void* p) { static_cast<State*>(p)->~State(); });
	method(setters[0], ID::Void, (void*)+[](State* s, double v) { s->setFFTSize(v); }, true);
	method(setters[1], ID::Void, (void*)+[](State* s, double v) { s->setWindowType(v); }, true);
	method(setters[2], ID::Void, (void*)+[](State* s, double v) { s->setOverlap(v); }, true);
	method(setters[3], ID::Void, (void*)+[](State* s, double v) { s->setDataFormat(v); }, true);
	method("getFFTSize", ID::Integer, (void*)+[](State* s) { return s->getFFTSize(); });
	method("getHopSize", ID::Integer, (void*)+[](State* s) { return s->getHopSize(); });
	method("getLatency", ID::Integer, (void*)+[](State* s) { return s->getLatency(); });
	method("changed", ID::Integer, (void*)+[](State* s) { return (int)s->changed; });
	if constexpr (M == Mode::Synthesis)
		method("setOutputHopSize", ID::Void, (void*)+[](State* s, double v) { s->setOutputFactor(v); }, true);

	auto specs = c.getComplexType(NamespacedIdentifier("PrepareSpecs"));
	auto info = c.getComplexType(NamespacedIdentifier("FFTInfo"));
	bind(st, "prepare", ID::Void, (void*)State::prepare, TypeInfo(specs, true, true));
	bind(st, "specs", TypeInfo(specs, false, true), (void*)+[](State* s) { return &s->spectralSpecs; });
	bind(st, "frame", TypeInfo(info, true, true), (void*)State::frame);
	FunctionData start;
	start.id = st->id.getChildId("start");
	start.returnType = ID::Void;
	start.addArgs("access", TypeInfo(session, false, true));
	start.addArgs("writing", TypeInfo(ID::Integer));
	start.function = (void*)+[](State* s, Session* p, int w) { p->start(*s, w); };
	st->addExternalMemberFunction(start);
	st->setInternalProperty("UseMirLabels", true);
	st->setSizeFromObjectSize(sizeof(State));
	return c.registerExternalComplexType(st);
}

static ComplexType::Ptr registerSession(Compiler& c)
{
	auto data = c.getComplexType(NamespacedIdentifier("ProcessDataDyn"));
	static_assert(alignof(Session) <= 16, "FFT session exceeds opaque SNEX storage alignment");
	auto session = new StructType(NamespacedIdentifier("FFTSession"));
	bind(session, FunctionClass::getSpecialSymbol(session->id, FunctionClass::Constructor), ID::Void,
	     (void*)+[](void* p) { new (p) Session(); });
	bind(session, FunctionClass::getSpecialSymbol(session->id, FunctionClass::Destructor), ID::Void,
	     (void*)+[](void* p) { static_cast<Session*>(p)->~Session(); });
	bind(session, "next", ID::Integer, (void*)+[](Session* p, ProcessDataDyn* d) { return p->next(*d); },
	     TypeInfo(data, false, true));
	bind(session, "reset", ID::Integer, (void*)+[](Session* p) { return p->reset(); });
	bind(session, "spectrum", TypeInfo(data, false, true), (void*)+[](Session* p) { return &*p->spectrum; });
	session->setInternalProperty("UseMirLabels", true);
	session->setSizeFromObjectSize(sizeof(Session));
	return c.registerExternalComplexType(session);
}

template <ID ValueType, Mode M> static FunctionData parameterFunction(StructType* st)
{
	FunctionData f;
	f.id = st->id.getChildId("setParameter");
	f.returnType = ID::Void;
	f.addArgs("value", TypeInfo(ValueType));
	f.templateParameters.add(TemplateParameter(f.id.getChildId("P"), 0, false));
	f.inliner = Inliner::createHighLevelInliner(f.id, [](InlineData* b)
	{
		const int index = b->toSyntaxTreeData()->templateParameters[0].constant;
		if (index < 0)
			return Result::fail("Negative FFT parameter index");
		cppgen::Base code;
		constexpr int childOffset = outputHopIndex + (M == Mode::Synthesis ? 1 : 0);
		if (index < outputHopIndex)
			code << "this->" << setters[index];
		else if (index < childOffset)
			code << "this->setOutputHopSize";
		else
			code << "this->obj.setParameter<" << String(index - childOffset) << ">";
		code << (ValueType == ID::Integer ? "((double)value);" : "(value);");
		return SyntaxTreeInlineParser(b, { "value" }, code).flush();
	});
	return f;
}

template <Mode M> static void registerEnums(NamespaceHandler& nh, const NamespacedIdentifier& wrapper)
{
	using P = typename scriptnode::wrap::fft_detail::ParameterLayout<M>::Parameters;
	using Size = State::FFTSize;
	NamespaceHandler::ScopedNamespaceSetter parent(nh, wrapper);
	auto addEnum = [&](Identifier name, std::initializer_list<std::pair<Identifier, int>> values)
	{
		auto id = wrapper.getChildId(name);
		nh.addSymbol(id, TypeInfo(ID::Integer), NamespaceHandler::Enum, {});
		NamespaceHandler::ScopedNamespaceSetter scope(nh, id);
		for (auto& v : values)
		{
			auto key = id.getChildId(v.first);
			nh.addSymbol(key, TypeInfo(ID::Integer), NamespaceHandler::EnumValue, {});
			nh.addConstant(key, v.second);
		}
	};
	addEnum("Parameters", { { "FFTSize", (int)P::FFTSize }, { "WindowType", (int)P::WindowType },
	                        { "Overlap", (int)P::Overlap }, { "DataFormat", (int)P::DataFormat } });
	if constexpr (M == Mode::Synthesis)
	{
		static_assert((int)P::OutputHopSize == outputHopIndex);
		auto id = wrapper.getChildId("Parameters");
		NamespaceHandler::ScopedNamespaceSetter scope(nh, id);
		auto key = id.getChildId("OutputHopSize");
		nh.addSymbol(key, TypeInfo(ID::Integer), NamespaceHandler::EnumValue, {});
		nh.addConstant(key, (int)P::OutputHopSize);
	}
	addEnum("FFTSize", { { "S32", (int)Size::S32 }, { "S64", (int)Size::S64 }, { "S128", (int)Size::S128 },
	                     { "S256", (int)Size::S256 }, { "S512", (int)Size::S512 }, { "S1024", (int)Size::S1024 },
	                     { "S2048", (int)Size::S2048 }, { "S4096", (int)Size::S4096 },
	                     { "S8192", (int)Size::S8192 }, { "S16384", (int)Size::S16384 } });
}

static Result inlineBody(InlineData* b, StructType* st, const StringArray& args, const cppgen::Base& code)
{
	SyntaxTreeInlineParser parser(b, args, code);
	auto d = b->toSyntaxTreeData();
	parser.addExternalExpression("engine", new Operations::MemoryReference(d->location,
		d->object->clone(d->location), TypeInfo(st->getMemberComplexType("engine"), false, true),
		(int)st->getMemberOffset("engine")));
	return parser.flush();
}

static bool hasCallback(StructType* st, const char* name)
{
	FunctionClass::Ptr fc = st->getMemberComplexType("obj")->getFunctionClass();
	return fc->hasFunction(fc->getClassName().getChildId(name));
}

static void addChildPrepare(StructType* st, cppgen::Base& code, bool reset)
{
	if (hasCallback(st, "prepare"))
		code << "this->obj.prepare(this->engine.specs());";
	if (reset && hasCallback(st, "reset"))
		code << "this->obj.reset();";
}

template <Mode M> static void registerWrapper(Compiler& c, int numChannels, ComplexType::Ptr session,
                                              const char* name, const char* stateName)
{
	auto state = registerState<M>(c, stateName, session);
	auto wrapper = WrapBuilder::getWrapId(name);
	TemplateClassBuilder fft(c, wrapper);
	fft.addTypeTemplateParameter("ObjectClass");
	fft.setInitialiseStructFunction([state](const TemplateObject::ConstructData& cd, StructType* st)
	{
		st->addMember("obj", cd.tp[0].type);
		st->addMember("engine", TypeInfo(state));
		st->setInternalProperty(WrapIds::ObjectIndex, 0);
		st->setInternalProperty(WrapIds::IsNode, true);
		st->setInternalProperty(WrapIds::IsObjectWrapper, true);
		st->setInternalProperty(WrapIds::GetSelfAsObject, true);
		FunctionClass::Ptr fc = st->getMemberComplexType("obj")->getFunctionClass();
		Array<FunctionData> matches;
		fc->addMatchingFunctions(matches, fc->getClassName().getChildId("setFFTInfo"));
		st->setInternalProperty("HasFFTInfo", !matches.isEmpty());
		if (!matches.isEmpty())
		{
			const auto& f = matches.getReference(0);
			auto info = cd.handler->getComplexType(NamespacedIdentifier("FFTInfo"));
			if (matches.size() != 1 || f.returnType.getType() != ID::Void || f.args.size() != 1
			    || !f.args[0].typeInfo.isConst() || !f.args[0].typeInfo.isRef()
			    || f.args[0].typeInfo.getTypedIfComplexType<StructType>() != info.get())
				*cd.r = Result::fail("Expected void setFFTInfo(const FFTInfo&)");
		}
	});
	fft.addFunction(WrapBuilder::createGetObjectFunction);
	fft.addFunction(WrapBuilder::createGetWrappedObjectFunction);
	fft.addFunction(parameterFunction<ID::Double, M>);
	fft.addFunction(parameterFunction<ID::Integer, M>);
	auto addControl = [&fft](const char* name, bool setter, bool structural = true)
	{
		fft.addFunction([name, setter, structural](StructType* st)
		{
			FunctionData f;
			f.id = st->id.getChildId(name);
			f.returnType = setter ? ID::Void : ID::Integer;
			if (setter)
				f.addArgs("value", TypeInfo(ID::Double));
			else
				f.setConst(true);
			f.inliner = Inliner::createHighLevelInliner(f.id, [name, setter, structural, st](InlineData* b)
			{
				cppgen::Base code;
				if (setter && !structural)
					code << "this->engine." << name << "(value);";
				else if (setter)
				{
					code << "FFTSession access; this->engine.start(access, 1);";
					code << "this->engine." << name << "(value);";
					if (hasCallback(st, "prepare") || hasCallback(st, "reset"))
					{
						code << "if (this->engine.changed()) {";
						addChildPrepare(st, code, true);
						code << "}";
					}
				}
				else
					code << "return this->engine." << name << "();";
				return inlineBody(b, st, setter ? StringArray { "value" } : StringArray {}, code);
			});
			return f;
		});
	};
	for (auto name : setters)
		addControl(name, true);
	if constexpr (M == Mode::Synthesis)
		addControl("setOutputHopSize", true, false);
	for (auto name : { "getFFTSize", "getHopSize", "getLatency" })
		addControl(name, false);
	auto addCallback = [&](ScriptnodeCallbacks::ID id, int channels)
	{
		auto proto = ScriptnodeCallbacks::getPrototype(&c, id, channels);
		fft.addFunction([proto, id, channels](StructType* st)
		{
			auto f = proto;
			f.id = st->id.getChildId(proto.id.getIdentifier());
			f.inliner = Inliner::createHighLevelInliner(f.id, [st, id, channels](InlineData* b)
			{
				cppgen::Base code(cppgen::Base::OutputType::WrapInBlock);
				StringArray args;
				if (id == ScriptnodeCallbacks::PrepareFunction)
				{
					args.add("specs");
					code << "FFTSession access; this->engine.start(access, 1);";
					code << "this->engine.prepare(specs);";
					addChildPrepare(st, code, false);
				}
				else if (id == ScriptnodeCallbacks::ResetFunction)
				{
					code << "FFTSession access; this->engine.start(access, 0);";
					if (hasCallback(st, "reset"))
						code << "if (access.reset()) this->obj.reset();";
					else
						code << "access.reset();";
				}
				else
				{
					args.add("data");
					code << "FFTSession access; this->engine.start(access, 0);";
					code << (channels == -1 ? "while (access.next(data)) {"
					                        : "while (access.next(data.as<ProcessDataDyn>())) {");
					if (st->getInternalProperty("HasFFTInfo", false))
						code << "this->obj.setFFTInfo(this->engine.frame());";
					code << "this->obj.process(access.spectrum());";
					code << "}";
				}
				return inlineBody(b, st, args, code);
			});
			return f;
		});
	};
	addCallback(ScriptnodeCallbacks::PrepareFunction, numChannels);
	addCallback(ScriptnodeCallbacks::ResetFunction, numChannels);
	addCallback(ScriptnodeCallbacks::ProcessFunction, -1);
	for (int i = 1; i <= numChannels; ++i)
		addCallback(ScriptnodeCallbacks::ProcessFunction, i);
	fft.flush();
	registerEnums<M>(c.getNamespaceHandler(), wrapper);
}

static void registerFFT(Compiler& c, int numChannels)
{
	auto session = registerSession(c);
	registerWrapper<Mode::Inplace>(c, numChannels, session, "fft", "FFTState");
	registerWrapper<Mode::Analysis>(c, numChannels, session, "fft_analyser", "FFTAnalyserState");
	registerWrapper<Mode::Synthesis>(c, numChannels, session, "fft_synthesiser", "FFTSynthesiserState");
}
}}}
