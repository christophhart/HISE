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
namespace mir {
using namespace juce;
using namespace hise;


[[maybe_unused]] static void mirError(MIR_error_type_t error_type, const char* format, ...)
{
	DBG(format);
	jassertfalse;
	throw String(format);
}

struct MirHelpers
{
	static Types::ID getTypeFromMirEnum(int t)
	{
		if (t == MIR_T_I64 || t == MIR_T_U64)
		{
			return Types::ID::Integer;
		}
		if (t == MIR_T_F)
		{
			return Types::ID::Float;
		}
		if (t == MIR_T_D)
		{
			return Types::ID::Double;
		}
		if (t == MIR_T_P)
		{
			return Types::ID::Pointer;
		}
        
        return Types::ID::Void;
	}
};

/** Mutable only while held by MirCompiler. No instance pointer or live native object belongs here. */
struct CompiledProgram
{
	CompiledProgram();
	~CompiledProgram() { MIR_finish(ctx); }

	MIR_context* ctx;
	Array<MIR_module*> modules;
	Array<NamespacedIdentifier> allFunctions;
	std::map<String, FunctionData> functions;
	std::map<String, void*> lifecycleFunctions;
	std::map<String, LoweringFunction> rootFunctions;
	Array<jit::FunctionCollectionBase::NativeRoot> schedule;
	RootLayout layout;
	ValueTree globalData;
	scriptnode::StaticNodeProperties nodePropertiesFromAst;
	bool hasTypedProvenance = false;
	bool eligible = false;
	bool stableImports = true;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompiledProgram);
};

struct MirFunctionCollection : public jit::FunctionCollectionBase
{
	explicit MirFunctionCollection(std::shared_ptr<const CompiledProgram> owner) : program(std::move(owner)) {}
	~MirFunctionCollection() override { destroyNativeRoots(); }

	std::shared_ptr<const CompiledProgram> program;
	void* instance = nullptr;

	Result instantiate(Ptr& destination) const override
	{
		return instantiateProgram(program, destination);
	}

	static Result instantiateProgram(const std::shared_ptr<const CompiledProgram>& program, Ptr& destination)
	{
		if (!program->eligible)
			return Result::fail("MIR program requires exclusive execution");

		auto* next = new MirFunctionCollection(program);
		Ptr owner(next);
		next->instance = next->initialiseStorage(program->layout);
		for (const auto& entry : program->functions)
		{
			auto bound = next->functionMap.emplace(entry).first;
			bound->second.object = next->instance;
		}
		auto result = next->initialiseNativeRoots(program->schedule);
		if (result.wasOk())
			destination = std::move(owner);
		return result;
	}

	void initialiseScriptnodeFunctions(SnexCallableObjectBase::FunctionCollection& fc,
	                                   CallbackSafety* safety = nullptr) override;

	FunctionData getFunction(const NamespacedIdentifier& functionId) override;

	FunctionData resolveLifecycleBody(const String& receiver, const NamespacedIdentifier& id) override
	{
		LoweringFunction body;
		body.id = id;
		body.returnType = LoweringType(Types::ID::Void);
		auto label = body.toMirLabel(NamespacedIdentifier::fromString(receiver));
		FunctionData result;
		if (auto it = program->lifecycleFunctions.find(label); it != program->lifecycleFunctions.end())
		{
			result.function = it->second;
			result.object = instance;
		}
		return result;
	}

	virtual VariableStorage getVariable(const Identifier& id) const override
	{
		for (auto& a : dataIds)
		{
			if (a.id.toString() == id.toString())
			{
				switch (a.typeInfo.getType())
				{
				case Types::ID::Integer:	return VariableStorage(getData<int>(id.toString()));
				case Types::ID::Float:		return VariableStorage(getData<float>(id.toString()));
				case Types::ID::Double:		return VariableStorage(getData<double>(id.toString()));
				default: jassertfalse;		return VariableStorage();
				}
			}
		}

		return VariableStorage();
	}

	void* getVariablePtr(const Identifier& id) const override
	{
		return dataItems[id.toString()];
	}

	RootStorage getRootStorage(const Identifier& id) const override
	{
		auto name = id.toString();
		if (!dataItems.contains(name) || !dataSizes.contains(name))
			return {};

		for (auto data : program->globalData)
		{
			if (data["ObjectId"].toString() == name)
			{
				auto type = data.hasType(Identifier("NativeType"))
					? data["type"].toString() : data["ID"].toString();
				return { dataItems[name], dataSizes[name], type };
			}
		}

		return {};
	}

