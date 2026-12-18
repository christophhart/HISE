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
namespace Types {
using namespace juce;
USE_ASMJIT_NAMESPACE;



struct PolyDataBuilder : public TemplateClassBuilder
{
	static bool isPolyphonyEnabled(StructType* st)
	{
		auto numVoices = st->getTemplateInstanceParameters()[1].constant;
		auto enabled = st->getCompiler()->getGlobalScope().getPolyHandler()->isEnabled();

		return numVoices > 1 && enabled;
	}

	PolyDataBuilder(Compiler& c) :
		TemplateClassBuilder(c, NamespacedIdentifier("PolyData"))
	{
		addTypeTemplateParameter("ElementType");
		addIntTemplateParameter("NumVoices");
		SET_SNEX_DOCS(this, PolyData);

		setInitialiseStructFunction(Functions::init);
		addFunction(Functions::prepareFunction);
		addFunction(Functions::beginFunction);
		addFunction(Functions::sizeFunction);
		addFunction(Functions::getFunction);
		addFunction(Functions::getVoiceIndexForData);
	}

private:

	

	struct Functions
	{
		static void init(const TemplateObject::ConstructData& cd, StructType* st)
		{
			auto dataType = cd.handler->registerComplexTypeOrReturnExisting(new SpanType(cd.tp[0].type, cd.tp[1].constant));

			st->addMember("voiceIndex", TypeInfo(Types::ID::Pointer, true));
			st->addMember("lastVoiceIndex", TypeInfo(Types::ID::Integer));
			st->addMember("unused", TypeInfo(Types::ID::Integer));
			st->addMember("data", TypeInfo(dataType));

			for (int i = 0; i < st->getNumMembers(); ++i)
				st->setVisibility(st->getMemberName(i), NamespaceHandler::Visibility::Private);

			st->setDefaultValue("voiceIndex", InitialiserList::makeSingleList(VariableStorage(nullptr, 0)));
			st->setDefaultValue("lastVoiceIndex", InitialiserList::makeSingleList(VariableStorage(-1)));
			st->setDefaultValue("unused", InitialiserList::makeSingleList(VariableStorage(0)));
		};

		

#if SNEX_ASMJIT_BACKEND
		static Result prepareInliner(InlineData* b)
		{
			auto d = b->toAsmInlineData();
			auto& cc = d->gen.cc;

			auto prepareType = d->args[0]->getTypeInfo().getTypedComplexType<StructType>();
			auto polyDataType = d->object->getTypeInfo().getTypedComplexType<StructType>();

			auto sourceOffset = prepareType->getMemberOffset("voiceIndex");
			auto targetOffset = polyDataType->getMemberOffset("voiceIndex");

			jassertEqual(targetOffset, 0);
			
			auto r = cc.newGpq();

			d->object->loadMemoryIntoRegister(cc);

			cc.mov(r, x86::ptr(PTR_REG_R(d->args[0])).cloneAdjustedAndResized(sourceOffset, 8));
			cc.mov(x86::ptr(PTR_REG_R(d->object)), r);

			return Result::ok();
		}

		

		static Result getVoiceIndexForDataInliner(InlineData* b)
		{
			auto d = b->toAsmInlineData();
			
			auto& cc = d->gen.cc;

			d->target->createRegister(d->gen.cc);
			d->object->loadMemoryIntoRegister(d->gen.cc);

			auto polyDataType = d->object->getTypeInfo().getTypedComplexType<StructType>();
			auto dataOffset = polyDataType->getMemberOffset("data");

			auto targetMem = x86::ptr(PTR_REG_R(d->object)).cloneAdjustedAndResized(dataOffset, 8);

			AsmCodeGenerator::TemporaryRegister voiceReg(d->gen, d->object->getScope(), Types::ID::Integer);

			cc.lea(INT_REG_W(voiceReg.tempReg), targetMem);
			cc.lea(PTR_REG_W(d->target), d->args[0]->getMemoryLocationForReference());
			cc.sub(PTR_REG_W(d->target), INT_REG_R(voiceReg.tempReg));
			cc.shr(PTR_REG_W(d->target), 3);

			return Result::ok();
		}

		static Result getInliner(InlineData* b)
		{
			auto d = b->toAsmInlineData();

			auto polyDataType = d->object->getTypeInfo().getTypedComplexType<StructType>();

			auto dataOffset = polyDataType->getMemberOffset("data");
			auto dataType = polyDataType->getTemplateInstanceParameters()[0].type.withModifiers(false, true);
			auto elementSize = dataType.getRequiredByteSizeNonZero();

			if (isPolyphonyEnabled(polyDataType))
			{
				auto& cc = d->gen.cc;
				d->target->createRegister(cc);
				AsmCodeGenerator::TemporaryRegister voiceReg(d->gen, d->object->getScope(), Types::ID::Integer);
				TypeInfo ptrType(Types::ID::Pointer, true);

				d->object->loadMemoryIntoRegister(cc);

				auto& tPtr = PTR_REG_W(d->target);
				auto& vPtr = INT_REG_W(voiceReg.tempReg);
				auto& oPtr = PTR_REG_R(d->object);
				
				cc.mov(tPtr, x86::ptr(oPtr));

				asmGetVoiceIndex(d->gen, d->target, voiceReg.tempReg);

				// If voice index is -1, make it zero...
				auto tmp = cc.newGpd();
				cc.mov(tmp, vPtr);
				cc.xor_(vPtr, vPtr);
				cc.test(tmp, tmp);
				cc.cmovns(vPtr, tmp);

				cc.mov(tPtr, oPtr);
				cc.imul(vPtr, elementSize);
				cc.add(tPtr, (int)dataOffset);
				cc.add(tPtr, vPtr.r64());
				
				return Result::ok();
			}
			else
			{
				d->target->createRegister(d->gen.cc);
				d->object->loadMemoryIntoRegister(d->gen.cc);

				auto targetMem = x86::ptr(PTR_REG_R(d->object)).cloneAdjustedAndResized(dataOffset, 8);
				d->gen.cc.lea(PTR_REG_W(d->target), targetMem);
				return Result::ok();
			}
		}


