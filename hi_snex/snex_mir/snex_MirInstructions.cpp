#include <cstring>

namespace snex {
namespace mir {
using namespace juce;
using namespace hise;


namespace InstructionIds
{
	SNEX_MIR_NODE_NAMES(DEFINE_ID)
}



struct InstructionParsers
{
	static Result SyntaxTree(State* state_)
	{
		auto& state = *state_;
		auto isRoot = state.currentTree == state.input.ast;

		if (isRoot)
		{
			state.emitSingleInstruction("module", "main");

			using SigListType = Array<std::tuple<NamespacedIdentifier, String>>;

			SigListType staticSignatures, memberSignatures;
			StringArray importedLabels;

			staticSignatures.add({ NamespacedIdentifier(), "int PolyHandler::getVoiceIndexStatic(void* voiceIndex)" });
			staticSignatures.add({ NamespacedIdentifier(), "int PolyHandler::getSizeStatic(void* voiceIndex)" });
			for (const auto& object : state.input.nativeObjects)
			{
				const auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(object.second);
				jassert(info != nullptr);
				TextLine storage(&state, "bss");
				storage.label = MirDescriptorHelpers::getNativeStorageLabel(object.first);
				storage.addRawOperand(String((int64)(info->size + info->alignment - 1)));
				storage.flush();
				state.emitSingleInstruction("import " + object.first);
			}

			TypeConverters::forEachChild(state.currentTree, [&](const ValueTree& v)
			{
				if (v.getType() == InstructionIds::VectorOp)
				{
					auto sig = TypeConverters::VectorOp2Signature(v);

					auto sd = state.input.getFunction(sig);
					auto sig2 = TypeConverters::Function2MirTextLabel({}, sd);

					ignoreUnused(sig2); // Host import resolution happens during instance-owned linking.

					staticSignatures.addIfNotAlreadyThere({ NamespacedIdentifier(), sig });
				}
				if (v.getType() == InstructionIds::FunctionCall)
				{
					auto sig = v[InstructionPropertyIds::Signature].toString();
					if (sig.startsWith("void heap::setSize(") && !importedLabels.contains("snexHeapResize"))
					{
						state.emitSingleInstruction("import snexHeapResize");
						state.emitSingleInstruction("proto p:owner, i32:count, i32:stride, i32:alignment", "heapResizeProto");
						importedLabels.add("snexHeapResize");
					}
					if ((sig.startsWith("void heap::copyFrom(") || sig.startsWith("void heap::copyTo("))
					    && !importedLabels.contains("snexHeapTransfer"))
					{
						state.emitSingleInstruction("import snexHeapTransfer");
						state.emitSingleInstruction("proto p:dest, i32:capacity, p:src, i32:count, i32:stride",
						                            "heapTransferProto");
						importedLabels.add("snexHeapTransfer");
					}
					if (sig.startsWith("void heap::makeCopyOf(") && !importedLabels.contains("snexHeapCopy"))
					{
						state.emitSingleInstruction("import snexHeapCopy");
						state.emitSingleInstruction("proto p:owner, p:src, i32:count, i32:stride, i32:alignment",
						                            "heapCopyProto");
						importedLabels.add("snexHeapCopy");
					}

					if (!state.input.isExternalFunction(sig))
					{
						// Check if there is a type agnostic external function with a void* argument
						auto sd = state.input.getFunction(sig);
						auto sig2 = sd.plainSignature;

						if(state.input.isExternalFunction(sig2))
							sig = sig2;
						else
							return false;
					}
						

					if (v[InstructionPropertyIds::CallType].toString() == "MemberFunction")
					{
						auto id = NamespacedIdentifier::fromString(v[InstructionPropertyIds::ObjectType].toString());
						memberSignatures.addIfNotAlreadyThere({ id, sig }); // we still need to pass in an empty object type
					}
						
					else
						staticSignatures.addIfNotAlreadyThere({ NamespacedIdentifier(), sig });
				}

				return false;
			});

			for (const auto& c : memberSignatures)
			{
				auto f = state.input.getFunction(std::get<1>(c));
				// Const and mutable receivers can refer to the same native member label.
				if (state.functionManager.hasPrototype(std::get<0>(c), f))
					continue;

				state.functionManager.addPrototype(&state, std::get<0>(c), f, true);
				auto label = TypeConverters::Function2MirTextLabel(std::get<0>(c), f);
				state.emitSingleInstruction("import " + label);
				importedLabels.addIfNotAlreadyThere(label);
			}
			for (const auto& entry : state.input.runtimeCallbacks)
			{
				state.emitSingleInstruction("import " + entry.second.receiverLabel);
				importedLabels.addIfNotAlreadyThere(entry.second.receiverLabel);
			}
			for (const auto& c : staticSignatures)
			{
				auto f = state.input.getFunction(std::get<1>(c));
				auto hasObject = state.input.getExternalObject(std::get<1>(c)) != nullptr ||
				                 state.input.runtimeCallbacks.find(std::get<1>(c)) != state.input.runtimeCallbacks.end();
				state.functionManager.addPrototype(&state, {}, f, hasObject);
				auto label = TypeConverters::Function2MirTextLabel(std::get<0>(c), f);
				state.emitSingleInstruction("import " + label);
				importedLabels.addIfNotAlreadyThere(label);
			}
			// Catalog code is trusted compiled-in data. Only bounded numeric specialization occurs here.
			IndexHelperCatalog indexCatalog;
			for (int i = 0; i < state.input.indexHelpers.size(); ++i)
			{
				IndexHelperCode helper;
				auto result = indexCatalog.instantiate(state.input.indexHelpers[i], (unsigned int)i, helper);
				if (result.failed()) return result;
				for (const auto& label : helper.imports)
					if (!importedLabels.contains(label))
					{
						state.emitSingleInstruction("import " + label);
						importedLabels.add(label);
					}
				const auto& request = state.input.indexHelpers[i];
				if (request.frameElements > 0)
					state.emitSingleInstruction("proto p:output, p:buffer, p:index", helper.label + "_call");
				else
				{
					auto type = request.isInterpolating()
						? (request.indexScalar == Types::ID::Float ? "f" : "d") : "i64";
					state.emitSingleInstruction(String("proto ") + type + ", p:buffer, p:index", helper.label + "_call");
				}
				// MIR's scanner requires the callee to be declared before its inline call.
				state.emitSingleInstruction(helper.fragment);
			}
		}

		state.processAllChildren();

		if (isRoot)
			state.emitSingleInstruction("endmodule");

		return Result::ok();
	}

	static Result Function(State* state_)
	{
		auto& state = *state_;

		auto fullSig = state[InstructionPropertyIds::Signature];

		auto f = state.input.getFunction(fullSig);

		auto classType = state.dataManager.getCurrentClassType();

		auto addObjectPtr = state.isParsingClass() && !f.returnType.isStatic();

		int returnBlockSize = (int)state.currentTree.getProperty(InstructionPropertyIds::ReturnBlockSize, -1);

		TextLine line(&state);

        state.functionManager.clearLocalVarDefinitions();
        
		if (state.functionManager.hasPrototype(classType, f))
		{
			line.label = state.functionManager.registerComplexTypeOverload(&state, classType, fullSig, addObjectPtr);
		}
		else
		{
			state.functionManager.addPrototype(&state, classType, f, addObjectPtr, returnBlockSize);
			line.label = state.functionManager.roots.getFunctionLabel(classType, f);
		}
		
		
		
		line.instruction = "func ";

		auto op = TypeConverters::TypeAndReturnBlockToReturnType(f.returnType, returnBlockSize);

		if (op.isNotEmpty())
			line.operands.add(op);

		if (addObjectPtr)
		{
			line.operands.add("i64:_this_");
		}

		// We need to strip the template arguments from the local parameter variable names
		// so that the VariableReference child elements can be resolved correctly
		auto argParent = state.input.getType(state[InstructionPropertyIds::Signature]).symbolId;

        for (auto& a : f.args)
		{
			LoweringSymbol withoutTemplateArguments;
			withoutTemplateArguments.id = argParent.getChildId(a.id.getIdentifier());
			withoutTemplateArguments.typeInfo = a.typeInfo;
			line.operands.add(TypeConverters::Symbol2MirTextSymbol(withoutTemplateArguments));
		}
			

		line.flush();

		state.registerManager.startFunction();
        
        for(const auto& a: f.args)
        {
            auto at = a.typeInfo;
            
            if(at.getType() == Types::ID::Integer &&
               !at.isRef())
            {
                // signextend 32bit integer arguments for internal
                // 64bit calculations...
                TextLine ext(&state, "ext32");
                auto id = argParent.getChildId(a.id.getIdentifier());
                
                auto aId = TypeConverters::NamespacedIdentifier2MangledMirVar(id);
                
                ext.operands.add(aId);
                ext.operands.add(aId);
                ext.flush();
            }
        }
        
        
		state.processChildTree(0);
		state.registerManager.endFunction();

		state.emitSingleInstruction("endfunc");
		state.emitSingleInstruction("export " + line.label);

		return Result::ok();
	}