	size_t getMainObjectSize() const override
	{
		jassertfalse;
		return 0;
	}

	String dumpTable() override
	{
		return {};
	}

	Array<NamespacedIdentifier> getFunctionIds() const override
	{
		Array<NamespacedIdentifier> ids;
		for (const auto& id : program->allFunctions)
			if (!SnexCallableObjectBase::FunctionCollection::isCableFunction(id.toString())) ids.add(id);
		return ids;
	}

	virtual Array<jit::Symbol> getAllVariables() const
	{
		return dataIds;
	}

	template <typename T> T getData(const String& dataId, size_t byteOffset = 0) const
	{
		if (dataItems.contains(dataId))
		{
			auto bytePtr = reinterpret_cast<uint8*>(dataItems[dataId]);
			bytePtr += byteOffset;

			return *reinterpret_cast<T*>(bytePtr);
		}

		jassertfalse;
		return T();
	}

	ValueTree getDataLayout(int dataIndex) const override
	{
		auto c = program->globalData.getChild(dataIndex);

		if (c.isValid())
		{
			return fillLayoutWithData(c["ObjectId"].toString(), c);
		}

		return {};
	}

	ValueTree fillLayoutWithData(const String& dataId, const ValueTree& valueData) const;

	void fillRecursive(ValueTree& copy, const String& dataId, size_t offset) const;

	Array<Symbol> dataIds;

	// Keep previously published addresses stable if the compiler appends another module.
	OwnedArray<MemoryBlock> instanceBlocks;

	void* initialiseStorage(const RootLayout& layout)
	{
		const size_t bytes = std::max<size_t>(1, layout.initialBytes.getSize());
		const auto alignment = layout.alignment;
		if (alignment == 0 || bytes > std::numeric_limits<size_t>::max() - (alignment - 1))
			throw String("Invalid MIR root storage size");

		auto block = instanceBlocks.add(new MemoryBlock(bytes + alignment - 1, true));
		auto base = static_cast<uint8*>(block->getData());
		auto remainder = reinterpret_cast<uintptr_t>(base) % alignment;
		if (remainder != 0)
			base += alignment - remainder;

		if (layout.initialBytes.getSize() != 0)
			std::memcpy(base, layout.initialBytes.getData(), layout.initialBytes.getSize());
		for (const auto& pair : layout.entries)
		{
			const auto& entry = pair.second;
			dataItems.set(entry.id, base + entry.offset);
			dataSizes.set(entry.id, std::max<size_t>(1, entry.size));
			auto type = entry.type == "int" ? Types::ID::Integer : entry.type == "float" ? Types::ID::Float
			          : entry.type == "double" ? Types::ID::Double : Types::ID::Pointer;
			dataIds.add(Symbol(NamespacedIdentifier::fromString(entry.id), TypeInfo(type, false, false)));
		}
		return base;
	}

	HashMap<String, void*> dataItems;
	HashMap<String, size_t> dataSizes;

	std::map<String, FunctionData> functionMap;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MirFunctionCollection);
};

CompiledProgram::CompiledProgram()
{
	ctx = MIR_init();
#if JUCE_WINDOWS // don't want to bother...
	MIR_set_error_func(ctx, mirError);
#endif
}