		static void asmGetVoiceIndex(AsmCodeGenerator& gen, AssemblyRegister::Ptr objReg, AssemblyRegister::Ptr retReg)
		{
			auto& cc = gen.cc;

			retReg->createRegister(cc);
			objReg->loadMemoryIntoRegister(cc);

			auto& o = PTR_REG_R(objReg);
			auto& r = INT_REG_W(retReg);

			auto threadIsZero = cc.newLabel();
			auto branchEnd = cc.newLabel();

			cc.xor_(r, r);
			cc.cmp(o, 0);

			auto tmp = cc.newGpd();
			cc.mov(tmp, -1);
			cc.cmove(r, tmp);

			cc.jz(branchEnd);
			cc.cmp(x86::ptr(o).cloneResized(8), 0);
			cc.jz(threadIsZero);

			FunctionData f;
			f.returnType = Types::ID::Integer;
			f.function = (void*)PolyHandler::getVoiceIndexStatic;
			f.setConst(true);
			AssemblyRegister::List l;
			auto ok = gen.emitFunctionCall(retReg, f, objReg, l);

			cc.imul(r, x86::ptr(o).cloneAdjustedAndResized(12, 4));
			cc.jmp(branchEnd);
			cc.bind(threadIsZero);
			cc.mov(r, x86::ptr(o).cloneAdjustedAndResized(8, 4));
			cc.imul(r, x86::ptr(o).cloneAdjustedAndResized(12, 4));
			cc.bind(branchEnd);

		}
#else

		static Result prepareInliner(InlineData* b) { jassertfalse; return Result::ok(); };
		static Result getVoiceIndexForDataInliner(InlineData* b) { jassertfalse; return Result::ok(); };
		static Result getInliner(InlineData* b) { jassertfalse; return Result::ok(); };
		static Result asmGetVoiceIndex(InlineData* b) { jassertfalse; return Result::ok(); };

#endif

		static FunctionData prepareFunction(StructType* st)
		{
			auto f = ScriptnodeCallbacks::getPrototype(st->getCompiler(), ScriptnodeCallbacks::PrepareFunction, 2);

			f.id = st->id.getChildId(f.id.getIdentifier());

			f.inliner = Inliner::createAsmInliner({}, prepareInliner);

			return f;
		}

		static FunctionData getVoiceIndexForData(StructType* st)
		{
			FunctionData f;

			f.id = st->id.getChildId("getVoiceIndexForData");
			f.returnType = Types::ID::Integer;
			f.setConst(true);
			
			auto argType = st->getTemplateInstanceParameters()[0].type.withModifiers(true, true, false);

			f.addArgs("data", argType);

			f.inliner = Inliner::createAsmInliner({}, getVoiceIndexForDataInliner);

			return f;
		}

		static FunctionData beginFunction(StructType* st)
		{
			FunctionData f;

			f.id = st->id.getChildId(FunctionClass::getSpecialSymbol({}, FunctionClass::BeginIterator));
			st->setMethodVisibility(f.id.getIdentifier(), NamespaceHandler::Visibility::Private);
			f.returnType = st->getTemplateInstanceParameters()[0].type.withModifiers(false, true, false);
			f.inliner = Inliner::createAsmInliner({}, getInliner);

			return f;
		}

		static FunctionData getFunction(StructType* st)
		{
			FunctionData f;
			f.id = st->id.getChildId("get");
			f.returnType = st->getTemplateInstanceParameters()[0].type.withModifiers(false, true);
			f.inliner = Inliner::createAsmInliner({}, getInliner);
			return f;
		}