	static Result ReturnStatement(State* state_)
	{
		auto& state = *state_;

		auto isVoid = state[InstructionPropertyIds::Type].contains("void"); // could be "void" or "static void"

		if (!isVoid)
		{
			auto &rm = state.registerManager;

			auto p = state.input.getType(state[InstructionPropertyIds::Type]);

			state.processAllChildren();

			TextLine line(&state);
			line.instruction = "ret";

			auto returnBlockSize = (int)state.currentTree.getProperty(InstructionPropertyIds::ReturnBlockSize, -1);

			if (returnBlockSize == -1)
			{
				auto shouldReturnPointer = p.type.isRef() || p.type.getType() == Types::ID::Pointer;

				line.operands.add(rm.loadIntoRegister(0, shouldReturnPointer ? RegisterType::Pointer : RegisterType::Value));
				line.flush();
			}
			else
			{
				state.registerManager.emitMultiLineCopy("return_block", rm.loadIntoRegister(0, RegisterType::Pointer), returnBlockSize);
				line.flush();
			}
		}
		else
		{
			state.processAllChildren(); // could still have destructors attached...
			state.emitSingleInstruction("ret");
		}

		return Result::ok();
	}

	static Result BinaryOp(State* state_)
	{
		auto& state = *state_;

		auto& rm = state.registerManager;

		state.processChildTree(0);
		state.processChildTree(1);

		TextLine line(&state);

		auto type = rm.getTypeForChild(0);
		auto opType = state[InstructionPropertyIds::OpType];

		line.addAnonymousReg(type, RegisterType::Value);
		line.instruction = TypeConverters::MirTypeAndToken2InstructionText(type, opType);
		line.addSelfAsValueOperand();
		line.addChildAsValueOperand(0);
		line.addChildAsValueOperand(1);
		line.flush();

		return Result::ok();
	}

	static Result VariableReference(State* state_)
	{
		auto& state = *state_;
		auto s = state.input.getSymbol(state[InstructionPropertyIds::Symbol]);

		auto type = TypeConverters::SymbolToMirVar(s).type;
		auto& rm = state.registerManager;

		auto mvn = TypeConverters::NamespacedIdentifier2MangledMirVar(s.id);
		if (state.input.nativeObjects.find(mvn) != state.input.nativeObjects.end())
		{
			// The import resolves to aligned storage inside the JIT module, not a serialized pointer.
			rm.registerCurrentTextOperand(mvn, MIR_T_P, RegisterType::Value);
			return Result::ok();
		}

		if (state.isParsingFunction())
		{
			for (auto& t : rm.localOperands)
			{
				if (t.text == mvn)
				{
					auto copy = t;
					copy.v = state.currentTree;
					rm.localOperands.add(copy);

					return Result::ok();
				}
			}

			for (auto& t : rm.globalOperands)
			{
				if (t.text == mvn)
				{
					auto copy = t;
					copy.v = state.currentTree;
					rm.globalOperands.add(copy);

					return Result::ok();
				}
			}

			auto isRef = s.typeInfo.isRef();

			rm.registerCurrentTextOperand(mvn, type, isRef ? RegisterType::Pointer : RegisterType::Value);
		}
		else
		{
			rm.registerCurrentTextOperand(mvn, type, RegisterType::Pointer);
		}

		return Result::ok();
	}

	static Result Immediate(State* state_)
	{
		auto& state = *state_;
		auto& rm = state.registerManager;

		auto v = state[InstructionPropertyIds::Value];
		auto id = Types::Helpers::getTypeFromStringValue(v);
#if HISE_MINIMAL_SNEX_RUNTIME
		if (!(bool)state.currentTree["PortableImmediateAudited"])
			state.recordPortabilityViolation("Immediate is missing typed provenance");
		if (state.currentTree.hasProperty("PortablePointerValue"))
		{
			auto pointer = reinterpret_cast<void*>((intptr_t)(int64)state.currentTree["PortablePointerValue"]);
			v = state.immediateOperand(VariableStorage(pointer));
			id = Types::ID::Pointer;
		}
#endif
		auto type = TypeConverters::Type2MirType(LoweringType(id, false, false));
		rm.registerCurrentTextOperand(v, type, RegisterType::Value);

		return Result::ok();
	}

	static Result Cast(State* state_)
	{
		auto& state = *state_;
		state.processChildTree(0);

		auto source = state.input.getType(state[InstructionPropertyIds::Source]).getMirType();
		auto target = state.input.getType(state[InstructionPropertyIds::Target]).getMirType();

		String x;

		if (source == MIR_T_I64 && target == MIR_T_F)	   x = "I2F";
		else if (source == MIR_T_F && target == MIR_T_I64) x = "F2I";
		else if (source == MIR_T_I64 && target == MIR_T_D) x = "I2D";
		else if (source == MIR_T_D && target == MIR_T_I64) x = "D2I";
		else if (source == MIR_T_D && target == MIR_T_F)   x = "D2F";
		else if (source == MIR_T_F && target == MIR_T_D)   x = "F2D";

		TextLine line(&state);

		line.addAnonymousReg(target, RegisterType::Value);
		line.instruction = x.toLowerCase();
		line.addSelfAsValueOperand();
		line.addChildAsValueOperand(0);
		line.flush();

		return Result::ok();
	}