void MirFunctionCollection::initialiseScriptnodeFunctions(SnexCallableObjectBase::FunctionCollection& fc,
                                                         CallbackSafety* safety)
{
	fc.nodeProperties = program->nodePropertiesFromAst;

	using CB = SnexCallableObjectBase::FunctionCollection::CallbackSlot;

	auto mirlabel2fc = [](const String& id, int numArgs)
	{
		if (numArgs == 2 && id == "setExternalData") return CB::setExternalData;
		if (numArgs == 1 && id == "handleHiseEvent") return CB::handleHiseEvent;
		if (numArgs == 1 && id == "handleModulation") return CB::handleModulation;
		if (numArgs == 1 && id == "prepare") return CB::prepare;
		if (numArgs == 0 && id == "reset") return CB::reset;

		return CB::unknown;
	};

	for (const auto& f : functionMap)
	{
		auto pIndex = ScriptnodeCallbacks::getParameterCallbackIndex(f.first);
		auto c = mirlabel2fc(f.first, f.second.args.size());
		String unsafePath;
		for (const auto& entry : program->rootFunctions)
			if (entry.first.upToLastOccurrenceOf("_", false, false) == f.first)
			{
				const auto method = entry.second.id.getIdentifier().toString();
				const auto& descriptor = entry.second;
				unsafePath = descriptor.unsafeCallPath;
				const auto type = descriptor.complexArgumentTypes.isEmpty()
				                      ? String() : descriptor.complexArgumentTypes[0].removeCharacters(" ");
				if (fc.isCableFunction(method))
				{
					bool bind = method.startsWith("snexCableBind");
					bool valid = descriptor.returnType.getType() == Types::ID::Void && descriptor.args.size() == 1 &&
					             (bind ? type == "CableBinding" : descriptor.args[0].typeInfo.getType() == Types::ID::Double &&
					              !descriptor.args[0].typeInfo.isRef());
					fc.addCableFunction(method, f.second.object, f.second.function, valid);
					if (safety && safety->unsafeParameter.isEmpty()) safety->unsafeParameter = unsafePath;
				}
				else if (method == "prepare" && type == "PrepareSpecs") c = CB::prepare;
				else if (method == "handleHiseEvent" && type == "HiseEvent") c = CB::handleHiseEvent;
				else if (method == "handleModulation" && descriptor.args.size() == 1 &&
				         descriptor.args[0].typeInfo.getType() == Types::ID::Double &&
				         descriptor.args[0].typeInfo.isRef()) c = CB::handleModulation;
				else if (method == "setExternalData" && type == "ExternalData" &&
				         descriptor.args.size() == 2 &&
				         descriptor.args[1].typeInfo.getType() == Types::ID::Integer) c = CB::setExternalData;
				else if (method == "connectToRuntimeTarget" && descriptor.args.size() == 2 &&
				         descriptor.returnType.getType() == Types::ID::Void &&
				         descriptor.args[0].typeInfo.getType() == Types::ID::Integer &&
				         !descriptor.args[0].typeInfo.isRef() && descriptor.complexArgumentTypes.size() == 2 &&
				         descriptor.complexArgumentTypes[1] == "runtime_target::connection")
					c = CB::connectToRuntimeTarget;
				else if (method == "process" && descriptor.args.size() == 1)
				{
					if (type == "ProcessData<1>") c = CB::process1;
					else if (type == "ProcessData<2>") c = CB::process2;
					else if (type == "ProcessDataDyn") c = CB::processDyn;
				}
				else if (method == "processFrame" && descriptor.args.size() == 1)
				{
					if (type == "span<float,1>") c = CB::processFrame1;
					else if (type == "span<float,2>") c = CB::processFrame2;
					else if (type == "dyn<float>") c = CB::processFrameDyn;
				}
				break;
			}

		if (pIndex != -1)
		{
			fc.parameterFunctions.push_back({ pIndex, f.second.object, f.second.function });
			if (safety != nullptr && safety->unsafeParameter.isEmpty())
				safety->unsafeParameter = unsafePath;
		}
		else if (c != CB::unknown)
		{
			fc.functions[(int)c] = { f.second.object, f.second.function };
			if (safety != nullptr)
				safety->paths[(int)c] = unsafePath;
		}
	}
}

snex::jit::FunctionData MirFunctionCollection::getFunction(const NamespacedIdentifier& functionId)
{
	auto functionName = TypeConverters::NamespacedIdentifier2MangledMirVar(functionId);

	if (auto it = functionMap.find(functionName); it != functionMap.end())
		return it->second;

	const LoweringFunction* match = nullptr;
	String label;
	for (const auto& entry : program->rootFunctions)
		if (TypeConverters::NamespacedIdentifier2MangledMirVar(entry.second.id) == functionName)
		{
			if (match != nullptr)
				return {}; // An overloaded source name needs a typed lookup.
			match = &entry.second;
			label = entry.first.upToLastOccurrenceOf("_", false, false);
		}

	if (match != nullptr)
		if (auto it = functionMap.find(label); it != functionMap.end())
			return it->second;

	return {};
}