		static FunctionData sizeFunction(StructType* st)
		{
			FunctionData f;

			f.id = st->id.getChildId(FunctionClass::getSpecialSymbol({}, FunctionClass::SizeFunction));
			f.returnType = TypeInfo(Types::ID::Integer);

			f.inliner = Inliner::createAsmInliner({}, [](InlineData* b)
			{
#if SNEX_ASMJIT_BACKEND
				auto d = b->toAsmInlineData();

				auto polyDataType = d->object->getTypeInfo().getTypedComplexType<StructType>();

				if (!isPolyphonyEnabled(polyDataType))
					d->target->setImmediateValue(1);
				else
				{
					auto& cc = d->gen.cc;

					AsmCodeGenerator::TemporaryRegister polyPtrReg(d->gen, d->object->getScope(), TypeInfo(Types::ID::Pointer, true));

					d->object->loadMemoryIntoRegister(cc);
					cc.mov(polyPtrReg.get(), x86::ptr(PTR_REG_R(d->object)));

					asmGetVoiceIndex(d->gen, polyPtrReg.tempReg, d->target);

					// if the voice index is -1, make it numVoices
					// otherwise make it 1
					auto& tPtr = INT_REG_W(d->target);
					auto tmp = cc.newGpd();
					
					cc.cmp(tPtr, -1);
					cc.mov(tmp, 18);
					cc.mov(tPtr, 1);
					cc.cmove(tPtr, tmp);
				}
#endif
				return Result::ok();
			});


			return f;
		}
	};
};


#define REGISTER_CPP_CLASS(compiler, className) c.registerExternalComplexType(className::createComplexType(c, #className));

#define REGISTER_ORIGINAL_CPP_CLASS(compiler, className, originalClass) c.registerExternalComplexType(className::createComplexType(c, #originalClass));


template <typename T>
jit::ComplexType::Ptr RampWrapper<T>::createComplexType(Compiler& c, const Identifier& id)
{
	Type s;

	auto obj = new StructType(NamespacedIdentifier(id));

	ADD_SNEX_PRIVATE_MEMBER(obj, s, value);
	ADD_SNEX_PRIVATE_MEMBER(obj, s, targetValue);
	ADD_SNEX_PRIVATE_MEMBER(obj, s, delta);
	ADD_SNEX_PRIVATE_MEMBER(obj, s, stepDivider);
	ADD_SNEX_PRIVATE_MEMBER(obj, s, numSteps);
	ADD_SNEX_PRIVATE_MEMBER(obj, s, stepsToDo);

	obj->addExternalMemberFunction("reset", Wrapper::reset);
	obj->addExternalMemberFunction("set", Wrapper::set);
	obj->addExternalMemberFunction("advance", Wrapper::advance);
	obj->addExternalMemberFunction("get", Wrapper::get);
	obj->addExternalMemberFunction("prepare", Wrapper::prepare);
	obj->addExternalMemberFunction("isActive", Wrapper::isActive);

	if constexpr (std::is_same_v<T, float>)
		SET_SNEX_DOCS(obj, sfloat);
	else
		SET_SNEX_DOCS(obj, sdouble);

	FunctionClass::Ptr fc = obj->getFunctionClass();

	obj->injectInliner("advance", Inliner::HighLevel, [](InlineData* b)
	{
		using namespace cppgen;

		Base c(Base::OutputType::AddTabs);

		cppgen::StatementBlock b1(c);
		c << "if (this->stepsToDo <= 0)";
		c << "	  return this->value;";
		c << "else";
		{
			cppgen::StatementBlock b(c);
			c << "auto v = this->value;";
			c << "this->value += this->delta;";
			c << "this->stepsToDo -= 1;";
			c << "return v;";
		}

		return SyntaxTreeInlineParser(b, {}, c).flush();
	});

	obj->injectInliner("reset", Inliner::HighLevel, [](InlineData* b)
	{
		using namespace cppgen;

		Base c(Base::OutputType::StatementListWithoutSemicolon);

		c << "stepsToDo = 0";
		c << "value = targetValue";

		auto t = Types::Helpers::getTypeName(Types::Helpers::getTypeFromTypeId<T>());
		String l; l << "delta = (" << t << ")0"; c << l;

		return SyntaxTreeInlineParser(b, {}, c).flush();
	});

	obj->injectInliner("set", Inliner::HighLevel, [](InlineData* b)
	{
		using namespace cppgen;

		Base c(Base::OutputType::AddTabs);

		c << "if (this->numSteps == 0)";
		{
			cppgen::StatementBlock sb(c);
			c << "this->targetValue = newTargetValue;";
			c << "this->reset();";
		}
		c << "else";
		{
			cppgen::StatementBlock sb(c);
			c << "auto d = newTargetValue - this->value;";
			c << "this->delta = d * this->stepDivider;";
			c << "this->targetValue = newTargetValue;";
			c << "this->stepsToDo = this->numSteps;";
		}

		return SyntaxTreeInlineParser(b, {"newTargetValue"}, c).flush();
	});

#if SNEX_ASMJIT_BACKEND
	ADD_INLINER(get,
	{
		SETUP_INLINER(T);
		d->target->createRegister(cc);
		auto ret = FP_REG_W(d->target);

		cc.setInlineComment("inline get()");
		IF_(float) cc.movss(ret, MEMBER_PTR(value));
		IF_(double) cc.movsd(ret, MEMBER_PTR(value));

		return Result::ok();
	});
#endif


	return obj->finaliseAndReturn();
}


snex::jit::ComplexType::Ptr EventWrapper::createComplexType(Compiler& c, const Identifier& id)
{
	auto obj = new StructType(NamespacedIdentifier(id));

	HiseEvent e;
	int* ptr = reinterpret_cast<int*>(&e);

	obj->addExternalMember("dword1", e, ptr[0], NamespaceHandler::Visibility::Private);
	obj->addExternalMember("dword2", e, ptr[1], NamespaceHandler::Visibility::Private);
	obj->addExternalMember("dword3", e, ptr[2], NamespaceHandler::Visibility::Private);
	obj->addExternalMember("dword4", e, ptr[3], NamespaceHandler::Visibility::Private);

	obj->addExternalMemberFunction("getNoteNumber", Wrapper::getNoteNumber);
	obj->addExternalMemberFunction("getVelocity", Wrapper::getVelocity);
	obj->addExternalMemberFunction("getChannel", Wrapper::getChannel);
	obj->addExternalMemberFunction("setChannel", Wrapper::setChannel);
	obj->addExternalMemberFunction("setVelocity", Wrapper::setVelocity);
	obj->addExternalMemberFunction("setNoteNumber", Wrapper::setNoteNumber);
	obj->addExternalMemberFunction("getTimeStamp", Wrapper::getTimeStamp);
	obj->addExternalMemberFunction("isNoteOn", Wrapper::isNoteOn);
	obj->addExternalMemberFunction("getFrequency", Wrapper::getFrequency);
	obj->addExternalMemberFunction("isEmpty", Wrapper::isEmpty);
	obj->addExternalMemberFunction("getEventId", Wrapper::getEventId);
	obj->addExternalMemberFunction("clear", Wrapper::clear);
	SET_SNEX_DOCS(obj, HiseEvent);

	obj->setCustomDumpFunction([](void* ptr) -> var
	{
		auto e = static_cast<HiseEvent*>(ptr);
		return e->toDebugString();
	});

	

	FunctionClass::Ptr fc = obj->getFunctionClass();

	return obj->finaliseAndReturn();
}


snex::jit::ComplexType::Ptr ModValueJit::createComplexType(Compiler& c, const Identifier& id)
{
	ModValue d;

	auto st = CREATE_SNEX_STRUCT(ModValue);

	ADD_SNEX_STRUCT_MEMBER(st, d, changed);
	ADD_SNEX_STRUCT_MEMBER(st, d, modValue);
	st->addExternalMemberFunction("getChangedValue", Wrapper::getChangedValue);
	st->addExternalMemberFunction("getModValue", Wrapper::getModValue);
	st->addExternalMemberFunction("setModValue", Wrapper::setModValue);
	st->addExternalMemberFunction("setModValueIfChanged", Wrapper::setModValueIfChanged);
	SET_SNEX_DOCS(st, ModValue);

	return st->finaliseAndReturn();
}


snex::jit::ComplexType::Ptr DataReadLockJIT::createComplexType(Compiler& c, const Identifier& id)
{
	DataReadLockJIT l;

	auto st = CREATE_SNEX_STRUCT(DataReadLock);

	ADD_SNEX_STRUCT_MEMBER(st, l, complexDataPtr);
	ADD_SNEX_STRUCT_MEMBER(st, l, holdsLock);

	st->setVisibility("complexDataPtr", NamespaceHandler::Visibility::Private);
	st->setVisibility("holdsLock", NamespaceHandler::Visibility::Private);

	ComplexType::Ptr ed = c.getComplexType(NamespacedIdentifier("ExternalData"));

	FunctionData cf;
	cf.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Constructor));
	cf.addArgs("data", TypeInfo(ed, false, true));
	cf.addArgs("waitForLock", Types::ID::Integer);
	cf.setDefaultParameter("waitForLock", VariableStorage(0));
	cf.returnType = Types::ID::Void;
	cf.function = (void*)Wrappers::constructor;
	st->addExternalMemberFunction(cf);

	FunctionData df;
	df.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Destructor));
	df.returnType = Types::ID::Void;
	df.function = (void*)Wrappers::destructor;
	st->addExternalMemberFunction(df);

	FunctionData lf;
	lf.id = st->id.getChildId("isLocked");
	lf.returnType = Types::ID::Integer;
	lf.function = (void*)Wrappers::isLocked;
	lf.setConst(true);
	lf.inliner = Inliner::createHighLevelInliner(lf.id, [](InlineData* b)
	{
		cppgen::Base c;
		c << "return this->holdsLock;";
		return SyntaxTreeInlineParser(b, {}, c).flush();
	});

	st->addExternalMemberFunction(lf);
	SET_SNEX_DOCS(st, DataReadLock);

	return st->finaliseAndReturn();
}