	static Result Assignment(State* state_)
	{
		auto& state = *state_;

		if (state.isParsingClass() && !state.isParsingFunction())
		{
			// Skip class definitions (they are redundant)...
			return Result::ok();
		}

		auto& rm = state.registerManager;
		state.processChildTree(0);
		state.processChildTree(1);

		if (state.isParsingFunction())
		{
			auto opType = state[InstructionPropertyIds::AssignmentType];
			
            if(state.currentTree.hasProperty("NumBytesToCopy"))
            {
                auto s = rm.loadIntoRegister(0, RegisterType::Pointer);
                auto t = rm.loadIntoRegister(1, RegisterType::Pointer);
                
                auto numBytes = (int)state.currentTree.getProperty("NumBytesToCopy", 0);
                
                rm.emitMultiLineCopy(t, s, numBytes);
                
                return Result::ok();
            }
            
			TextLine l(&state);

            auto t = rm.getTypeForChild(0);
            
			if (state[InstructionPropertyIds::First] == "1")
			{
				auto vrt = rm.getRegisterTypeForChild(1);

				if (vrt == RegisterType::Pointer)
				{
					jassert(opType == "=");
					jassert(rm.getRegisterTypeForChild(1) == RegisterType::Pointer);

					auto name = rm.getOperandForChild(1, RegisterType::Pointer);

                    rm.registerCurrentTextOperand(name, t, RegisterType::Pointer);
                    l.localDef << "i64:" << name;

                    
					l.instruction = "mov";

					l.addSelfAsPointerOperand();
					l.addChildAsPointerOperand(0);
					l.appendComment("Add ref");
					l.flush();

					return Result::ok();
				}
                
                auto localVarName = rm.getOperandForChild(1, RegisterType::Raw);
                
                if(!state.functionManager.hasLocalVar(localVarName))
                {
                    l.localDef << TypeConverters::MirType2MirTextType(rm.getTypeForChild(1));
                    l.localDef << ":" << localVarName;
                    
                    state.functionManager.addLocalVarDefinition(localVarName);
                }
			}

			//l.addAnonymousReg(state, t, State::RegisterType::Value);

			l.instruction = TypeConverters::MirTypeAndToken2InstructionText(t, opType);

			l.addChildAsValueOperand(1);

			if (opType == "=")
				l.addChildAsValueOperand(0);
			else
			{
				l.addChildAsValueOperand(1);
				l.addChildAsValueOperand(0);
			}

			l.flush();
		}
		else
		{
            //state.dataManager.addGlobalData(s.id.toString(), state[InstructionPropertyIds::Type]);
            
			TextLine e(&state);
			e.instruction = "export";
			e.addOperands({ 1 }, { RegisterType::Raw });
			e.flush();
			TextLine l(&state);
			l.label = rm.getOperandForChild(1, RegisterType::Raw);
			l.instruction = TypeConverters::MirType2MirTextType(rm.getTypeForChild(1));
			l.addOperands({ 0 });
			l.appendComment("global def ");
			l.flush();
            
            auto id = l.label;
            auto type = Types::Helpers::getCppTypeName(TypeConverters::MirType2TypeId(rm.getTypeForChild(1)));
            
            state.dataManager.addGlobalData(id, type);
		}

		return Result::ok();
	}

	static Result Comparison(State* state_)
	{
		auto& state = *state_;

		auto& rm = state.registerManager;
		state.processChildTree(0);
		state.processChildTree(1);

		auto opType = state[InstructionPropertyIds::OpType];
		auto type = rm.getTypeForChild(0);

		TextLine l(&state);
		l.addAnonymousReg(MIR_T_I64, RegisterType::Value);
		l.instruction = TypeConverters::MirTypeAndToken2InstructionText(type, opType);

		l.addSelfAsValueOperand();
		l.addChildAsValueOperand(0);
		l.addChildAsValueOperand(1);
		l.flush();

		return Result::ok();
	}

	static Result TernaryOp(State* state_)
	{
		auto& state = *state_;
		auto& rm = state.registerManager;

		auto trueLabel = state.loopManager.makeLabel();
		auto falseLabel = state.loopManager.makeLabel();
		auto endLabel = state.loopManager.makeLabel();

		// emit the condition
		state.processChildTree(0);

		// jump to false if condition == 0
		TextLine jumpToFalse(&state);
		jumpToFalse.instruction = "bf";
		jumpToFalse.operands.add(falseLabel);
		jumpToFalse.addChildAsValueOperand(0);
		jumpToFalse.flush();

		// emit the true branch
		state.processChildTree(1);

		// A memory-backed scalar rvalue is not a reference result. In particular,
		// choosing between dyn.size() and an immediate must load both as values.
		const auto resultType = state.input.getType(state[InstructionPropertyIds::Type]).type;
		if (!resultType.isValid()) return Result::fail("Missing resolved ternary result type");
		auto registerType = resultType.isRef() || resultType.getType() == Types::ID::Pointer
			? RegisterType::Pointer : RegisterType::Value;
		auto type = TypeConverters::Type2MirType(resultType);

		TextLine tl(&state);
		tl.addAnonymousReg(type, registerType);
		tl.flush();

		TextLine movLine_t(&state);

		if (registerType == RegisterType::Value)
		{
			movLine_t.instruction = TypeConverters::MirTypeAndToken2InstructionText(type, "=");
			movLine_t.addSelfAsValueOperand();
			movLine_t.addChildAsValueOperand(1);
		}
		else
		{
			movLine_t.instruction = "mov";
			movLine_t.addOperands({ -1, 1 }, { registerType, registerType });
		}

		movLine_t.flush();
		state.emitSingleInstruction("jmp " + endLabel);

		// emit the false branch
		state.emitLabel(falseLabel);
		state.processChildTree(2);

		TextLine movLine_f(&state);

		if (registerType == RegisterType::Value)
		{
			movLine_f.instruction = TypeConverters::MirTypeAndToken2InstructionText(type, "=");
			movLine_f.addSelfAsValueOperand();
			movLine_f.addChildAsValueOperand(2);
		}
		else
		{
			movLine_f.instruction = "mov";
			movLine_f.addOperands({ -1, 2 }, { registerType, registerType });
		}

		movLine_f.flush();
		state.emitLabel(endLabel);

		return Result::ok();
	}

	static Result IfStatement(State* state_)
	{
		auto& state = *state_;
		auto hasFalseBranch = state.currentTree.getNumChildren() == 3;

		auto falseLabel = hasFalseBranch ? state.loopManager.makeLabel() : "";

		auto endLabel = state.loopManager.makeLabel();

		state.processChildTree(0);

		// jump to false if condition == 0
		TextLine jumpToFalse(&state);
		jumpToFalse.instruction = "bf";
		jumpToFalse.operands.add(hasFalseBranch ? falseLabel : endLabel);
		jumpToFalse.addChildAsValueOperand(0);
		jumpToFalse.flush();

		state.processChildTree(1);

		if (hasFalseBranch)
		{
			state.emitSingleInstruction("jmp " + endLabel);
			state.emitLabel(falseLabel);
			state.processChildTree(2);
		}

		state.emitLabel(endLabel);

		return Result::ok();
	}

	static Result Negation(State* state_)
	{
		auto& state = *state_;
		state.processChildTree(0);

		const auto type = state.registerManager.getTypeForChild(0);
		TextLine line(&state);

		switch (type)
		{
		case MIR_T_I64: line.instruction = "neg"; break;
		case MIR_T_F:   line.instruction = "fneg"; break;
		case MIR_T_D:   line.instruction = "dneg"; break;
		default:        return Result::fail("Negation requires a numeric operand");
		}

		line.addAnonymousReg(type, RegisterType::Value);
		line.addSelfAsValueOperand();
		line.addChildAsValueOperand(0);
		line.flush();

		return Result::ok();
	}

	static Result LogicalNot(State* state_)
	{
		auto& state = *state_;
		state.processChildTree(0);

		TextLine l(&state);
		l.addAnonymousReg(MIR_T_I64, RegisterType::Value);
		l.instruction = "eq";
		l.addSelfAsValueOperand();
		l.addChildAsValueOperand(0);
		l.addImmOperand(VariableStorage(0));
		l.flush();

		return Result::ok();
	}

	static Result WhileLoop(State* state_)
	{
		auto& state = *state_;
		String start_label, end_label, cond_label, post_label;

		int assignIndex = -1;
		int conditionIndex = 0;
		int bodyIndex = 1;
		int postOpIndex = -1;

		if (state[InstructionPropertyIds::LoopType] == "For")
		{
			assignIndex = 0;
			conditionIndex = 1;
			bodyIndex = 2;
			postOpIndex = 3;

			state.loopManager.pushLoopLabels(cond_label, end_label, post_label);
		}
		else
			state.loopManager.pushLoopLabels(cond_label, end_label, cond_label);

		if (assignIndex != -1)
			state.processChildTree(assignIndex);

		state.emitLabel(cond_label);
		state.processChildTree(conditionIndex);

		TextLine jumpToEnd(&state);
		jumpToEnd.instruction = "bf";
		jumpToEnd.operands.add(end_label);
		jumpToEnd.addChildAsValueOperand(conditionIndex);
		jumpToEnd.flush();

		state.processChildTree(bodyIndex);

		if (postOpIndex != -1)
		{
			state.emitLabel(post_label);
			state.processChildTree(postOpIndex);
		}

		state.emitSingleInstruction("jmp " + cond_label);
		state.emitLabel(end_label);

		state.loopManager.popLoopLabels();

		return Result::ok();
	}