void MirFunctionCollection::fillRecursive(ValueTree& d, const String& dataId, size_t offset) const
{
	if (d.getType() == Identifier("NativeType"))
	{
		auto type = Types::Helpers::getTypeFromTypeName(d["type"].toString());

		if (type == Types::ID::Integer)
			d.setProperty("Value", getData<int>(dataId, offset), nullptr);
		if (type == Types::ID::Float)
			d.setProperty("Value", getData<float>(dataId, offset), nullptr);
		if (type == Types::ID::Double)
			d.setProperty("Value", getData<double>(dataId, offset), nullptr);

		return;
	}

	for (int i = 0; i < d.getNumChildren(); i++)
	{
		auto m = d.getChild(i);

		if (m.getType() == Identifier("TemplateParameter") ||
			m.getType() == Identifier("Method"))
		{
			d.removeChild(i--, nullptr);
		}
	}

	auto bytePtr = reinterpret_cast<uint8*>(dataItems[dataId]);
	bytePtr += offset;

	for (auto m : d)
	{
		auto o = (size_t)(int)m["offset"];

		auto type = jit::TypeParserBase(m["type"].toString()).getTypeInfo().getType();





		if (type == Types::ID::Integer)
			m.setProperty("Value", getData<int>(dataId, offset + o), nullptr);
		if (type == Types::ID::Float)
			m.setProperty("Value", getData<float>(dataId, offset + o), nullptr);
		if (type == Types::ID::Double)
			m.setProperty("Value", getData<double>(dataId, offset + o), nullptr);
		if (type == Types::ID::Pointer)
		{
			auto dl = m.getChildWithName("DataLayout");

			if (dl.isValid())
			{
				fillRecursive(dl, dataId, offset + o);
			}
			else
			{
				auto p = reinterpret_cast<uint64>(getData<void*>(dataId, offset + o));

				auto hexPtr = "0x" + String::toHexString(p);

				m.setProperty("Value", hexPtr, nullptr);
			}
		}

		m.setProperty("address", "0x" + String::toHexString(reinterpret_cast<uint64>(bytePtr) + o), nullptr);
	}
}

ValueTree MirFunctionCollection::fillLayoutWithData(const String& dataId, const ValueTree& valueData) const
{
	auto copy = valueData.createCopy();

	fillRecursive(copy, dataId, 0);

	return copy;
}



MirCompiler::MirCompiler(jit::GlobalScope& m):
	memory(m), program(std::make_shared<CompiledProgram>()), r(Result::fail("nothing compiled"))
{
}

LoweringInput MirCompiler::createLoweringInput(const ValueTree& ast, const Array<ValueTree>& layouts,
	const Array<StaticFunctionPointer>& functions)
{
	return CompilerLoweringAdapter::createInput(ast, layouts, functions);
}

scriptnode::StaticNodeProperties MirCompiler::parseNodeProperties(const ValueTree& ast)
{
	scriptnode::StaticNodeProperties np;

	std::map<Identifier, int> internalProperties;

	for (auto c : ast)
	{
		if (c.getType() == Identifier("Function"))
		{
			auto sig = c["Signature"].toString();

			if (sig.startsWith("static const int"))
			{
				auto id = sig.fromFirstOccurrenceOf("static const int", false, false)
				             .upToFirstOccurrenceOf("(", false, false).trim();

				int value = (int)c.getChild(0).getChildWithName("ReturnStatement").getChild(0)["Value"];

				if(id == "isModNode") np.isModNode = value;
				if(id == "isPolyphonic") np.isPolyphonic = value;
				if(id == "hasTail") np.hasTail = value;
				if(id == "isSuspendedOnSilence") np.isSuspendedOnSilence = value;
				if(id == "getFixChannelAmount") np.getFixChannelAmount = value;
				if(id == "isProcessingHiseEvent") np.isProcessingHiseEvent = value;
				if(id == "isNormalisedModulation") np.isNormalisedModulation = value;
			}
		}

		if (c.getType() == Identifier("InternalProperty"))
		{
			internalProperties[c["ID"].toString()] = (int)c["Value"];
		}
	}

	ExternalData::forEachType([&](ExternalData::DataType dt)
	{
		auto id = ExternalData::getNumIdentifier(dt);

		if (internalProperties.find(id) != internalProperties.end())
			np.externalDataSlots[(int)dt] = internalProperties[id];
	});

	return np;
}