snex::jit::ComplexType::Ptr OscProcessDataJit::createComplexType(Compiler& c, const Identifier& id)
{
	OscProcessData d;

	auto st = CREATE_SNEX_STRUCT(OscProcessData);
	auto blockType = c.getNamespaceHandler().getAliasType(NamespacedIdentifier("block")).getComplexType();

	st->addExternalComplexMember("data", blockType, d, d.data);
	st->setVisibility("data", NamespaceHandler::Visibility::Public);

	ADD_SNEX_STRUCT_MEMBER(st, d, uptime);
	ADD_SNEX_STRUCT_MEMBER(st, d, delta);
	SET_SNEX_DOCS(st, OscProcessData);

	return st->finaliseAndReturn();
}

struct ExternalDataTemplateBuilder: public TemplateClassBuilder
{
	ComplexType::Ptr getExternalDataType()
	{
		auto t = c.getComplexType(NamespacedIdentifier("ExternalData"));
		jassert(t != nullptr);
		return t;
	}

	static Result createEmbeddedSetExternalData(InlineData* b)
	{
#if 0
		auto d = b->toAsmInlineData();

		auto st = d->args[0]->getTypeInfo().getTypedComplexType<StructType>();

		auto comp = st->getCompiler();

		jassert(comp != nullptr);

		auto ed = comp->getComplexType(NamespacedIdentifier("ExternalData"));
		
		FunctionClass::Ptr fc = st->getFunctionClass();
		auto f = fc->getNonOverloadedFunction(fc->getClassName().getChildId("setExternalData"));

		jassert(f.function != nullptr);

		

		AsmCodeGenerator::TemporaryRegister edReg(d->gen, d->object->getScope(), TypeInfo(ed, true, true));
		AsmCodeGenerator::TemporaryRegister indexReg(d->gen, d->object->getScope(), Types::ID::Integer);

		auto& cc = d->gen.cc;

		auto mem = cc.newStack(ed->getRequiredByteSize(), ed->getRequiredAlignment());
		edReg.tempReg->setCustomMemoryLocation(mem, true);

		/*
		DataType dataType; 4
		int numSamples;    4
		int numChannels;   4
		void* data;        8
		void* obj;         8
		UpdateFunction f;  8
		*/

		d->gen.emitStackInitialisation(edReg.tempReg, ed, nullptr, ed->makeDefaultInitialiserList());

		auto objType = d->object->getTypeInfo().getTypedComplexType<StructType>();

		int size = -1;

		if (auto dataType = objType->getMemberTypeInfo("embeddedData").getTypedComplexType<StructType>()->getMemberTypeInfo("data").getTypedIfComplexType<SpanType>())
		{
			size = dataType->getNumElements();
		}
		else
		{
			return Result::fail("expected span type");
		}

		cc.mov(mem.cloneAdjustedAndResized(0, 4), (int)ExternalData::DataType::ConstantLookUp);
		cc.mov(mem.cloneAdjustedAndResized(4, 4), (int)size);
		cc.mov(mem.cloneAdjustedAndResized(8, 4), 1);
		cc.mov(mem.cloneAdjustedAndResized(12, 4), 0);

		d->object->loadMemoryIntoRegister(cc);

		cc.mov(mem.cloneAdjustedAndResized(16, 8), PTR_REG_R(d->object));

		indexReg.tempReg->setImmediateValue(0);

		AssemblyRegister::List innerArgs;
		innerArgs.add(edReg.tempReg);
		innerArgs.add(indexReg.tempReg);

		d->gen.emitFunctionCall(d->target, f, d->args[0], innerArgs);

		return Result::ok();

#else
		cppgen::Base c;

		c << "ExternalData d(this->embeddedData);";
		c << "n.setExternalData(d, 0);";

		return SyntaxTreeInlineParser(b, { "n", "b", "index" }, c).flush();
#endif
	}

	static Result createExternalSetExternalData(InlineData* b)
	{
		cppgen::Base c;

		auto d = b->toSyntaxTreeData()->object->getTypeInfo().getTypedComplexType<StructType>()->getTemplateInstanceParameters()[0].constant;

		String cond;

		cond << "if (index == " << String(d) << ")";

		c << cond;
		c << "    n.setExternalData(b, 0);";

		return SyntaxTreeInlineParser(b, { "n", "b", "index" }, c).flush();
	}

