#include <optional>

namespace snex { namespace jit { namespace fft_binding
{
using namespace juce;
using namespace Types;

using ProcessorBase = scriptnode::wrap::fft_detail::Processor;
using Player = scriptnode::wrap::fft_detail::PlayerProcessor;
using Mode = ProcessorBase::ProcessingMode;

/** Inline native storage. Keep the player-only provider and transport state out of other modes. */
template <class Engine> struct EngineState final : Engine
{
	using State = EngineState<Engine>;
	static constexpr bool isPlayer = std::is_same_v<Engine, Player>;
	explicit EngineState(Mode m) : Engine(m) {}
	using Engine::setOutputFactor;

	// Child callbacks are emitted by the wrapper inliners, not dispatched through a native T.
	void prepareChild(PrepareSpecs ps) override
	{
		spectralSpecs = ps;
		changed = true;
	}

	// Native transport changes request the inlined child reset before the next spectral callback.
	void resetChild() override { resetRequested = true; }
	bool resetRequested = false;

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

		int beginPlayback()
		{
			if (!reader || !*reader || state->channels == 0)
				return 0;

			if (state->externalData.obj != nullptr)
			{
				provider.emplace(state);
				if (!*provider)
					return 0;
			}

			state->resetRequested = false;
			ready = state->preparePlayback();
			return state->resetRequested;
		}

		int handleEvent(HiseEvent& e)
		{
			if (!reader || !*reader || !e.isNoteOn())
				return 0;
			state->resetRequested = false;
			state->startNote(e);
			return state->resetRequested;
		}

		int next(ProcessDataDyn& data)
		{
			if (!reader)
				return 0;

			const bool input = state->needsHostInput();
			if (!*reader || !ready || state->channels == 0 || state->channels != data.getNumChannels())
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
		// Release the provider before the outer configuration guard.
		std::conditional_t<isPlayer, std::optional<scriptnode::DataTryReadLock>, bool> provider {};
		bool ready = !isPlayer;
		std::optional<ProcessDataDyn> spectrum;
		int offset = 0;
	};

	static void prepare(State* s, PrepareSpecs* ps) { s->rebuild(*ps, false); }
	static FFTInfo* frame(State* s) { return &s->info; }
};

using State = EngineState<ProcessorBase>;
using PlayerState = EngineState<Player>;

// Distinguish our lazily registered types from user structs with the same name.
struct BridgeType final : StructType
{
	using StructType::StructType;
};

// Native parameter order: structural controls, mode-specific transport, child parameters.
static const char* const setters[] = { "setFFTSize", "setWindowType", "setOverlap", "setDataFormat" };
static const char* const transport[] = { "setPosition", "setInputHopSize", "setOutputHopSize",
                                        "setLoopEnabled", "setPositionMode" };

template <Mode M> static const char* transportSetter(int index)
{
	if constexpr (M == Mode::ExternalData)
		return index < (int)std::size(transport) ? transport[index] : nullptr;
	if constexpr (M == Mode::Synthesis)
		return index == 0 ? "setOutputHopSize" : nullptr;
	return nullptr;
}

template <Mode M> static const char* sessionDeclaration()
{
	return M == Mode::ExternalData ? "FFTPlayerSession access; " : "FFTSession access; ";
}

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
	using State = std::conditional_t<M == Mode::ExternalData, PlayerState, fft_binding::State>;
	using Session = typename State::Session;
	static_assert(alignof(State) <= 16, "FFT engine exceeds opaque SNEX storage alignment");
	auto st = new BridgeType(NamespacedIdentifier(name));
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
	if constexpr (M == Mode::Synthesis || M == Mode::ExternalData)
		method("setOutputHopSize", ID::Void, (void*)+[](State* s, double v) { s->setOutputFactor(v); }, true);
	if constexpr (M == Mode::ExternalData)
	{
		method("setPosition", ID::Void, (void*)+[](State* s, double v) { s->setPosition(v); }, true);
		method("setInputHopSize", ID::Void, (void*)+[](State* s, double v) { s->setInputHopSize(v); }, true);
		method("setLoopEnabled", ID::Void, (void*)+[](State* s, double v) { s->setLoopEnabled(v); }, true);
		method("setPositionMode", ID::Void, (void*)+[](State* s, double v) { s->setPositionMode(v); }, true);
		method("getPosition", ID::Double, (void*)+[](State* s) { return s->getPosition(); });
		auto sample = c.getComplexType(NamespacedIdentifier("FFTCurrentSample"));
		bind(st, "getCurrentSample", TypeInfo(sample, false, true),
		     (void*)+[](State* s) { return &s->getCurrentSample(); });
		auto source = ScriptnodeCallbacks::getPrototype(&c, ScriptnodeCallbacks::SetExternalDataFunction, 2);
		source.id = st->id.getChildId("setExternalData");
		source.returnType = ID::Integer;
		source.function = (void*)+[](State* s, const snex::ExternalData* d, int index) -> int
		{
			s->resetRequested = false;
			s->setExternalData(*d, index);
			return s->resetRequested;
		};
		st->addExternalMemberFunction(source);
	}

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

template <class State> static ComplexType::Ptr registerSession(Compiler& c, const char* name)
{
	using Session = typename State::Session;
	auto data = c.getComplexType(NamespacedIdentifier("ProcessDataDyn"));
	static_assert(alignof(Session) <= 16, "FFT session exceeds opaque SNEX storage alignment");
	auto session = new BridgeType(NamespacedIdentifier(name));
	if constexpr (State::isPlayer)
	{
		auto event = c.getComplexType(NamespacedIdentifier("HiseEvent"));
		bind(session, "handleEvent", ID::Integer, (void*)+[](Session* p, HiseEvent* e) { return p->handleEvent(*e); },
		     TypeInfo(event, false, true));
		bind(session, "beginPlayback", ID::Integer, (void*)+[](Session* p) { return p->beginPlayback(); });
	}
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
		constexpr int common = (int)std::size(setters);
		constexpr int childOffset = scriptnode::wrap::fft_detail::ParameterLayout<M>::childOffset;
		if (index < common)
			code << "this->" << setters[index];
		else if (index < childOffset)
			code << "this->" << transportSetter<M>(index - common);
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
	if constexpr (M == Mode::ExternalData)
		addEnum("PositionMode", { { "Playback", (int)Player::PositionMode::Playback },
		                          { "Manual", (int)Player::PositionMode::Manual } });
	if constexpr (M == Mode::Synthesis || M == Mode::ExternalData)
	{
		auto id = wrapper.getChildId("Parameters");
		NamespaceHandler::ScopedNamespaceSetter scope(nh, id);
		auto add = [&](Identifier name, P index)
		{
			auto key = id.getChildId(name);
			nh.addSymbol(key, TypeInfo(ID::Integer), NamespaceHandler::EnumValue, {});
			nh.addConstant(key, (int)index);
		};
		if constexpr (M == Mode::ExternalData)
		{
			add("Position", P::Position);
			add("InputHopSize", P::InputHopSize);
			add("LoopEnabled", P::LoopEnabled);
			add("PositionMode", P::PositionMode);
		}
		add("OutputHopSize", P::OutputHopSize);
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

// The compiler collects native imports from every registered complex type. Keep <wrap> free of
// FFT imports until a specialisation actually needs its engine and stack guard.
template <Mode M> static ComplexType::Ptr getOrRegisterState(Compiler& c, const char* stateName, Result& result)
{
	// A user-defined struct with the same name must never be used as opaque native storage.
	auto lookup = [&](const char* name)
	{
		auto type = c.getComplexType(NamespacedIdentifier(name));
		auto bridge = dynamic_cast<BridgeType*>(type.get());
		if (type != nullptr && (bridge == nullptr || bridge->id != NamespacedIdentifier(name)))
			result = Result::fail(String("FFT bridge type name already in use: ") + name);
		return type;
	};
	if (auto state = lookup(stateName))
		return state;

	constexpr bool player = M == Mode::ExternalData;
	const char* sessionName = player ? "FFTPlayerSession" : "FFTSession";
	auto session = lookup(sessionName);
	if (result.failed())
		return nullptr;
	if (session == nullptr)
		session = registerSession<std::conditional_t<player, PlayerState, State>>(c, sessionName);

	return registerState<M>(c, stateName, session);
}

template <Mode M> static void registerWrapper(Compiler& c, int numChannels, const char* name, const char* stateName)
{
	auto wrapper = WrapBuilder::getWrapId(name);
	TemplateClassBuilder fft(c, wrapper);
	fft.addTypeTemplateParameter("ObjectClass");
	fft.setInitialiseStructFunction([&c, stateName](const TemplateObject::ConstructData& cd, StructType* st)
	{
		auto state = getOrRegisterState<M>(c, stateName, *cd.r);
		if (cd.r->failed())
			return;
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
	auto addControl = [&fft](const char* name, bool setter, bool structural = true, ID type = ID::Double)
	{
		fft.addFunction([name, setter, structural, type](StructType* st)
		{
			FunctionData f;
			f.id = st->id.getChildId(name);
			f.returnType = setter ? ID::Void : ID::Integer;
			if (setter)
				f.addArgs("value", TypeInfo(type));
			else
				f.setConst(true);
			f.inliner = Inliner::createHighLevelInliner(f.id, [name, setter, structural, type, st](InlineData* b)
			{
				cppgen::Base code;
				if (setter)
				{
					if (structural)
						code << sessionDeclaration<M>() << "this->engine.start(access, 1);";
					code << "this->engine." << name << (type == ID::Integer ? "((double)value);" : "(value);");
					if (structural && (hasCallback(st, "prepare") || hasCallback(st, "reset")))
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
	addControl("setFFTSize", true, true, ID::Integer);
	constexpr int count = scriptnode::wrap::fft_detail::ParameterLayout<M>::childOffset;
	for (int i = 0; i < count - (int)std::size(setters); ++i)
		addControl(transportSetter<M>(i), true, false);
	if constexpr (M == Mode::ExternalData)
	{
		addControl("setPositionMode", true, false, ID::Integer);
		auto sample = c.getComplexType(NamespacedIdentifier("FFTCurrentSample"));
		for (bool position : { false, true })
		{
			fft.addFunction([sample, position](StructType* st)
			{
				FunctionData f;
				f.id = st->id.getChildId(position ? "getPosition" : "getCurrentSample");
				f.returnType = position ? TypeInfo(ID::Double) : TypeInfo(sample, false, true);
				f.setConst(position);
				f.inliner = Inliner::createHighLevelInliner(f.id, [st, position](InlineData* b)
				{
					cppgen::Base code;
					code << (position ? "return this->engine.getPosition();"
					                  : "return this->engine.getCurrentSample();");
					return inlineBody(b, st, {}, code);
				});
				return f;
			});
		}
	}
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
				const bool write = id == ScriptnodeCallbacks::PrepareFunction
				                || id == ScriptnodeCallbacks::SetExternalDataFunction;
				code << sessionDeclaration<M>();
				code << (write ? "this->engine.start(access, 1);" : "this->engine.start(access, 0);");
				auto resetIfRequested = [&](const char* call)
				{
					if (hasCallback(st, "reset"))
						code << "if (" << call << ") this->obj.reset();";
					else
						code << call << ";";
				};
				if (id == ScriptnodeCallbacks::PrepareFunction)
				{
					args.add("specs");
					code << "this->engine.prepare(specs);";
					addChildPrepare(st, code, false);
				}
				else if (id == ScriptnodeCallbacks::ResetFunction)
					resetIfRequested("access.reset()");
				else if (id == ScriptnodeCallbacks::SetExternalDataFunction)
				{
					args.add("data");
					args.add("index");
					resetIfRequested("this->engine.setExternalData(data, index)");
				}
				else if (id == ScriptnodeCallbacks::HandleEventFunction)
				{
					args.add("e");
					resetIfRequested("access.handleEvent(e)");
				}
				else
				{
					args.add("data");
					if constexpr (M == Mode::ExternalData)
						resetIfRequested("access.beginPlayback()");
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
	if constexpr (M == Mode::ExternalData)
	{
		addCallback(ScriptnodeCallbacks::SetExternalDataFunction, numChannels);
		addCallback(ScriptnodeCallbacks::HandleEventFunction, numChannels);
	}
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
	auto sample = new StructType(NamespacedIdentifier("FFTCurrentSample"));
	auto stereo = c.getComplexType(NamespacedIdentifier("StereoSample"));
	sample->addBaseClass(dynamic_cast<StructType*>(stereo.get()));
	sample->addMember("sampleRate", TypeInfo(ID::Double));
	sample->finaliseExternalDefinition();
	jassert(sample->getRequiredByteSize() == sizeof(Player::CurrentSample));
	jassert(sample->getMemberOffset("sampleRate") == sizeof(snex::StereoSample));
	c.registerExternalComplexType(sample);

	registerWrapper<Mode::Inplace>(c, numChannels, "fft", "FFTState");
	registerWrapper<Mode::Analysis>(c, numChannels, "fft_analyser", "FFTAnalyserState");
	registerWrapper<Mode::Synthesis>(c, numChannels, "fft_synthesiser", "FFTSynthesiserState");
	registerWrapper<Mode::ExternalData>(c, numChannels, "fft_player", "FFTPlayerState");
}
}}}