snex::jit::FunctionCollectionBase* MirCompiler::compileMirCode(const ValueTree& ast)
{
	if (!program)
	{
		r = Result::fail("MIR program already published");
		return nullptr;
	}
	if (currentFunctionClass == nullptr)
	{
		currentFunctionClass = new MirFunctionCollection(program);
		program->nodePropertiesFromAst = parseNodeProperties(ast);
	}

	const bool previousModulesTyped = program->modules.isEmpty() || program->hasTypedProvenance;
	UriErrorLogger::SimpleProfiler lowering("MIR lowering");
	auto input = CompilerLoweringAdapter::createInput(ast, dataLayout, currentFunctions);
	MirBuilder b(input);
    
	r = b.parse();

	if (r.wasOk())
	{
		auto code = b.getMirText();
		lowering.flush();
		auto ok = compileModule(code, &b.getRootLayout());
        
		if (ok == nullptr)
			return nullptr;
		for (const auto& entry : b.getRootFunctionIndex().getRootFunctions())
			program->rootFunctions.emplace(entry);
		program->globalData = b.getGlobalData();
		program->hasTypedProvenance = previousModulesTyped;
		program->layout = b.getRootLayout();
        
        return ok;
	}

	return nullptr;
}

Result MirCompiler::initialise(const Array<jit::FunctionCollectionBase::NativeRoot>& schedule,
                               jit::FunctionCollectionBase::InitialState* initial)
{
	if (!program || !getFunctionClass())
		return Result::fail("Missing unpublished MIR program");

	auto result = getFunctionClass()->initialiseNativeRoots(schedule, initial);
	const bool bound = std::any_of(schedule.begin(), schedule.end(), [](const auto& step)
	{
		return step.boundPlacement;
	});
	if (result.wasOk() && program->hasTypedProvenance && program->modules.size() == 1 &&
	    program->layout.shareable && program->stableImports && !bound && !memory.projectNodes)
	{
		program->schedule = schedule;
		program->eligible = true;
	}
	// Only const references from collections remain after publication.
	program.reset();
	return result;
}

snex::mir::MirFunctionCollection* MirCompiler::getFunctionClass()
{
	return dynamic_cast<MirFunctionCollection*>(currentFunctionClass.get());
}



void MirCompiler::setLibraryFunctions(const Array<StaticFunctionPointer>& functionMap)
{
    currentFunctions.clearQuick();
    
	currentFunctions.addArray(functionMap);
}

snex::jit::FunctionCollectionBase* MirCompiler::compileMirCode(const String& code)
{
    if (SyntaxTreeExtractor::isBase64Tree(code))
	{
		auto v = SyntaxTreeExtractor::getSyntaxTree(code);
		return compileMirCode(v);
	}

	return compileModule(code, nullptr);
}