	ExternalDataTemplateBuilder(Compiler& c, bool isEmbedded, ExternalData::DataType d) :
		TemplateClassBuilder(c, getId(isEmbedded, d))
	{
		setDescription(isEmbedded ? "Supplies a resource from the embedded data class."
		                          : "Routes a host resource by its zero-based slot index.");
		if (isEmbedded)
			addTypeTemplateParameter("DataClass");
		else
			addIntTemplateParameter("Index");

		setInitialiseStructFunction([d, isEmbedded](const TemplateObject::ConstructData& data, StructType* st)
		{
			ExternalData::forEachType([st, d](ExternalData::DataType t)
			{
				auto id = ExternalData::getNumIdentifier(t);
				st->setInternalProperty(id, d == t ? 1 : 0);
			});

			if (isEmbedded)
			{
				auto t = Helpers::getSubTypeFromTemplate(st, 0);

				st->addMember("embeddedData", TypeInfo(Helpers::getSubTypeFromTemplate(st, 0), false, false),
					"Data stored directly in this instance rather than supplied by the host.");
				st->setDefaultValue("embeddedData", t->makeDefaultInitialiserList());
			}
		});

		auto ed = getExternalDataType();

		addFunction([](StructType* st)
		{
			FunctionData cf;
			cf.id = st->id.getChildId(st->getConstructorId());
			cf.addArgs("obj", TypeInfo(Types::ID::Dynamic, false, true));
			cf.returnType = Types::ID::Void;

			cf.inliner = Inliner::createAsmInliner({}, [](InlineData* b)
			{
				return Result::ok();
			});

			return cf;
		});

		addFunction([ed, isEmbedded](StructType* st)
		{
			FunctionData f;
			f.id = st->id.getChildId("setExternalData");

			f.addArgs("obj", TypeInfo(Types::ID::Dynamic, true, true));
			f.addArgs("data", TypeInfo(ed, true, true));
			f.addArgs("index", Types::ID::Integer);
			f.returnType = Types::ID::Void;

			f.document("Routes a resource to a node using this data policy.",
				{ { "obj", "Target node" }, { "data", "External data descriptor" }, { "index", "Resource slot" } });
			if (isEmbedded)
				f.inliner = Inliner::createHighLevelInliner({}, createEmbeddedSetExternalData);
			else
				f.inliner = Inliner::createHighLevelInliner({}, createExternalSetExternalData);

			return f;
		});
	}

	static NamespacedIdentifier getId(bool isEmbedded, ExternalData::DataType d)
	{
		NamespacedIdentifier s("data");
		if (isEmbedded)
			s = s.getChildId("embedded");
		else
			s = s.getChildId("external");

		s = s.getChildId(ExternalData::getDataTypeName(d).toLowerCase());

		return s;
	}
};

Result DataLibraryBuilder::registerTypes()
{
	auto fid = NamespacedIdentifier(getFactoryId());

	auto st = new StructType(fid.getChildId("base"));

	c.registerExternalComplexType(st);

	auto st2 = new StructType(fid.getChildId("filter_node_base"));
	
	c.registerExternalComplexType(st2);

	return Result::ok();
}

void InbuiltTypeLibraryBuilder::createExternalDataTemplates()
{
	ExternalData::forEachType([this](ExternalData::DataType t)
	{
		ExternalDataTemplateBuilder embed(c, true, t);
		ExternalDataTemplateBuilder ext(c, false, t);
		embed.flush();
		ext.flush();
	});
}

