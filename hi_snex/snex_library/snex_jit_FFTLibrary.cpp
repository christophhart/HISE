namespace snex { namespace jit { namespace fft_binding
{
using namespace juce;
using namespace Types;

/** Inline native storage for wrap::fft<T>. The specialised SNEX child lives alongside it. */
struct State final : scriptnode::wrap::fft_detail::Processor
{
	State() : Processor(ProcessingMode::Inplace) {}

	// Child callbacks are emitted by the wrapper inliners, not dispatched through a native T.
	void prepareChild(PrepareSpecs) override {}
	void resetChild() override {}
};

// Order matches wrap::fft<T>::Parameters. Child parameters follow these four controls.
static const char* const setters[] = { "setFFTSize", "setWindowType", "setOverlap", "setDataFormat" };
static constexpr int childOffset = (int)std::size(setters);

static ComplexType::Ptr registerState(Compiler& c)
{
	static_assert(alignof(State) <= 16, "FFT engine exceeds opaque SNEX storage alignment");
	auto st = new StructType(NamespacedIdentifier("FFTState"));
	auto method = [st](Identifier name, ID result, void* ptr, bool setter = false)
	{
		FunctionData f;
		f.id = st->id.getChildId(name);
		f.returnType = result;
		if (setter)
			f.addArgs("value", TypeInfo(ID::Double));
		else if (result != ID::Void)
			f.setConst(true);
		f.function = ptr;
		st->addExternalMemberFunction(f);
	};
	method(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Constructor), ID::Void,
	       (void*)+[](void* p) { new (p) State(); });
	method(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Destructor), ID::Void,
	       (void*)+[](void* p) { static_cast<State*>(p)->~State(); });
	method(setters[0], ID::Void, (void*)+[](State* s, double v) { s->setFFTSize(v); }, true);
	method(setters[1], ID::Void, (void*)+[](State* s, double v) { s->setWindowType(v); }, true);
	method(setters[2], ID::Void, (void*)+[](State* s, double v) { s->setOverlap(v); }, true);
	method(setters[3], ID::Void, (void*)+[](State* s, double v) { s->setDataFormat(v); }, true);
	method("getFFTSize", ID::Integer, (void*)+[](State* s) { return s->getFFTSize(); });
	method("getHopSize", ID::Integer, (void*)+[](State* s) { return s->getHopSize(); });
	method("getLatency", ID::Integer, (void*)+[](State* s) { return s->getLatency(); });
	st->setInternalProperty("UseMirLabels", true);
	st->setSizeFromObjectSize(sizeof(State));
	return c.registerExternalComplexType(st);
}

template <ID ValueType> static FunctionData parameterFunction(StructType* st)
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
		if (index < childOffset)
			code << "this->" << setters[index];
		else
			code << "this->obj.setParameter<" << String(index - childOffset) << ">";
		code << (ValueType == ID::Integer ? "((double)value);" : "(value);");
		return SyntaxTreeInlineParser(b, { "value" }, code).flush();
	});
	return f;
}

static void registerEnums(NamespaceHandler& nh, const NamespacedIdentifier& wrapper)
{
	using P = scriptnode::wrap::fft_detail::ParameterLayout<State::ProcessingMode::Inplace>::Parameters;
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
	addEnum("FFTSize", { { "S32", (int)Size::S32 }, { "S64", (int)Size::S64 }, { "S128", (int)Size::S128 },
	                     { "S256", (int)Size::S256 }, { "S512", (int)Size::S512 }, { "S1024", (int)Size::S1024 },
	                     { "S2048", (int)Size::S2048 }, { "S4096", (int)Size::S4096 },
	                     { "S8192", (int)Size::S8192 }, { "S16384", (int)Size::S16384 } });
}

static void registerFFT(Compiler& c)
{
	auto state = registerState(c);
	TemplateClassBuilder fft(c, WrapBuilder::getWrapId("fft"));
	fft.addTypeTemplateParameter("ObjectClass");
	fft.setInitialiseStructFunction([state](const TemplateObject::ConstructData& cd, StructType* st)
	{
		st->addMember("obj", cd.tp[0].type);
		st->addMember("engine", TypeInfo(state));
		st->setInternalProperty(WrapIds::ObjectIndex, 0);
		st->setInternalProperty(WrapIds::IsNode, true);
		st->setInternalProperty(WrapIds::IsObjectWrapper, true);
		st->setInternalProperty(WrapIds::GetSelfAsObject, true);
	});
	fft.addFunction(WrapBuilder::createGetObjectFunction);
	fft.addFunction(WrapBuilder::createGetWrappedObjectFunction);
	fft.addFunction(parameterFunction<ID::Double>);
	fft.addFunction(parameterFunction<ID::Integer>);
	auto addControl = [&fft](const char* name, bool setter)
	{
		fft.addFunction([name, setter](StructType* st)
		{
			FunctionData f;
			f.id = st->id.getChildId(name);
			f.returnType = setter ? ID::Void : ID::Integer;
			if (setter)
				f.addArgs("value", TypeInfo(ID::Double));
			else
				f.setConst(true);
			f.inliner = Inliner::createHighLevelInliner(f.id, [name, setter, st](InlineData* b)
			{
				cppgen::Base code;
				if (setter)
					code << "this->engine." << name << "(value);";
				else
					code << "return this->engine." << name << "();";
				SyntaxTreeInlineParser parser(b, setter ? StringArray { "value" } : StringArray {}, code);
				auto d = b->toSyntaxTreeData();
				parser.addExternalExpression("engine", new Operations::MemoryReference(d->location,
					d->object->clone(d->location), TypeInfo(st->getMemberComplexType("engine"), false, true),
					(int)st->getMemberOffset("engine")));
				return parser.flush();
			});
			return f;
		});
	};
	for (auto name : setters)
		addControl(name, true);
	for (auto name : { "getFFTSize", "getHopSize", "getLatency" })
		addControl(name, false);
	fft.flush();
	registerEnums(c.getNamespaceHandler(), WrapBuilder::getWrapId("fft"));
}
}}}