	static Result Increment(State* state_)
	{
		auto& state = *state_;
		state.processChildTree(0);

		auto isPre = state[InstructionPropertyIds::IsPre] == "1";
		auto isDec = state[InstructionPropertyIds::IsDec] == "1";

		TextLine mov_l(&state);
		mov_l.addAnonymousReg(MIR_T_I64, RegisterType::Value);
		mov_l.instruction = "mov";
		mov_l.addSelfAsValueOperand();
		mov_l.addChildAsValueOperand(0);

		TextLine add_l(&state);
		add_l.instruction = "add";
		add_l.addChildAsValueOperand(0);
		add_l.addChildAsValueOperand(0);
		add_l.addImmOperand(VariableStorage(isDec ? -1 : 1));

		if (isPre)
		{
			add_l.flush();
			mov_l.flush();
		}
		else
		{
			mov_l.flush();
			add_l.flush();
		}

		return Result::ok();
	}

	static Result StatementBlock(State* state_)
	{
		auto& state = *state_;
		Array<LoweringSymbol> localSymbols;

		auto scopeId = NamespacedIdentifier::fromString(state[InstructionPropertyIds::ScopeId]);

		TypeConverters::forEachChild(state.currentTree, [&](const ValueTree& v)
		{
			if (v.getType() == InstructionIds::Assignment && v[InstructionPropertyIds::First].toString() == "1")
			{
				auto c = v.getChild(1);

				if (c.getType() == InstructionIds::VariableReference)
				{
					auto vSymbol = state.input.getSymbol(c[InstructionPropertyIds::Symbol].toString());

					if (vSymbol.id.getParent() == scopeId)
					{
						localSymbols.add(vSymbol);
					}
				}

			}

			return false;
		});

		state.processAllChildren();

		return Result::ok();
	}

	static Result ComplexTypeDefinition(State* state_)
	{
		auto& state = *state_;

		if (state.isParsingClass() && !state.isParsingFunction())
		{
			// Skip complex type definitions on the class level,
			// they are embedded into the init values already
			return Result::ok();
		}

		auto& rm = state.registerManager;
        
#if HISE_MINIMAL_SNEX_RUNTIME
		// These paths copy raw initializer bytes. Dynamic stack initialization instead
		// consumes typed expressions below, whose pointer emissions are audited individually.
		if (state.currentTree.hasProperty("InitValuesB64")
			&& (!state.isParsingFunction() || state.currentTree.getNumChildren() == 0))
		{
			if (!(bool)state.currentTree["PortableInitAudited"])
				state.recordPortabilityViolation("Initializer is missing typed provenance");
			auto violation = state.currentTree["PortableInitViolation"].toString();
			if (violation.isNotEmpty())
				state.recordPortabilityViolation(state[InstructionPropertyIds::Ids] + " " + violation);
		}
#endif

        // don't process child statements when not in a function
        // (because there is no global constructor functionality yet)
        if(state.isParsingFunction())
            state.processAllChildren();

		auto p = state.input.getType(state[InstructionPropertyIds::Type]);

		MirCodeGenerator cc(&state);

		if (p.type.isRef())
		{
			auto t = rm.getTypeForChild(0);

			TextLine l(&state);

			auto name = state[InstructionPropertyIds::Ids].upToLastOccurrenceOf(",", false, false);

			auto vn = TypeConverters::NamespacedIdentifier2MangledMirVar(NamespacedIdentifier::fromString(name));

			rm.registerCurrentTextOperand(vn, t, RegisterType::Pointer);

			if (!state.functionManager.hasLocalVar(vn))
			{
				l.localDef << "i64:" << vn;
				state.functionManager.addLocalVarDefinition(vn);
			}
			l.instruction = "mov";
			l.addSelfAsPointerOperand();
			l.addChildAsPointerOperand(0);
			l.flush();
		}
		else
		{
            auto ids = StringArray::fromTokens(state[InstructionPropertyIds::Ids], ",", "");
            
            ids.removeEmptyStrings();
            
            for(auto& id: ids)
            {
                if (!state.isParsingFunction())
                {
                    // global definition

                    LoweringSymbol s;
                    s.typeInfo = LoweringType(Types::ID::Pointer, true, false);
                    s.id =  NamespacedIdentifier::fromString(id.trim());

                    state.dataManager.addGlobalData(s.id.toString(), state[InstructionPropertyIds::Type]);
                    
                    MemoryBlock mb;
                    mb.fromBase64Encoding(state[InstructionPropertyIds::InitValuesB64]);

                    // MIR's ordinary data syntax emits one item per 8 bytes. A large
                    // uniform span can instead be materialized as one data item by the
                    // scanner, including nonzero and nested element patterns.
                    auto layout = state.dataManager.getDataObject(state[InstructionPropertyIds::Type]);
                    const int count = (int)layout.getProperty(InstructionPropertyIds::NumElements, 0);
                    const int logicalSize = (int)layout.getProperty("size", 0);
                    const int elementSize = count > 0 && logicalSize % count == 0 ? logicalSize / count : 0;
                    const auto* bytes = static_cast<const uint8*>(mb.getData());
                    constexpr int kCompactSpanThreshold = 100;
                    bool uniform = count >= kCompactSpanThreshold && elementSize > 0
                        && (size_t)logicalSize <= mb.getSize();

                    for (int i = 1; uniform && i < count; ++i)
                        uniform = std::memcmp(bytes, bytes + (size_t)i * elementSize, (size_t)elementSize) == 0;

                    if (uniform)
                    {
                        static const char hex[] = "0123456789abcdef";
                        String pattern("\"");
                        for (int i = 0; i < elementSize; ++i)
                        {
                            const auto byte = bytes[i];
                            pattern << "\\x" << hex[byte >> 4] << hex[byte & 15];
                        }
                        pattern << '"';

                        TextLine l(&state);
                        l.label = s.id.toString();
                        l.instruction = "repeat";
                        l.addRawOperand(String(elementSize));
                        l.addRawOperand(String(count));
                        l.addRawOperand(pattern);
                        l.flush();

                        // Initializer buffers can have up to seven padding bytes.
                        for (size_t i = (size_t)logicalSize; i < mb.getSize(); ++i)
                        {
                            TextLine padding(&state);
                            padding.instruction = "i8";
                            padding.addRawOperand(String((int)bytes[i]));
                            padding.flush();
                        }
                        continue;
                    }

                    int numQuadWords = (int)mb.getSize() / (int)sizeof(int64);

                    int64* d = reinterpret_cast<int64*>(mb.getData());

                    for (int i = 0; i < numQuadWords; i++)
                    {
                        TextLine l(&state);

                        if (i == 0)
                            l.label = s.id.toString();

                        l.instruction = "i64";
                        l.addRawOperand(String(d[i]));
                        l.flush();
                    }
                }
                else
                {
                    // stack definition
                    auto numBytes = (uint32)state[InstructionPropertyIds::NumBytes].getIntValue();
                    
                    auto name = NamespacedIdentifier::fromString(id.trim());
                    auto mn = TypeConverters::NamespacedIdentifier2MangledMirVar(name);

                    numBytes = rm.allocateStack(mn, numBytes, true);
                    auto hasDynamicInitialisation = state.currentTree.getNumChildren() != 0;

                    if (hasDynamicInitialisation)
                    {
                        if (!state.currentTree.hasProperty("InitValues"))
                        {
                            // Only one expression is supported at the moment...
                            jassert(state.currentTree.getNumChildren() == 1);
                            auto src = rm.loadIntoRegister(0, RegisterType::Pointer);
                            rm.emitMultiLineCopy(mn, src, numBytes);
                        }
                        else
                        {
                            auto entries = state.input.initialisers.find(state[InstructionPropertyIds::InitValues]);
                            if (entries == state.input.initialisers.end())
                                throw String("Missing lowering initializer descriptor");
                            for (const auto& entry : entries->second)
                            {
                                auto offset = entry.offset;
                                auto type = entry.type;
                                String value;
                                if (entry.expressionIndex >= 0)
                                    value = state.registerManager.loadIntoRegister(entry.expressionIndex, RegisterType::Value);
                                else
                                    value = state.immediateOperand(entry.value);

                                if (type == Types::ID::Integer)
                                    cc.mov(cc.deref<int>(mn, (int)offset), value);
                                else if (type == Types::ID::Float)
                                    cc.fmov(cc.deref<float>(mn, (int)offset), value);
                                else if (type == Types::ID::Double)
                                    cc.dmov(cc.deref<double>(mn, (int)offset), value);
                                else
                                    jassertfalse;
                            }
                        }
                    }
                    else
                    {
                        // static type copy with initialization values

                        MemoryBlock mb;
                        mb.fromBase64Encoding(state[InstructionPropertyIds::InitValuesB64]);

                        int numQuadWords = (int)mb.getSize() / (int)sizeof(int64);

                        int64* d = reinterpret_cast<int64*>(mb.getData());

                        auto p = mn;

                        for (int i = 0; i < numQuadWords; i++)
                        {
                            cc.mov(cc.deref<void*>(p, i * 8), String(d[i]));
                        }

                    }
                }
            }
            
			
		}



		return Result::ok();
	}