static void createProcessDataMembers(NamespaceHandler* handler, StructType* pType, int numChannels, bool hasFixChannels)
{
	auto blockType = TypeInfo(handler->getAliasType(NamespacedIdentifier("block")));

	auto pId = pType->id;

	pType->addMember("data", TypeInfo(Types::ID::Pointer, true));
	pType->addMember("events", TypeInfo(Types::ID::Pointer, true));
	pType->addMember("numSamples", TypeInfo(Types::ID::Integer));
	pType->addMember("numEvents", TypeInfo(Types::ID::Integer));
	pType->addMember("numChannels", TypeInfo(Types::ID::Integer));
	pType->addMember("shouldReset", TypeInfo(Types::ID::Integer));
	pType->setVisibility("data", NamespaceHandler::Visibility::Private);

	pType->setDefaultValue("data", InitialiserList::makeSingleList(0));
	pType->setDefaultValue("events", InitialiserList::makeSingleList(0));
	pType->setDefaultValue("numSamples", InitialiserList::makeSingleList(0));
	pType->setDefaultValue("numEvents", InitialiserList::makeSingleList(0));
	pType->setDefaultValue("numChannels", InitialiserList::makeSingleList(numChannels));
	pType->setDefaultValue("shouldReset", InitialiserList::makeSingleList(0));

	pType->setCustomDumpFunction([](void* obj) -> var
	{
		DynamicObject::Ptr data = new DynamicObject();

		String s;

		auto d = static_cast<ProcessDataDyn*>(obj);

		data->setProperty("numSamples", d->getNumSamples());
		data->setProperty("numChannels", d->getNumChannels());

		Array<var> eventList;
		for (auto ev : d->toEventData())
			eventList.add(ev.toDebugString());

		data->setProperty("events", eventList);

		Array<var> buffers;

		for (int i = 0; i < d->getNumChannels(); i++)
		{
			auto b = new VariantBuffer(d->getNumSamples());
			auto chPtr = d->getRawChannelPointers()[i];
			b->buffer.copyFrom(0, 0, chPtr, d->getNumSamples());
			buffers.add(b);
		}

		data->setProperty("channels", buffers);

		return var(data.get());
	});

	{
		FunctionData subscript;
		subscript.id = pId.getChildId(FunctionClass::getSpecialSymbol(pId, jit::FunctionClass::Subscript));
		subscript.returnType = blockType;
		subscript.addArgs("obj", TypeInfo(Types::ID::Pointer, true, true));
		subscript.addArgs("index", TypeInfo(Types::ID::Integer));

		pType->addJitCompiledMemberFunction(subscript);
	}

	auto channelPtrType = new StructType(NamespacedIdentifier("ChannelPtr"));
	channelPtrType->apiDescription = "Channel handle produced by iterating over a processing block.";
	channelPtrType->addMember("ptr", TypeInfo(Types::ID::Pointer, true, false),
		"Borrowed channel pointer valid for the current block.");
	channelPtrType->finaliseAlignment();

	ComplexType::Ptr owned = channelPtrType;


	TypeInfo channelType(handler->registerComplexTypeOrReturnExisting(channelPtrType));

	{
		FunctionData beginF, sizeFunction;
		beginF.id = pId.getChildId(FunctionClass::getSpecialSymbol({}, jit::FunctionClass::BeginIterator));
		beginF.returnType = channelType;
		sizeFunction.id = pId.getChildId(FunctionClass::getSpecialSymbol({}, jit::FunctionClass::SizeFunction));
		sizeFunction.returnType = TypeInfo(Types::ID::Integer);

		pType->addJitCompiledMemberFunction(beginF);
		pType->addJitCompiledMemberFunction(sizeFunction);
	}

	{
		FunctionData tcd;
		tcd.id = pId.getChildId("toChannelData");
		tcd.returnType = blockType;
		tcd.addArgs("channelPtr", channelType);

		pType->addJitCompiledMemberFunction(tcd);
	}

	{
		FunctionData ted;
		ted.id = pId.getChildId("toEventData");

		auto eventType = handler->getComplexType(NamespacedIdentifier("HiseEvent"));
		auto eventBufferType = new DynType(TypeInfo(eventType));
		ted.returnType = TypeInfo(handler->registerComplexTypeOrReturnExisting(eventBufferType));
		pType->addJitCompiledMemberFunction(ted);
	}

	if(hasFixChannels)
	{
		FunctionData tfd;
		tfd.id = pId.getChildId("toFrameData");

		TemplateParameter::List fixChannelList;
		fixChannelList.add(TemplateParameter(TemplateParameter(numChannels)));

		auto result = Result::ok();

		auto frameProcessor = handler->createTemplateInstantiation({ NamespacedIdentifier("FrameProcessor"), {} }, fixChannelList, result);
		jassert(result.wasOk());

		tfd.returnType = TypeInfo(frameProcessor);

		pType->addJitCompiledMemberFunction(tfd);
	}

	{
		FunctionData numChannelF;
		numChannelF.id = pType->id.getChildId("getNumChannels");
		numChannelF.returnType = TypeInfo(Types::ID::Integer);

		if (hasFixChannels)
		{
			numChannelF.inliner = Inliner::createHighLevelInliner(numChannelF.id, [numChannels](InlineData* b)
			{
				auto d = b->toSyntaxTreeData();

				d->target = new Operations::Immediate(d->location, numChannels);

				return Result::ok();
			});
		}

		pType->addJitCompiledMemberFunction(numChannelF);

		if (!hasFixChannels)
			pType->injectMemberFunctionPointer(numChannelF, (void*)NativeProcessDataWrappers::getDynamicNumChannels);
	}

	{
		FunctionData numSamplesF;
		numSamplesF.id = pType->id.getChildId("getNumSamples");
		numSamplesF.returnType = TypeInfo(Types::ID::Integer);


		WeakReference<StructType> safeType(pType);
		numSamplesF.inliner = Inliner::createHighLevelInliner(numSamplesF.id, [safeType](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();
			d->target = new Operations::MemoryReference(d->location, d->object,
				TypeInfo(Types::ID::Integer), (int)safeType->getMemberOffset("numSamples"));
			return Result::ok();
		});

		pType->addJitCompiledMemberFunction(numSamplesF);
	}

	auto asId = pType->getTemplateInstanceId();
	asId.id = asId.id.getChildId("as");
	TemplateObject asTemplate(asId);
	asTemplate.argList.add(TemplateParameter(asId.id.getChildId("T"), TypeInfo()));
	asTemplate.functionArgs = []() { return TypeInfo::List(); };
	asTemplate.makeFunction = [pType](const TemplateObject::ConstructData& d)
	{
		if (!d.expectTemplateParameterAmount(1) || !d.expectIsComplexType(0))
			return;

		auto target = d.tp[0].type.getTypedIfComplexType<StructType>();
		if (target == nullptr || (target->id != NamespacedIdentifier("ProcessData") &&
			target->id != NamespacedIdentifier("ProcessDataDyn")))
		{
			*d.r = Result::fail("as<T> requires ProcessData<N> or ProcessDataDyn");
			return;
		}

		FunctionData as;
		as.id = d.id.id;
		as.templateParameters = d.tp;
		as.templateParameters.getReference(0).type.setRefCounted(false);
		as.returnType = TypeInfo::makeNonRefCountedReferenceType(target);
		WeakReference<StructType> safeTarget(target);
		as.inliner = Inliner::createHighLevelInliner(as.id, [safeTarget](InlineData* b)
		{
			auto data = b->toSyntaxTreeData();
			data->target = new Operations::MemoryReference(data->location, data->object, TypeInfo(safeTarget.get(), false, true), 0);
			return Result::ok();
		});
		pType->addTemplateSpecialisation(as);
	};
	pType->registerTemplateMethod(*handler, asTemplate);

	if (hasFixChannels)
		SET_SNEX_DOCS(pType, ProcessData);
	else
		SET_SNEX_DOCS(pType, ProcessDataDyn);

	pType->finaliseExternalDefinition();
}

