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
		setDescription("Stores one element per voice. Call `prepare()` before using `get()` for voice access.");
		addTypeTemplateParameter("ElementType");
		addIntTemplateParameter("NumVoices");

		setInitialiseStructFunction(Functions::init);

		addFunction(Functions::prepareFunction);
		addFunction(Functions::beginFunction);
		addFunction(Functions::sizeFunction);
		addFunction(Functions::getFunction);
		addFunction(Functions::getVoiceIndexForData);



	};

private:

	

	struct Functions
	{
		static void init(const TemplateObject::ConstructData& cd, StructType* st)
		{
			auto dataType = cd.handler->registerComplexTypeOrReturnExisting(new SpanType(cd.tp[0].type, cd.tp[1].constant));

			st->addMember("voiceIndex", TypeInfo(Types::ID::Pointer, true),
				"Host voice selector bound during preparation.");
			st->addMember("lastVoiceIndex", TypeInfo(Types::ID::Integer), "Last selected voice index.");
			st->addMember("unused", TypeInfo(Types::ID::Integer), "Reserved for native layout compatibility.");

			st->addMember("data", TypeInfo(dataType), "Per-voice storage. Use `get()` for the active voice.");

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

			f.document("Connects the array to the host voice index.", { { "specs", "Node preparation settings" } });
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
			f.document("Locates an element in the voice array.",
				{ { "$returnType", "Zero-based voice index" }, { "data", "Reference to a stored voice element" } });

			f.inliner = Inliner::createAsmInliner({}, getVoiceIndexForDataInliner);

			return f;
		}

		static FunctionData beginFunction(StructType* st)
		{
			FunctionData f;

			f.id = st->id.getChildId(FunctionClass::getSpecialSymbol({}, FunctionClass::BeginIterator));
			f.returnType = st->getTemplateInstanceParameters()[0].type.withModifiers(false, true, false);
			f.document("Begins voice iteration.", { { "$returnType", "Reference to the first voice in this context" } });
			f.inliner = Inliner::createAsmInliner({}, getInliner);

			return f;
		}

		static FunctionData getFunction(StructType* st)
		{
			FunctionData f;
			f.id = st->id.getChildId("get");
			f.returnType = st->getTemplateInstanceParameters()[0].type.withModifiers(false, true);
			f.document("Accesses the current voice.", { { "$returnType", "Reference to its stored data" } });
			f.inliner = Inliner::createAsmInliner({}, getInliner);
			return f;
		}


		static FunctionData sizeFunction(StructType* st)
		{
			FunctionData f;

			f.id = st->id.getChildId(FunctionClass::getSpecialSymbol({}, FunctionClass::SizeFunction));
			f.returnType = TypeInfo(Types::ID::Integer);
			f.document("Counts voices in the current iteration context.",
				{ { "$returnType", "One during single-voice processing, otherwise the voice count" } });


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

	obj->apiDescription = "Smooths changes to a target value with a linear ramp.";
	obj->addDocumentedMethod("reset", Wrapper::reset, "Jumps to the target and stops the ramp.");
	obj->addDocumentedMethod("set", Wrapper::set, "Starts a ramp from the current value.",
		{ { "newValue", "Target to reach at the end of the ramp" } });
	obj->addDocumentedMethod("advance", Wrapper::advance, "Reads the value and advances by one step.",
		{ { "$returnType", "Value before the step, or the target if the ramp has finished" } });
	obj->addDocumentedMethod("get", Wrapper::get, "Reads the ramp without advancing it.",
		{ { "$returnType", "Current smoothed value" } });
	obj->addDocumentedMethod("prepare", Wrapper::prepare, "Configures the duration of subsequent ramps.",
		{ { "sampleRate", "Number of calls to `advance()` per second" },
		  { "fadeTimeMilliSeconds", "Ramp duration in milliseconds" } });
	obj->addDocumentedMethod("isActive", Wrapper::isActive, "Checks whether the ramp is still running.",
		{ { "$returnType", "1 while steps remain, otherwise 0" } });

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

	obj->apiDescription = "A MIDI or internal HISE event, including its timing and event ID.";
	obj->addDocumentedMethod("getNoteNumber", Wrapper::getNoteNumber, "Reads the MIDI note number.",
		{ { "$returnType", "Note number from 0 to 127" } });
	obj->addDocumentedMethod("getVelocity", Wrapper::getVelocity, "Reads the note velocity.",
		{ { "$returnType", "MIDI velocity from 0 to 127" } });
	obj->addDocumentedMethod("getChannel", Wrapper::getChannel, "Reads the MIDI channel.",
		{ { "$returnType", "One-based channel number" } });
	obj->addDocumentedMethod("setChannel", Wrapper::setChannel, "Changes the MIDI channel.",
		{ { "channel", "Channel number from 1 to 16" } });
	obj->addDocumentedMethod("setVelocity", Wrapper::setVelocity, "Changes the note velocity.",
		{ { "velocity", "MIDI velocity from 0 to 127" } });
	obj->addDocumentedMethod("setNoteNumber", Wrapper::setNoteNumber, "Changes the pitch of the note.",
		{ { "noteNumber", "MIDI note number from 0 to 127" } });
	obj->addDocumentedMethod("getTimeStamp", Wrapper::getTimeStamp, "Reads when the event occurs in the block.",
		{ { "$returnType", "Sample offset from the block start" } });
	using k = FunctionData::DocItem::Key;
	obj->addDocumentedMethod("isNoteOn", Wrapper::isNoteOn,
	{
		{ k::description, "Tests the event type." },
		{ k::example, "void handleHiseEvent(HiseEvent& e)\n"
		              "{\n"
		              "\tif (e.isNoteOn())\n"
		              "\t\te.setVelocity(100);\n"
		              "}" }
	},
	{
		{ { k::id, "$returnType" }, { k::description, "1 for a note-on event, otherwise 0" } }
	});
	obj->addDocumentedMethod("getFrequency", Wrapper::getFrequency, "Converts the note to a frequency.",
		{ { "$returnType", "Frequency in Hz" } });
	obj->addDocumentedMethod("isEmpty", Wrapper::isEmpty, "Checks whether the event has been cleared.",
		{ { "$returnType", "1 for an empty event, otherwise 0" } });
	obj->addDocumentedMethod("getEventId", Wrapper::getEventId, "Identifies related note-on and note-off events.",
		{ { "$returnType", "The HISE event ID" } });
	obj->addDocumentedMethod("clear", Wrapper::clear, "Resets this event to an empty event.");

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

	ADD_SNEX_DOCUMENTED_MEMBER(st, d, changed,
		"Set when an update is pending. `getChangedValue()` consumes the update and clears this flag.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, d, modValue,
		"Stored modulation value. Use `setModValue()` to also set the change flag.");

	using k = FunctionData::DocItem::Key;
	st->apiDescription = "Stores a modulation value and tracks whether a change is pending.";

	st->addDocumentedMethod("getChangedValue", Wrapper::getChangedValue,
	{
		{ k::description, "Reads the pending modulation value and clears the change flag." },
		{ k::example, "ModValue mod;\n\n"
		              "int handleModulation(double& value)\n"
		              "{\n"
		              "\treturn mod.getChangedValue(value);\n"
		              "}" }
	},
	{
		{ { k::id, "$returnType" }, { k::description, "1 if a change was pending, otherwise 0." } },
		{ { k::id, "value" }, { k::description, "Receives the stored value. Unchanged if no change was pending." } }
	});

	st->addDocumentedMethod("getModValue", Wrapper::getModValue,
	{
		{ k::description, "Reads the modulation value without clearing the change flag." }
	},
	{
		{ { k::id, "$returnType" }, { k::description, "The current modulation value." } }
	});

	st->addDocumentedMethod("setModValue", Wrapper::setModValue,
	{
		{ k::description, "Sets the change flag even if the value stays the same." }
	},
	{
		{ { k::id, "newValue" }, { k::description, "The modulation value to store." } }
	});

	st->addDocumentedMethod("setModValueIfChanged", Wrapper::setModValueIfChanged,
	{
		{ k::description, "Updates the value and sets the change flag only if the stored float would change." }
	},
	{
		{ { k::id, "newValue" }, { k::description, "The modulation value to compare and store." } }
	});

	return st->finaliseAndReturn();
}


snex::jit::ComplexType::Ptr DataReadLockJIT::createComplexType(Compiler& c, const Identifier& id)
{
	DataReadLockJIT l;

	auto st = CREATE_SNEX_STRUCT(DataReadLock);
	st->apiDescription = "Holds a read lock on external data until the end of the scope. Check `isLocked()` first.";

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
	cf.document("Acquires a scoped read lock.", { { "data", "Resource to read" },
		{ "waitForLock", "0 to try once (default), 1 to wait. Never wait on the audio thread" } });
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
	lf.document("Checks whether it is safe to read the resource.",
		{ { "$returnType", "1 if the lock is held, otherwise 0" } },
		"float readFirst(ExternalData& table)\n"
		"{\n"
		"\tDataReadLock lock(table, 0);\n"
		"\tif (lock.isLocked() && table.numSamples > 0)\n"
		"\t{\n"
		"\t\tblock values;\n"
		"\t\ttable.referBlockTo(values, 0);\n"
		"\t\tif (values.size() > 0)\n"
		"\t\t\treturn values[0];\n"
		"\t}\n"
		"\treturn 0.0f;\n"
		"}");
	lf.setConst(true);
	lf.inliner = Inliner::createHighLevelInliner(lf.id, [](InlineData* b)
	{
		cppgen::Base c;
		c << "return this->holdsLock;";
		return SyntaxTreeInlineParser(b, {}, c).flush();
	});

	st->addExternalMemberFunction(lf);

	return st->finaliseAndReturn();
}

snex::jit::ComplexType::Ptr OscProcessDataJit::createComplexType(Compiler& c, const Identifier& id)
{
	OscProcessData d;

	auto st = CREATE_SNEX_STRUCT(OscProcessData);
	st->apiDescription = "Oscillator output buffer, current uptime and phase increment.";
	auto blockType = c.getNamespaceHandler().getAliasType(NamespacedIdentifier("block")).getComplexType();

	st->addExternalComplexMember("data", blockType, d, d.data, "Output buffer for the current oscillator block.");
	st->setVisibility("data", NamespaceHandler::Visibility::Public);

	ADD_SNEX_DOCUMENTED_MEMBER(st, d, uptime, "Accumulated oscillator position since the voice started.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, d, delta, "Amount added to `uptime` per sample, not per block.");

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

	pType->apiDescription = "In-place access to the audio channels and events of a processing block.";
	pType->addMember("data", TypeInfo(Types::ID::Pointer, true), "the pointer to the channel values");
	pType->addMember("events", TypeInfo(Types::ID::Pointer, true), "Event storage for this block only.");
	pType->addMember("numSamples", TypeInfo(Types::ID::Integer), 
		"Samples per channel in this callback. This can be less than `PrepareSpecs::blockSize`.");
	pType->addMember("numEvents", TypeInfo(Types::ID::Integer), "Event count for this block, possibly zero.");
	pType->addMember("numChannels", TypeInfo(Types::ID::Integer), "Channel count for this block.");
	pType->addMember("shouldReset", TypeInfo(Types::ID::Integer), "Nonzero when processing state should be reset.");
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

		beginF.document("Begins channel iteration.", { { "$returnType", "First channel handle" } });
		sizeFunction.document("Counts the channels visited by a range loop.",
			{ { "$returnType", "Channel count, not the sample count" } });
		pType->addJitCompiledMemberFunction(beginF);
		pType->addJitCompiledMemberFunction(sizeFunction);
	}

	{
		FunctionData tcd;
		tcd.id = pId.getChildId("toChannelData");
		tcd.returnType = blockType;
		tcd.addArgs("channelPtr", channelType);

		tcd.document("Accesses one channel without copying samples.",
			{ { "$returnType", "Writable block for this channel" }, { "channelPtr", "Channel from a range loop" } },
			"void process(ProcessDataDyn& data)\n"
			"{\n"
			"\tfor (auto& ch : data)\n"
			"\t\tfor (float& sample : data.toChannelData(ch))\n"
			"\t\t\tsample *= 0.5f;\n"
			"}");
		pType->addJitCompiledMemberFunction(tcd);
	}

	{
		FunctionData ted;
		ted.id = pId.getChildId("toEventData");

		auto eventType = handler->getComplexType(NamespacedIdentifier("HiseEvent"));
		auto eventBufferType = new DynType(TypeInfo(eventType));
		ted.returnType = TypeInfo(handler->registerComplexTypeOrReturnExisting(eventBufferType));
		ted.document("Views the events in this audio block.", { { "$returnType", "A view of the HISE events" } });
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

		tfd.document("Switches to sample-by-sample processing.",
			{ { "$returnType", "Frame iterator. Call `next()` before accessing each frame" } },
			"void process(ProcessData<2>& data)\n"
			"{\n"
			"\tauto frame = data.toFrameData();\n"
			"\twhile (frame.next())\n"
			"\t\tframe[1] = frame[0];\n"
			"}");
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

		numChannelF.document("Reads the block layout.", { { "$returnType", "Number of audio channels" } });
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

		numSamplesF.document("Reads the block length.", { { "$returnType", "Samples per channel" } });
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
		as.document("Views this block with a fixed channel count.",
			{ { "$returnType", "Reference to the requested ProcessData type" } });
		pType->addJitCompiledMemberFunction(as);
	};
	handler->addTemplateFunction(asTemplate);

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
	ptc.description = "Audio channels and events for a block with a compile-time channel count.";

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
	ftc.description = "Iterates over a block one frame at a time. Call `next()` before accessing each frame.";
	ftc.argList.add(TemplateParameter(pId.getChildId("NumChannels"), 0, false));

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

		fType->addMember("channels", TypeInfo(Types::ID::Pointer, true), "Channel buffers backing this iterator.");
		fType->addMember("frameLimit", TypeInfo(Types::ID::Integer), "Number of frames in this block.");
		fType->addMember("frameIndex", TypeInfo(Types::ID::Integer), "Iterator position advanced by `next()`.");

		auto frameDataType_ = new SpanType(TypeInfo(Types::ID::Float), numChannels);
		auto frameType = TypeInfo(c.handler->registerComplexTypeOrReturnExisting(frameDataType_));
		fType->addMember("frameData", frameType, "Current frame with one sample per channel.");

		{
			FunctionData beginF;
			beginF.id = fId.getChildId(FunctionClass::getSpecialSymbol({}, jit::FunctionClass::BeginIterator));
			beginF.returnType = TypeInfo(Types::ID::Float, false, true);



			beginF.document("Begins iterating the current frame.", { { "$returnType", "First channel sample" } });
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

			sizeF.document("Reads the frame width.", { { "$returnType", "Number of channels" } });
			fType->addJitCompiledMemberFunction(sizeF);
		}
		{
			FunctionData nextF;
			nextF.id = fId.getChildId("next");

			nextF.returnType = TypeInfo(Types::ID::Integer);

			nextF.document("Writes back the previous frame and loads the next one.",
				{ { "$returnType", "Nonzero while a frame is available, 0 at the end" } });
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

				ts.document("Exposes the current frame as a span.",
					{ { "$returnType", "One writable sample per channel" } });
				fType->addJitCompiledMemberFunction(ts);
			}
		}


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

		// static constexpr T from0To1Skew(T min, T max, T skew, T value) { return from0To1(min, max, hmath::pow(value, skew)); }
		addRangeFunction(bf.get(), "from0To1Skew", { "min", "max", "skew", "value" },
							 "{ return min + (max - min) * Math.exp(Math.log(value) / skew); }");

		// static constexpr T to0To1Skew(T min, T max, T skew, T value) { return hmath::pow(to0To1(min, max, value), skew); }
		addRangeFunction(bf.get(), "to0To1Skew", { "min", "max", "skew", "value" },
							 "{ return Math.pow(to0To1(min, max, value), skew); }");

		// static constexpr T to0To1Step(T min, T max, T step, T value) { return to0To1(min, max, value - hmath::fmod(value, step)); }
		addRangeFunction(bf.get(), "to0To1Step", { "min", "max", "step", "value" },
							 "{ return to0To1(min, max, value - Math.fmod(value, step)); }");

		// static constexpr T from0To1Step(T min, T max, T step, T value) { auto v = from0To1(min, max, value); return v - hmath::fmod(v, step); }
		addRangeFunction(bf.get(), "from0To1Step", { "min", "max", "step", "value" },
			"{ return from0To1(min, max, value) - Math.fmod(from0To1(min, max, value), step); }");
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
	const bool from = id.toString().startsWith("from");
	const String summary = from ? "Maps a normalised position to the range." : "Normalises a value in the range.";
	using Field = FunctionData::DocField;
	Field result { "$returnType", from ? "Mapped value" : "Normalised position" };
	Field lower { "min", "Range start" }, upper { "max", "Range end" };
	Field value { "value", from ? "Normalised position" : "Value in the original range" };
	if (parameters.contains("skew"))
		f->document(summary, { result, lower, upper, { "skew", "Positive skew factor, 1 for linear" }, value });
	else if (parameters.contains("step"))
		f->document(summary, { result, lower, upper, { "step", "Nonzero step in original units" }, value });
	else
		f->document(summary, { result, lower, upper, value });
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