	static Result IndexAccess(State* state_)
	{
		auto& state = *state_;
		const auto idValue = state.currentTree[InstructionPropertyIds::RequestId];
		const auto rawId = (int64)idValue;
		const auto first = state.currentTree.getProperty(InstructionPropertyIds::First, 0);
		const auto rawFirst = (int64)first;
		if ((!idValue.isInt() && !idValue.isInt64()) || (!first.isInt() && !first.isInt64())
			|| rawFirst < 0 || rawFirst > 1 || rawId < 0 || rawId >= state.input.indexHelpers.size()
			|| state.currentTree.getNumChildren() != 2)
			return Result::fail("Invalid sampled index request reference");
		const auto id = (int)rawId;
		const auto& request = state.input.indexHelpers[id];
		const auto label = request.getMirLabel((unsigned int)id);
		if ((int)first == 1)
		{
			state.processChildTree(1);
			state.processChildTree(0);
		}
		else state.processAllChildren();
		auto type = state.input.getType(state[InstructionPropertyIds::ReturnType]).type;
		const bool frame = request.frameElements > 0;
		if (!type.isValid() || type.isRef() == request.isInterpolating()
			|| (request.isInterpolating() && type.getType() != (frame ? Types::ID::Pointer : request.elementScalar)))
			return Result::fail("Sampled index result disagrees with its operation type");
		TextLine call(&state, "inline");
		call.addRawOperand(label + "_call");
		call.addRawOperand(label);
		if (frame)
		{
			// Aggregate expressions normally leave a pointer to their temporary result.
			// The frame helper writes into that storage, avoiding a scalar return register
			// or changes to the caller's existing aggregate-value convention.
			auto output = state.registerManager.getAnonymousId(false);
			state.registerManager.allocateStack(output, request.elementSize, true);
			call.addRawOperand(output);
		}
		else
		{
			auto result = call.addAnonymousReg(TypeConverters::Type2MirType(type),
				request.isInterpolating() ? RegisterType::Value : RegisterType::Pointer);
			call.addRawOperand(result);
		}
		call.addChildAsPointerOperand(0);
		call.addChildAsPointerOperand(1);
		call.flush();
		return Result::ok();
	}

	static Result Subscript(State* state_)
	{
		auto& state = *state_;
		auto& rm = state.registerManager;

		auto type = state.input.getType(state[InstructionPropertyIds::ParentType], false).complexId.toString();

		
		state.processChildTree(0);
		state.processChildTree(1);

		auto t = state.input.getSymbol(state[InstructionPropertyIds::ElementType]);

		auto mir_t = TypeConverters::Type2MirType(t.typeInfo);
		auto tn = TypeConverters::Type2MirTextType(t.typeInfo);

		//mir_t = MIR_T_I64;

		String self, idx_reg;

		MirCodeGenerator cc(&state);

		if (type == "span")
		{
			TextLine l(&state);
            self = l.addAnonymousReg(mir_t, RegisterType::Pointer);
			l.instruction = "mov";
			l.addOperands({ -1, 0 }, { RegisterType::Pointer, RegisterType::Pointer });
			String comment;
			comment << "span " << self << " = " << rm.getOperandForChild(0, RegisterType::Raw) << "[" << rm.getOperandForChild(1, RegisterType::Raw) << "]";
			l.appendComment(comment);
			l.flush();
		}
		else if (type == "dyn" || type == "heap")
		{
            TextLine l(&state);
            self = l.addAnonymousReg(mir_t, RegisterType::Pointer);
			l.instruction = "mov";

			l.operands.add(self);
			l.operands.add("i64:8(" + rm.loadIntoRegister(0, RegisterType::Pointer) + ")");
			String comment;

			

			comment << "dyn " << self << " = " << rm.getOperandForChild(0, RegisterType::Raw) << "[" << rm.getOperandForChild(1, RegisterType::Raw) << "]";
			l.appendComment(comment);
			l.flush();
		}
		else
		{
			auto classType = state.input.getType(state[InstructionPropertyIds::ParentType], true).complexId.toString();

			// Both process-data types share the same channel block layout.
			auto inlinerType = type == "ProcessDataDyn" ? "ProcessData" : type;
			auto t = state.inlinerManager.emitInliner(inlinerType + "_subscript", classType, "operator[]", { state.registerManager.getOperandForChild(0, RegisterType::Pointer), 
																									  state.registerManager.getOperandForChild(0, RegisterType::Pointer),
																									  state.registerManager.getOperandForChild(1, RegisterType::Value) });

			state.registerManager.registerCurrentTextOperand(t.text, t.type, t.registerType);

			return Result::ok();
		}

		TextLine idx(&state);
		idx_reg = idx.addAnonymousReg(MIR_T_I64, RegisterType::Value, false);
		idx.instruction = "mov";
		idx.operands.add(idx_reg);
		idx.addChildAsValueOperand(1);
		idx.flush();

		TextLine scaleLine(&state);
		scaleLine.instruction = "mul";
		scaleLine.operands.add(idx_reg);
		scaleLine.operands.add(idx_reg);
		scaleLine.addImmOperand(state[InstructionPropertyIds::ElementSize].getIntValue());
		scaleLine.flush();

		TextLine offset_l(&state);
		offset_l.instruction = "add";
		offset_l.operands.add(self);
		offset_l.operands.add(self);
		offset_l.operands.add(idx_reg);
		offset_l.flush();


		return Result::ok();
		
	}

	static Result InternalProperty(State* state_)
	{
		return Result::ok();
	}

	static Result ControlFlowStatement(State* state_)
	{
		

		auto& state = *state_;
		auto command = state[InstructionPropertyIds::command];

		state.processAllChildren(); // could have destructors attached...

		TextLine l(&state);
		l.instruction = "jmp";
		l.operands.add(state.loopManager.getCurrentLabel(command));
		l.appendComment(command);
		l.flush();

		return Result::ok();
	}