void InbuiltTypeLibraryBuilder::createProcessData()
{
	{
		NamespacedIdentifier dynPid("ProcessDataDyn");
		auto st = new StructType(dynPid);
		ComplexType::Ptr ptr = st;
		createProcessDataMembers(&c.getNamespaceHandler(), st, 0, false);
		c.registerExternalComplexType(ptr);
	}

	NamespacedIdentifier pId("ProcessData");

	TemplateObject ptc({ pId, {} });
	ptc.argList.add(TemplateParameter(pId.getChildId("NumChannels"), 0, false));
	SET_SNEX_DOCS(&ptc, ProcessData);

	ptc.makeClassType = [](const TemplateObject::ConstructData& c)
	{
		ComplexType::Ptr p;

		if (!c.expectTemplateParameterAmount(1))
			return p;

		if (!c.expectNotIntegerValue(0, 0))
			return p;

		NamespacedIdentifier pId("ProcessData");

		TemplateParameter::List l;
		l.add(c.tp[0]);
		l.getReference(0).argumentId = pId.getChildId("NumChannels");

		jassert(l.getReference(0).argumentId.isValid());

		auto pType = new StructType(pId, l);
		auto numChannels = c.tp[0].constant;

		createProcessDataMembers(c.handler, pType, numChannels, true);

		p = pType;

		return p;
	};

	c.addTemplateClass(ptc);
}

void InbuiltTypeLibraryBuilder::createFrameProcessor()
{
	NamespacedIdentifier pId("FrameProcessor");

	TemplateObject ftc({ pId,{} });
	ftc.argList.add(TemplateParameter(pId.getChildId("NumChannels"), 0, false));
	SET_SNEX_DOCS(&ftc, FrameProcessor);

	ftc.makeClassType = [](const TemplateObject::ConstructData& c)
	{
		ComplexType::Ptr p;

		if (!c.expectTemplateParameterAmount(1))
			return p;

		if (!c.expectNotIntegerValue(0, 0))
			return p;

		static const NamespacedIdentifier fId("FrameProcessor");

		TemplateParameter::List l;
		l.add(c.tp[0]);
		l.getReference(0).argumentId = fId.getChildId("NumChannels");

		jassert(l.getReference(0).argumentId.isValid());

		auto fType = new StructType(fId, l);

		int numChannels = c.tp[0].constant;

		/*
		span<float*, NumChannels>& channels; // 8 byte
		int frameLimit = 0;					 // 4 byte
		int frameIndex = 0;				     // 4 byte
		FrameType frameData;				 // sizeof(FrameData)
		*/

		fType->addMember("channels", TypeInfo(Types::ID::Pointer, true));
		fType->addMember("frameLimit", TypeInfo(Types::ID::Integer));
		fType->addMember("frameIndex", TypeInfo(Types::ID::Integer));

		auto frameDataType_ = new SpanType(TypeInfo(Types::ID::Float), numChannels);
		auto frameType = TypeInfo(c.handler->registerComplexTypeOrReturnExisting(frameDataType_));
		fType->addMember("frameData", frameType);

		{
			FunctionData beginF;
			beginF.id = fId.getChildId(FunctionClass::getSpecialSymbol({}, jit::FunctionClass::BeginIterator));
			beginF.returnType = TypeInfo(Types::ID::Float, false, true);
			fType->addJitCompiledMemberFunction(beginF);

			FunctionData sizeF;
			sizeF.id = fId.getChildId(FunctionClass::getSpecialSymbol({}, jit::FunctionClass::SizeFunction));
			sizeF.returnType = TypeInfo(Types::ID::Integer);

			sizeF.inliner = Inliner::createHighLevelInliner(sizeF.id, [numChannels](InlineData* b)
			{
				auto d = b->toSyntaxTreeData();
				d->target = new Operations::Immediate(d->location, numChannels);
				return Result::ok();
			});

			fType->addJitCompiledMemberFunction(sizeF);
		}
		{
			FunctionData nextF;
			nextF.id = fId.getChildId("next");

			nextF.returnType = TypeInfo(Types::ID::Integer);

			fType->addJitCompiledMemberFunction(nextF);

			{
				FunctionData subscript;
				subscript.id = fId.getChildId(FunctionClass::getSpecialSymbol({}, jit::FunctionClass::Subscript));
				subscript.returnType = TypeInfo(Types::ID::Float, false, true);
				subscript.addArgs("obj", TypeInfo(Types::ID::Pointer, true)); // break ref-count cycle...
				subscript.addArgs("index", TypeInfo(Types::ID::Integer));


				fType->addJitCompiledMemberFunction(subscript);
			}

			{
				FunctionData ts;
				ts.id = fId.getChildId("toSpan");
				ts.returnType = frameType.withModifiers(false, true, false);
				ts.inliner = Inliner::createHighLevelInliner({}, [](InlineData* b)
				{
					auto d = b->toSyntaxTreeData();

					auto fType = d->object->getTypeInfo().getTypedComplexType<StructType>();

					auto mt = fType->getMemberTypeInfo("frameData");
					auto mo = (int)fType->getMemberOffset("frameData");

					d->target = new Operations::MemoryReference(d->location, d->object->clone(d->location), mt, mo);

					return Result::ok();
				});

				fType->addJitCompiledMemberFunction(ts);
			}
		}


		SET_SNEX_DOCS(fType, FrameProcessor);
		fType->finaliseExternalDefinition();

		p = fType;

		return p;
	};

	c.addTemplateClass(ftc);
}

void InbuiltTypeLibraryBuilder::registerBuiltInFunctions()
{
	{
		c.addConstant(NamespacedIdentifier("NumChannels"), numChannels);

		auto blockType = c.getNamespaceHandler().getComplexType(NamespacedIdentifier("block"));

		jassert(blockType != nullptr);

		auto floatType = TypeInfo(Types::ID::Float);
		auto float2 = new SpanType(floatType, numChannels);

		ComplexType::Ptr channelType = new SpanType(TypeInfo(blockType, false, false), numChannels);
		ComplexType::Ptr frameType = new DynType(TypeInfo(c.registerExternalComplexType(float2), false, false));

		channelType->setAlias(NamespacedIdentifier("ChannelData"));
		frameType->setAlias(NamespacedIdentifier("FrameData"));

		c.registerExternalComplexType(channelType);
		c.registerExternalComplexType(frameType);
	}

	c.initInbuildFunctions();

	registerRangeFunctions();
}