snex::jit::FunctionCollectionBase* MirCompiler::compileModule(const String& code, const RootLayout* layout)
{
	if (!program)
	{
		r = Result::fail("MIR program already published");
		return nullptr;
	}
	if (currentFunctionClass == nullptr)
		currentFunctionClass = new MirFunctionCollection(program);

	// Raw MIR text has no typed provenance. Only the AST entry point can certify its lowering.
	program->hasTypedProvenance = false;
	assembly = code;

	r = Result::ok();

	try
	{
        File fs;
        
		auto ctx = program->ctx;
		const bool generated = layout != nullptr;
		auto instance = generated ? getFunctionClass()->initialiseStorage(*layout) : nullptr;
		getFunctionClass()->instance = instance;

		{
			UriErrorLogger::SimpleProfiler scan("MIR scanning");
			MIR_scan_string(ctx, code.getCharPointer().getAddress());
		}

		if (auto m = DLIST_TAIL(MIR_module_t, *MIR_get_module_list(ctx)))
		{
			UriErrorLogger::SimpleProfiler linking("MIR loading and linking");
			program->modules.add(m);
			MIR_load_module(ctx, m);
			MIR_gen_init(ctx);
			MIR_gen_set_optimize_level(ctx, 3);
            //MIR_gen_set_debug_file(ctx, 1, dbgfile);
			std::map<String, void*> imports;
			scriptnode::NativeBuiltinFunctionMap builtins;
			builtins.registerStandardFunctions();
			imports.insert(builtins.getEntries().begin(), builtins.getEntries().end());
			const auto& heapImports = MirDescriptorHelpers::getHeapImports();
			imports.insert(heapImports.begin(), heapImports.end());
			imports.emplace("PolyHandler_getVoiceIndexStatic_ip", (void*)PolyHandler::getVoiceIndexStatic);
			imports.emplace("PolyHandler_getSizeStatic_ip", (void*)PolyHandler::getSizeStatic);
			// Check actual imports rather than registered names. A stripped debug callback
			// leaves no receiver or import. Match the resolver's first-registration rule.
			std::set<String> pending;
			for (auto item = DLIST_HEAD(MIR_item_t, m->items); item; item = DLIST_NEXT(MIR_item_t, item))
			{
				if (item->item_type != MIR_import_item)
					continue;
				const String name(MIR_item_name(ctx, item));
				if (imports.count(name) == 0)
					pending.insert(name);
			}
			for (const auto& function : currentFunctions)
			{
				if (imports.emplace(function.label, function.function).second && function.stableImport &&
				    function.object == nullptr && function.function != nullptr)
					pending.erase(function.label);
			}
			program->stableImports &= pending.empty();
			ScopedMirImportResolver resolver(imports);
			MIR_link(ctx, MIR_set_gen_interface, ScopedMirImportResolver::resolve);
			linking.flush();
            
			// Earlier modules already have bindings and may have a different calling convention.
			{
                for (auto f = DLIST_HEAD(MIR_item_t, m->items); f != NULL; f = DLIST_NEXT(MIR_item_t, f))
                {
                    if(f->item_type == MIR_data_item)
                    {
                        String s(f->u.data->name);
                        
                        if(s.isNotEmpty() && !s.startsWithChar('.'))
                        {
                            getFunctionClass()->dataItems.set(s, f->addr);
							getFunctionClass()->dataSizes.set(s, MirDescriptorHelpers::getDataExtent(ctx, f));

							NamespacedIdentifier id(s);
							TypeInfo t(Types::ID::Integer, false, false);

                            getFunctionClass()->dataIds.add(jit::Symbol(id, t));
                        }
                    }
					else if (f->item_type == MIR_func_item)
					{
						String s(f->u.data->name);

						s = s.upToLastOccurrenceOf("_", false, false);

						if (s.isNotEmpty())
						{
							NamespacedIdentifier id(s);
							program->allFunctions.add(id);
						}

						auto main_func = f;
						
						jit::FunctionData fd;
						fd.id = NamespacedIdentifier::fromString(s);

						auto x = main_func->u.func;

						if (x->nres != 0)
							fd.returnType = TypeInfo(MirHelpers::getTypeFromMirEnum(x->res_types[0]), false, false);
						else
							fd.returnType = Types::ID::Void;

						uint32 firstArgument = 0;
						if (generated)
						{
							// MIR counts a return block as a leading physical parameter.
							if (x->nargs != 0 && x->vars->varr[0].type == MIR_T_RBLK)
								++firstArgument;

							if (firstArgument >= x->nargs || x->vars->varr[firstArgument].type != MIR_T_I64 ||
							    String(x->vars->varr[firstArgument].name) != "_instance_")
								throw String("Missing MIR instance prefix: ") + x->name;

							fd.object = instance;
							++firstArgument;
						}

						for (uint32 i = firstArgument; i < x->nargs; i++)
						{
							auto v = x->vars->varr[i];
							fd.addArgs(v.name, TypeInfo(MirHelpers::getTypeFromMirEnum(v.type)));
						}

						{
							UriErrorLogger::SimpleProfiler codegen("native code generation");
							fd.function = MIR_gen(ctx, main_func);
						}

						if (fd.function != nullptr)
							fd.function = main_func->u.func->machine_code;

						//fd.numBytes = main_func->u.func. u.func->num_bytes;

						// Construction and teardown take the root followed by the adjusted receiver.
						if (generated && x->nres == 0 && x->nargs == 2 && x->vars->varr[1].type == MIR_T_I64 &&
						    String(x->vars->varr[1].name) == "_this_")
							program->lifecycleFunctions.emplace(String(x->name), fd.function);
						getFunctionClass()->functionMap.emplace(s, fd);
						fd.object = nullptr;
						program->functions.emplace(s, std::move(fd));
					}
                }
            }

			MIR_gen_finish(ctx);

			return getFunctionClass();
		}
		else
		{
			r = Result::fail("Can't find module");
		}
	}
	catch (String& error)
	{
		r = Result::fail(error);
	}

	return nullptr;

}



Result MirCompiler::getLastError() const
{
	return r;
}

void MirCompiler::setDataLayout(const Array<ValueTree>& data)
{
    dataLayout = data;
}

MirCompiler::~MirCompiler()
{
	
}


}
}