	static Result Loop(State* state_)
	{
		

		auto& state = *state_;
		auto& rm = state.registerManager;

		MirCodeGenerator cc(state_);
		

		String startLabel, endLabel, continueLabel;

		auto loopType = state[InstructionPropertyIds::LoopType];

		

		state.loopManager.pushLoopLabels(startLabel, endLabel, continueLabel);
		
		// create iterator variable with pointer type
		auto iteratorSymbol = state.input.getSymbol(state[InstructionPropertyIds::Iterator]);

		if (loopType == "CustomObject")
		{
			auto cType = state.dataManager.getDataObject(state[InstructionPropertyIds::ObjectType]);

			if (cType.isValid())
			{
				for (const auto& c : cType)
				{
					if (c.getType() == InstructionPropertyIds::Method && c[InstructionPropertyIds::ID] == "begin")
					{
						auto p = state.input.getType(c[InstructionPropertyIds::ReturnType]);

						iteratorSymbol.typeInfo = p.type;
						break;
					}
				}
			}
		}

		auto type = TypeConverters::SymbolToMirVar(iteratorSymbol).type;
		auto mvn = TypeConverters::NamespacedIdentifier2MangledMirVar(iteratorSymbol.id);

		auto isRef = iteratorSymbol.typeInfo.isRef();
		auto elementSize = state[InstructionPropertyIds::ElementSize].getIntValue();
		const bool copyRecord = !isRef && type == MIR_T_P && loopType != "CustomObject";

		state.processChildTree(0);

		// An aggregate value iterator needs its own storage, not a pointer loaded from its first bytes.
		if (copyRecord)
			rm.allocateStack(mvn, elementSize, false);
		rm.registerCurrentTextOperand(mvn, type, isRef || copyRecord ? RegisterType::Pointer : RegisterType::Value);

		// If the iterator is not a reference, we'll create another register for the address
		String pointerReg = isRef ? mvn : state.registerManager.getAnonymousId(false);

		// Repeated inline expansions share the named iterator but not anonymous pointer registers.
		const bool declareIterator = !state.functionManager.hasLocalVar(mvn);
		if (declareIterator)
			state.functionManager.addLocalVarDefinition(mvn);

		TextLine loadIter(&state);
		if (!isRef || declareIterator)
			loadIter.localDef << "i64:" << pointerReg;
		loadIter.instruction = "mov";

		// create anonymous end address variable with pointer type
		String endReg = state.registerManager.getAnonymousId(false);

		if (loopType == "Span")
		{
			

			loadIter.operands.add(pointerReg);
			loadIter.addOperands({ 0 }, { RegisterType::Pointer });
			loadIter.flush();

			int byteSize = elementSize * state[InstructionPropertyIds::NumElements].getIntValue();

			TextLine ii(&state);
			ii.localDef << "i64:" << endReg;
			ii.instruction = "add";
			ii.operands.add(endReg);
			ii.operands.add(pointerReg);
			ii.addImmOperand(byteSize);
			ii.flush();
		}
		else if (loopType == "CustomObject")
		{
			auto objPtr = rm.loadIntoRegister(0, RegisterType::Pointer);

			auto className = state[InstructionPropertyIds::ObjectType];

			auto objectType = state.input.getType(className, true).complexId.toString();
			auto label = TypeConverters::TemplateString2MangledLabel(state.input.getType(className, false).complexId.toString());

			auto b = state.inlinerManager.emitInliner(label + "_begin_p", objectType, "begin", {objPtr});
			auto e = state.inlinerManager.emitInliner(label + "_size_i", objectType, "size", {objPtr});

			jassert(type == b.type);

			loadIter.operands.add(pointerReg);
			loadIter.operands.add(b.text);
			loadIter.appendComment("custom begin");
			loadIter.flush();

			TextLine ml(&state);
			ml.localDef << "i64:" << endReg;
			ml.instruction = "mul";
			ml.operands.add(endReg);
			ml.operands.add(e.text);
			ml.addImmOperand(elementSize);
			ml.flush();

			cc.add(endReg, endReg, pointerReg);
		}
		else
		{
			loadIter.operands.add(pointerReg);

			auto dynPtr = rm.loadIntoRegister(0, RegisterType::Pointer);

			String op("i64:8(" + dynPtr + ")");
			loadIter.operands.add(op);
			loadIter.flush();

			TextLine ii(&state);
			ii.localDef << "i64:" << endReg;
			ii.instruction = "mul";
			ii.operands.add(endReg);
			ii.operands.add("i32:4  (" + dynPtr + ")");
			ii.addImmOperand(elementSize);
			ii.flush();

			cc.add(endReg, endReg, pointerReg);
		}

		// emit start_loop label
		state.emitLabel(startLabel);

		// Check before loading a value iterator, including the empty and one-past-end cases.
		cc.bge(endLabel, pointerReg, endReg);

		if (copyRecord)
			rm.emitMultiLineCopy(mvn, pointerReg, elementSize);
		else if (!isRef)
		{
			auto tn = TypeConverters::MirType2MirTextType(type);

			// Load the value into the iterator variable
			// from the address in pointerReg
			TextLine loadCopy(&state);
			if (declareIterator)
				loadCopy.localDef << tn << ":" << mvn;
			loadCopy.instruction = TypeConverters::MirTypeAndToken2InstructionText(type, "=");
			loadCopy.operands.add(mvn);

			String ptrAddress;
			// SNEX ints occupy four bytes even though MIR arithmetic uses 64-bit registers.
			ptrAddress << (type == MIR_T_I64 && elementSize == 4 ? String("i32") : tn) << ":(" << pointerReg << ")";

			loadCopy.operands.add(ptrAddress);
			loadCopy.appendComment("iterator load");
			loadCopy.flush();
		}

		// emit body
		state.processChildTree(1);

        state.emitLabel(continueLabel);
        
		// bump address by element size after loop body
		cc.add(pointerReg, pointerReg, elementSize);
		cc.jmp(startLabel);

		// emit end_loop label
		cc.bind(endLabel);
		
		state.loopManager.popLoopLabels();

		return Result::ok();
	}