void InbuiltTypeLibraryBuilder::registerRangeFunctions()
{
	FunctionClass::Ptr bf = c.getInbuiltFunctionClass();

	{
		{
			auto st = new StructType(NamespacedIdentifier::fromString("ranges::Identity"));

			

			FunctionData to0To1;
			to0To1.id = st->id.getChildId("to0To1");
			to0To1.returnType = TypeInfo(Types::ID::Double, false, false, true);
			to0To1.addArgs("input", Types::ID::Double);

			st->apiDescription = "Identity range that leaves values unchanged.";
			to0To1.document("Passes the input through unchanged.",
				{ { "$returnType", "The original input" }, { "input", "Already normalised value" } });
			st->addJitCompiledMemberFunction(to0To1);

			st->injectInliner("to0To1", Inliner::HighLevel, [](InlineData* b)
			{
				cppgen::Base c;
				c << "return value;";
				return SyntaxTreeInlineParser(b, { "value" }, c).flush();
			});

			c.registerExternalComplexType(st);
		}

		// static constexpr T from0To1(T min, T max, T value) { return hmath::map(value, min, max); }
		addRangeFunction(bf.get(), "from0To1", { "min", "max", "value" }, 
							 "{ return Math.map(value, min, max); }");

		// static constexpr T to0To1(T min, T max, T value) { return (value - min) / (max - min); }
		addRangeFunction(bf.get(), "to0To1", { "min", "max", "value" },
							 "{ return (value - min) / (max - min); }");

		addRangeFunction(bf.get(), "from0To1Skew", { "min", "max", "skew", "value" },
							 "{ return min + (max - min) * Math.exp(Math.log(value) / skew); }");

		// Generated bodies are parsed in the caller's context. Qualify nested range lookups explicitly.
		addRangeFunction(bf.get(), "to0To1Skew", { "min", "max", "skew", "value" },
							 "{ return Math.pow(ranges::to0To1(min, max, value), skew); }");

		addRangeFunction(bf.get(), "to0To1Step", { "min", "max", "step", "value" },
							 "{ return ranges::to0To1(min, max, value - Math.fmod(value, step)); }");

		addRangeFunction(bf.get(), "from0To1Step", { "min", "max", "step", "value" },
			"{ return ranges::from0To1(min, max, value) - Math.fmod(ranges::from0To1(min, max, value), step); }");
		SET_SNEX_DOCS(bf, ranges);
	}
}

snex::jit::FunctionData* InbuiltTypeLibraryBuilder::createRangeFunction(const Identifier& id, int numArgs, Inliner::InlineType type, const Inliner::Func& inliner)
{
	auto f = new FunctionData();

	f->id = NamespacedIdentifier("ranges").getChildId(id);
	f->returnType = TypeInfo(Types::ID::Double);

	for (int i = 0; i < numArgs; i++)
	{
		Identifier id("a" + String(i + 1));
		f->addArgs(id, TypeInfo(Types::ID::Double));
	}

	f->inliner = Inliner::createFromType({}, type, inliner);

	NamespaceHandler::ScopedNamespaceSetter sns(c.getNamespaceHandler(), f->id.getParent());

	c.getNamespaceHandler().addSymbol(f->id, f->returnType, NamespaceHandler::Function, {});

	return f;
}

void InbuiltTypeLibraryBuilder::addRangeFunction(FunctionClass* fc, const Identifier& id, const StringArray& parameters, const String& code)
{
	auto f = createRangeFunction(id, parameters.size(), Inliner::HighLevel, [code, parameters](InlineData* b)
	{
		using namespace cppgen;

		Base c(Base::OutputType::WrapInBlock);
		c << code;

		SyntaxTreeInlineParser p(b, parameters, c);
		return p.flush();
	});
	fc->addFunction(f);
}

juce::Result InbuiltTypeLibraryBuilder::registerTypes()
{
	registerBuiltInFunctions();

	REGISTER_ORIGINAL_CPP_CLASS(c, RampWrapper<float>, sfloat);
	REGISTER_ORIGINAL_CPP_CLASS(c, RampWrapper<double>, sdouble);
	REGISTER_ORIGINAL_CPP_CLASS(c, OscProcessDataJit, OscProcessData);
	REGISTER_ORIGINAL_CPP_CLASS(c, PrepareSpecsJIT, PrepareSpecs);
	REGISTER_ORIGINAL_CPP_CLASS(c, FFTInfoJIT, FFTInfo);
	REGISTER_ORIGINAL_CPP_CLASS(c, EventWrapper, HiseEvent);

	REGISTER_ORIGINAL_CPP_CLASS(c, SampleDataJIT, MonoSample);
	REGISTER_ORIGINAL_CPP_CLASS(c, SampleDataJIT, StereoSample);

	REGISTER_ORIGINAL_CPP_CLASS(c, ExternalDataJIT, ExternalData);
	REGISTER_ORIGINAL_CPP_CLASS(c, DataReadLockJIT, DataReadLock);

	REGISTER_ORIGINAL_CPP_CLASS(c, ModValueJit, ModValue);

	auto functionMap = new StructType(NamespacedIdentifier("ExternalFunctionMap"));
	functionMap->apiDescription = "Host callback table passed to `ExternalFunction.init()`.";
	c.registerExternalComplexType(functionMap);

	REGISTER_ORIGINAL_CPP_CLASS(c, ExternalFunctionJIT, ExternalFunction);

	

	auto eventType = c.getComplexType(NamespacedIdentifier("HiseEvent"));
	auto eventBufferType = new DynType(TypeInfo(eventType));
	eventBufferType->setAlias(NamespacedIdentifier("HiseEventBuffer"));

	c.registerExternalComplexType(eventBufferType);
	createFrameProcessor();
	createProcessData();

	createExternalDataTemplates();

	PolyDataBuilder polyDataBuilder(c);
	
	polyDataBuilder.flush();

	return Result::ok();
}






}
}