	static Result FunctionCall(State* state_)
	{
		auto& state = *state_;
		auto& rm = state.registerManager;
		state.processAllChildren();
		
		auto fullSig = state[InstructionPropertyIds::Signature];

		auto isBaseMethod = state.currentTree.hasProperty(InstructionPropertyIds::BaseObjectType);

		auto objectProperty = isBaseMethod ? InstructionPropertyIds::BaseObjectType :
										     InstructionPropertyIds::ObjectType;

		auto objectType = NamespacedIdentifier::fromString(state.currentTree.getProperty(objectProperty, "").toString());
		
		auto sig =  state.input.getFunction(fullSig);
		auto fid = state.functionManager.getIdForComplexTypeOverload(objectType, fullSig);

		if (state.functionManager.hasPrototype(objectType, sig))
		{
			auto protoType = state.functionManager.getPrototype(objectType, fullSig);

			TextLine l(&state);

			l.instruction = "inline";
			l.operands.add(protoType);
			l.operands.add(fid);

			String externalReturnPointer;
			String externalReturnBlock;

			if (sig.returnType.isValid())
			{
				auto returnBlockSize = (int)state.currentTree.getProperty(InstructionPropertyIds::ReturnBlockSize, -1);

				if (returnBlockSize == -1)
				{
					auto rrt = sig.returnType.isRef() ? RegisterType::Pointer : RegisterType::Value;
					l.addAnonymousReg(TypeConverters::Type2MirType(sig.returnType), rrt);
					l.operands.add(rm.getOperandForChild(-1, rrt));
				}
				else
				{
					MirCodeGenerator cc(state_);

					auto returnBlock = cc.alloca(returnBlockSize);

					TextLine movLine(state_, "mov");

					auto thisOp = movLine.addAnonymousReg(MIR_T_P, RegisterType::Value, true);
					
					movLine.addSelfAsValueOperand();
					movLine.addRawOperand(returnBlock);
					movLine.flush();

					// Imported native functions return a pointer to the descriptor. MIR block
					// results are only valid for local functions, not for imported calls.
					if (state.input.isExternalFunction(fullSig) ||
						state.input.isExternalFunction(sig.plainSignature))
					{
						externalReturnBlock = returnBlock;
						externalReturnPointer = l.addAnonymousReg(MIR_T_P, RegisterType::Value, false);
						l.operands.add(externalReturnPointer);
					}
					else
						l.operands.add(TypeConverters::StringOperand2ReturnBlock(thisOp, returnBlockSize));
				}
			}

			int argOffset = 0;

			auto callType = state[InstructionPropertyIds::CallType];

			if (callType.contains("MemberFunction"))
			{
				auto a = state.registerManager.loadIntoRegister(0, RegisterType::Pointer);

				if(state[InstructionPropertyIds::CallType] == ("BaseMemberFunction"))
				{
					MirCodeGenerator cc(state_);

					auto p = cc.newReg<void*>(a);

					auto offset = state[InstructionPropertyIds::BaseOffset].getIntValue();

					cc.setInlineComment("Adjust base class pointer");
					cc.add(p, a, offset);

					l.operands.add(p);
				}
				else
				{
					l.operands.add(a);
				}

				
				argOffset = 1;
			}

			if (!callType.contains("MemberFunction"))
			{
				auto object = state.input.getExternalObject(fullSig);

				if (object == nullptr)
					object = state.input.getExternalObject(sig.plainSignature);

				auto binding = state.input.runtimeCallbacks.find(fullSig);

				if (binding == state.input.runtimeCallbacks.end())
					binding = state.input.runtimeCallbacks.find(sig.plainSignature);

				if (binding != state.input.runtimeCallbacks.end())
					l.operands.add(binding->second.receiverLabel);
				else if (object != nullptr)
				{
					TextLine pointer(&state, "mov");
					pointer.addSelfOperand<void*>();
					pointer.addImmOperand(VariableStorage(object));
					l.operands.add(pointer.flush());
				}
			}

			for (int i = 0; i < sig.args.size(); i++)
			{
				auto isRef = sig.args[i].typeInfo.isRef();
				auto isComplexType = sig.args[i].typeInfo.getType() == Types::ID::Pointer;

				if (isComplexType && !isRef)
				{
					// Copy the resolved by-value object using its explicit complex argument identity.
					auto complexId = NamespacedIdentifier::fromString(sig.complexArgumentTypes[i]);
					auto numBytes = state.dataManager.getNumBytesRequired(complexId.getIdentifier());

					auto stackPtr = state.registerManager.getAnonymousId(false);

					numBytes = rm.allocateStack(stackPtr, (int)numBytes, false);
					auto source = rm.loadIntoRegister(i + argOffset, RegisterType::Pointer);
					rm.emitMultiLineCopy(stackPtr, source, (int)numBytes);
					l.operands.add(stackPtr);
				}
				else
				{
					if (isRef)
					{
						auto rt = rm.getRegisterTypeForChild(i + argOffset);
						auto tp = rm.getTypeForChild(i + argOffset);

						if (rt == RegisterType::Value && tp != MIR_T_P)
						{
							// We need to copy the value from the register to the stack


							auto mir_t = rm.getTypeForChild(i + argOffset);

							auto stackPtr = rm.getAnonymousId(false);

							rm.allocateStack(stackPtr, (int)Types::Helpers::getSizeForType(TypeConverters::MirType2TypeId(mir_t)), false);

							TextLine mv(&state);
							mv.instruction = TypeConverters::MirTypeAndToken2InstructionText(mir_t, "=");

							String dst;
							dst << TypeConverters::MirType2MirTextType(mir_t);
							dst << ":(" << stackPtr << ")";

							mv.operands.add(dst);
							mv.addChildAsValueOperand(i + argOffset);
							mv.appendComment("Move register to stack");
							mv.flush();
							
							auto registerToSpill = rm.getOperandForChild(i + argOffset, RegisterType::Value);

							for (auto& l : rm.localOperands)
							{
								if (l.text == registerToSpill)
								{
									// update the operands to use the stack pointer from now on...
									l.registerType = RegisterType::Pointer;
									l.stackPtr = stackPtr;
								}
							}

							l.operands.add(stackPtr);
						}
						else
						{
							if (tp == MIR_T_P)
							{
								// it's already loaded into a register
								auto a = rm.getOperandForChild(i + argOffset, RegisterType::Pointer);
								l.operands.add(a);
							}
							else
							{
								// make sure the adress is loaded into a register
								auto a = rm.loadIntoRegister(i + argOffset, RegisterType::Pointer);
								l.operands.add(a);
							}
						}
					}
					else
					{
						auto a = rm.loadIntoRegister(i + argOffset, RegisterType::Value);
						l.operands.add(a);
					}
				}
			}

			l.flush();

			if (externalReturnPointer.isNotEmpty())
				rm.emitMultiLineCopy(externalReturnBlock, externalReturnPointer,
					(int)state.currentTree.getProperty(InstructionPropertyIds::ReturnBlockSize));
		}
		else
		{
			auto p = state.input.getType(state[InstructionPropertyIds::ObjectType]);
			auto type = p.complexId.toString();

            if(type == "dyn<float>")
                type = "block";
            
			auto dataObject = state.dataManager.getDataObject(type);

			if (!dataObject.isValid())
				return Result::fail("Missing MIR data layout: " + type);

			auto funcData = sig.layout.createCopy();

			// This should only happen with unresolved functions
			jassert(!(bool)funcData["IsResolved"]);

			int numArgsAvailable = state.currentTree.getNumChildren();
			int numArgsDefined = funcData.getNumChildren();

			// all defaultable parameters should be resolved by the parser
			jassert(numArgsAvailable == numArgsDefined);

			for (int i = 0; i < jmin(numArgsAvailable, numArgsDefined); i++)
			{
				auto p = state.input.getType(funcData.getChild(i)[InstructionPropertyIds::Type].toString());
				auto t = p.type;
				auto isRef = t.isRef() || t.getType() == Types::ID::Pointer;
				auto registerType = isRef ? RegisterType::Pointer : RegisterType::Value;
				auto a = rm.loadIntoRegister(i, registerType);

				funcData.getChild(i).setProperty(InstructionPropertyIds::Operand, a, nullptr);
			}

			auto fidWithoutObject = state.functionManager.getIdForComplexTypeOverload({}, fullSig);

			if (auto il = state.inlinerManager.getInliner(fidWithoutObject))
			{
				TextLine c(&state);
				c.appendComment("Inlined function " + fidWithoutObject);
				c.flush();

				funcData.setProperty(InstructionPropertyIds::Signature, fullSig, nullptr);

				auto returnReg = il(&state, dataObject, funcData);

				if (returnReg.text.isNotEmpty())
				{
					rm.registerCurrentTextOperand(returnReg.text, returnReg.type, returnReg.registerType);
				}

				state.emitLabel(state.loopManager.makeLabel(), "End of inlined function " + fid);

				return Result::ok();
			}
			else
			{
				throw String("inliner for " + fid + " not found");
			}
		}

		return Result::ok();
	};

	static Result ClassStatement(State* state_)
	{
		auto& state = *state_;
		auto members = StringArray::fromTokens(state[InstructionPropertyIds::MemberInfo], "$", "");

		Array<MemberInfo> memberInfo;

		for (const auto& m : members)
		{
			

			auto symbol = state.input.getSymbol(m);

			auto v1 = TypeConverters::NamespacedIdentifier2MangledMirVar(symbol.id);
			auto v2 = TypeConverters::Type2MirType(symbol.typeInfo);
			auto v3 = m.fromFirstOccurrenceOf("(", false, false).getIntValue();

            memberInfo.add(MemberInfo(v1, v2, v3));
		}

		auto x = NamespacedIdentifier::fromString(state[InstructionPropertyIds::Type]);
		
		state.dataManager.startClass(x, std::move(memberInfo));
		state.processAllChildren();
		state.dataManager.endClass();
		
		// Nothing to do for now, maybe we need to parse the functions, yo...
		return Result::ok();
	}

	static Result Dot(State* state_)
	{
		auto& state = *state_;
		auto& rm = state.registerManager;

        auto isInlinedThis = [](const ValueTree& v)
        {
            return v.getType() == Identifier("InlinedParameter") &&
                   v[InstructionPropertyIds::Symbol].toString().contains(" this");
        };
        
        if(isInlinedThis(state.getCurrentChild(0)) &&
           state.getCurrentChild(1).getType() == Identifier("Dot") &&
           isInlinedThis(state.getCurrentChild(1).getChild(0)))
        {
            state.processChildTree(1);
            
            auto op = state.registerManager.getTextOperandForValueTree(state.getCurrentChild(1));
            
            state.registerManager.registerCurrentTextOperand(op.text, op.type, op.registerType);
            
            return Result::ok();
        }
        
		state.processChildTree(0);

		auto memberSymbol = state.input.getSymbol(state.getCurrentChild(1)[InstructionPropertyIds::Symbol].toString());

		auto classId = state.input.getType(state[InstructionPropertyIds::ObjectType]).complexId.toString();
		auto memberId = memberSymbol.id.getIdentifier().toString();
		auto memberType = TypeConverters::Symbol2MirTextSymbol(memberSymbol);

        const auto& members = state.dataManager.getClassType(classId);
        
		for (const auto& m : members)
		{
			if (m.id == memberId)
			{
                auto ptr = rm.loadIntoRegister(0, RegisterType::Pointer);

				String p;

				TextLine offset(&state);
				offset.instruction = "add";
				offset.operands.add(ptr);
				offset.operands.add(ptr);
				offset.addImmOperand((int)m.offset);
				offset.appendComment(classId + "." + m.id);
				offset.flush();

				rm.registerCurrentTextOperand(ptr, m.type, RegisterType::Pointer);
				break;
			}
		}

		return Result::ok();
	}

	static Result ThisPointer(State* state_)
	{
		auto& state = *state_;
        
        if(auto it = state.loopManager.getInlinedThis())
        {
            state.registerManager.registerCurrentTextOperand(it.text, it.type, it.registerType);
        }
        else
        {
            state.registerManager.registerCurrentTextOperand("_this_", MIR_T_P, RegisterType::Value);
        }
        
		

		return Result::ok();
	}

	static Result PointerAccess(State* state_)
	{
		auto& state = *state_;
		auto& rm = state.registerManager;
		state.processChildTree(0);

		auto n = rm.getOperandForChild(0, RegisterType::Raw);
		rm.registerCurrentTextOperand(n, MIR_T_P, RegisterType::Value);

		return Result::ok();
	}

	static Result TemplatedFunction(State* state)
	{
		state->processAllChildren();
		return Result::ok();
	}

	static Result TemplateDefinition(State* state)
	{
		state->processAllChildren();
		return Result::ok();
	}

	static Result AnonymousBlock(State* state)
	{
		state->processAllChildren();
		return Result::ok();
	}

	static Result Noop(State* state)
	{
		return Result::ok();
	}

	static Result InlinedFunction(State* state_)
	{
		auto& state = *state_;

		String il;

		auto returnType = state.input.getType(state[InstructionPropertyIds::ReturnType]).type;

		

		if (returnType.isValid())
		{
			auto mir_t = TypeConverters::Type2MirType(returnType);
			auto rt = returnType.isRef() ? RegisterType::Pointer : RegisterType::Value;

			TextLine ml(state_);
			ml.addAnonymousReg(mir_t, rt);
			ml.flush();

			auto name = state.registerManager.getOperandForChild(-1, rt);
			state.loopManager.pushInlineFunction(il, mir_t, rt, name);
		}
		else
		{
			state.loopManager.pushInlineFunction(il);
		}

		

		state.processAllChildren();

		state.emitLabel(il);
		state.loopManager.popInlineFunction();

		return Result::ok();
	}

	static Result InlinedArgument(State* state_)
	{
		auto& state = *state_;
		
		auto n = state[InstructionPropertyIds::ParameterName];

		state.processChildTree(0);

		auto& rm = state.registerManager;
		auto t = rm.getTextOperandForValueTree(state.getCurrentChild(0));

		if (auto numBytes = (int)state.currentTree.getProperty("NumBytesToCopy", 0); numBytes > 0)
		{
			// By-value complex arguments need their own storage, just like ordinary calls.
			auto stackPtr = rm.getAnonymousId(false);
			rm.allocateStack(stackPtr, numBytes, false);
			rm.emitMultiLineCopy(stackPtr, rm.loadIntoRegister(0, RegisterType::Pointer), numBytes);
			t.text = stackPtr;
			t.registerType = RegisterType::Pointer;
			t.type = MIR_T_I64;
		}

		state.loopManager.addInlinedArgument(n, t);

		return Result::ok();
	}

	static Result InlinedParameter(State* state_)
	{
		
		auto& state = *state_;

		auto arg = state[InstructionPropertyIds::Symbol];
		auto p = state.loopManager.getInlinedParameter(arg);

        state.registerManager.registerCurrentTextOperand(p.text, p.type, p.registerType);

		return Result::ok();
	}

	static Result InlinedReturnValue(State* state_)
	{
		auto& state = *state_;

		// Return nodes can carry destructor calls after the return expression.
		state.processAllChildren();

		state.loopManager.emitInlinedReturn(state_);

		return Result::ok();
	}

	static Result MemoryReference(State* state_)
	{
		auto& state = *state_;

		state.processChildTree(0);

		TextLine l(&state, "mov");
		l.addSelfOperand<void*>(true); l.addChildAsPointerOperand(0);
		auto x = l.flush();

		TextLine a(&state, "add");
		a.addRawOperand(x); a.addRawOperand(x); a.addImmOperand(state[InstructionPropertyIds::Offset].getIntValue());
		a.flush();

		return Result::ok();
	}

	

	static Result VectorOp(State* state_)
	{
		MirCodeGenerator cc(state_);

		auto& state = *state_;
		state.processAllChildren();

		auto fullSig = TypeConverters::VectorOp2Signature(state.currentTree);
		auto sig = state.input.getFunction(fullSig);
		auto fid = state.functionManager.getIdForComplexTypeOverload({}, fullSig);

		

		jassert(state.functionManager.hasPrototype({}, sig));

		auto protoType = state.functionManager.getPrototype({}, fullSig);

		

		auto dst = state.registerManager.getOperandForChild(1, RegisterType::Pointer);

		auto isSpanTarget = state.currentTree.hasProperty(InstructionPropertyIds::NumElements);

		if (isSpanTarget)
		{
			auto blockData = cc.alloca(16);
			cc.mov(cc.deref<void*>(blockData, 8), dst);
			cc.mov(cc.deref<int>(blockData, 4), state[InstructionPropertyIds::NumElements]);
			dst = blockData;
		}

		auto isScalar = state[InstructionPropertyIds::Scalar] == "1";

		auto src = state.registerManager.getOperandForChild(0, isScalar ? 
															   RegisterType::Value : 
															   RegisterType::Pointer);

		if (!isScalar && isSpanTarget)
		{
			auto blockData = cc.alloca(16);
			cc.mov(cc.deref<void*>(blockData, 8), src);
			cc.mov(cc.deref<int>(blockData, 4), state[InstructionPropertyIds::NumElements]);
			src = blockData;
		}

		cc.call<void*>({}, fullSig, { dst, src });

		return Result::ok();
	}


};

}
}
