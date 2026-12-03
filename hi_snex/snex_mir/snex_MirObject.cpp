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


#include "src/mir.h"
#include "src/mir-gen.h"


namespace snex {
namespace mir {
using namespace juce;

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

struct MirFunctionCollection : public jit::FunctionCollectionBase
{
	MirFunctionCollection();

	~MirFunctionCollection();

	bool portabilityAudited = false;
	StringArray portabilityViolations;
#if SNEX_MIR_LOWERING_TESTS
	LoweringInput loweringInput;
	String loweringText;
#endif

	FunctionData getFunction(const NamespacedIdentifier& functionId) override;

	virtual VariableStorage getVariable(const Identifier& id) const override
	{
		for (auto& a : dataIds)
		{
			if (a.id.getIdentifier() == id)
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

		for (auto data : globalData)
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

	juce::String dumpTable() override
	{
		return {};
	}

	Array<NamespacedIdentifier> getFunctionIds() const override
	{
		return allFunctions;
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
		auto c = globalData.getChild(dataIndex);

		if (c.isValid())
		{
			return fillLayoutWithData(c["ObjectId"].toString(), c);
		}

		return {};
	}

	ValueTree fillLayoutWithData(const String& dataId, const ValueTree& valueData) const;

	void fillRecursive(ValueTree& copy, const String& dataId, size_t offset) const;

	Array<NamespacedIdentifier> allFunctions;

	Array<Symbol> dataIds;

	MIR_context* ctx;
	Array<MIR_module*> modules;

	HashMap<String, void*> dataItems;
	HashMap<String, size_t> dataSizes;

	std::map<String, FunctionData> functionMap;

	ValueTree globalData;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MirFunctionCollection);
};

MirFunctionCollection::MirFunctionCollection()
{
	ctx = MIR_init();
#if JUCE_WINDOWS // don't want to bother...
	MIR_set_error_func(ctx, mirError);
#endif
}

MirFunctionCollection::~MirFunctionCollection()
{
	

	MIR_finish(ctx);
}

snex::jit::FunctionData MirFunctionCollection::getFunction(const NamespacedIdentifier& functionId)
{
	auto functionName = TypeConverters::NamespacedIdentifier2MangledMirVar(functionId);

	if (!allFunctions.contains(NamespacedIdentifier(functionName)))
	{
		return {};
	}

	return functionMap[functionName];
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
	r(Result::fail("nothing compiled")),
	memory(m)
{
	currentConsole = m.getGlobalFunctionClass(NamespacedIdentifier("Console"));
	
}

snex::jit::FunctionCollectionBase* MirCompiler::compileMirCode(const ValueTree& ast)
{
	if (currentFunctionClass == nullptr)
		currentFunctionClass = new MirFunctionCollection();

	const bool previousModulesAudited = getFunctionClass()->modules.isEmpty()
		|| getFunctionClass()->portabilityAudited;
	auto input = createCompilerLoweringInput(ast, dataLayout, currentFunctions);
	MirBuilder b(input);
    
	r = b.parse();

	if (r.wasOk())
	{
        auto code = b.getMirText();
		auto ok = compileMirCode(code);
        
        getFunctionClass()->globalData = b.getGlobalData();
		getFunctionClass()->portabilityAudited = previousModulesAudited;
		getFunctionClass()->portabilityViolations.addArray(b.getPortabilityViolations());
#if SNEX_MIR_LOWERING_TESTS
		getFunctionClass()->loweringInput = std::move(input);
		getFunctionClass()->loweringText = code;
#endif
        
        return ok;
	}

	return nullptr;
}

snex::mir::MirFunctionCollection* MirCompiler::getFunctionClass()
{
	return dynamic_cast<MirFunctionCollection*>(currentFunctionClass.get());
}



#if HISE_MINIMAL_SNEX_RUNTIME
namespace
{
thread_local MemoryOutputStream* binaryWriter = nullptr;

int writeMirByte(MIR_context_t, uint8_t byte)
{
	return binaryWriter != nullptr && binaryWriter->writeByte((char)byte) ? byte : EOF;
}
}

#if SNEX_MIR_LOWERING_TESTS
Result MirCompiler::writeLoweringSnapshot(const jit::FunctionCollectionBase* collection, MemoryBlock& snapshot)
{
	const auto* mirCollection = dynamic_cast<const MirFunctionCollection*>(collection);
	if (mirCollection == nullptr || mirCollection->modules.size() != 1 || !mirCollection->portabilityAudited)
		return Result::fail("M1 snapshots require one audited AST module");
	try
	{
		auto tree = mirCollection->loweringInput.createTestSnapshot();
		tree.setProperty("ExpectedMir", mirCollection->loweringText, nullptr);
		MemoryOutputStream stream;
		tree.writeToStream(stream);
		snapshot = stream.getMemoryBlock();
		return Result::ok();
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}

#endif

Result MirCompiler::writeBinary(const jit::FunctionCollectionBase* collection, MemoryBlock& binary)
{
	const auto* mirCollection = dynamic_cast<const MirFunctionCollection*>(collection);
	if (mirCollection == nullptr || mirCollection->modules.isEmpty())
		return Result::fail("No MIR module to export");

	MemoryOutputStream output;
	binaryWriter = &output;
	try
	{
		MIR_write_with_func(mirCollection->ctx, writeMirByte);
	}
	catch (const String& error)
	{
		binaryWriter = nullptr;
		return Result::fail(error);
	}
	binaryWriter = nullptr;
	if (output.getDataSize() == 0)
		return Result::fail("MIR binary writer produced no data");
	binary = output.getMemoryBlock();
	return Result::ok();
}
#endif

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

	if (currentFunctionClass == nullptr)
		currentFunctionClass = new MirFunctionCollection();

	// Raw MIR text has no typed provenance. Only the AST entry point can certify its lowering.
	getFunctionClass()->portabilityAudited = false;
	assembly = code;

	r = Result::ok();

	try
	{
        File fs;
        
		auto ctx = getFunctionClass()->ctx;

		MIR_scan_string(ctx, code.getCharPointer().getAddress());

		if (auto m = DLIST_TAIL(MIR_module_t, *MIR_get_module_list(ctx)))
		{
			getFunctionClass()->modules.add(m);
			MIR_load_module(ctx, m);
			MIR_gen_init(ctx);
			MIR_gen_set_optimize_level(ctx, 3);
            //MIR_gen_set_debug_file(ctx, 1, dbgfile);
			std::map<String, void*> imports;
			imports.emplace("Console", currentConsole);
			imports.emplace("PolyHandler_getVoiceIndexStatic_ip", (void*)PolyHandler::getVoiceIndexStatic);
			imports.emplace("PolyHandler_getSizeStatic_ip", (void*)PolyHandler::getSizeStatic);
			for (const auto& function : currentFunctions) imports.emplace(function.label, function.function);
			ScopedMirImportResolver resolver(imports);
			MIR_link(ctx, MIR_set_gen_interface, ScopedMirImportResolver::resolve);
            
            for(auto& m: getFunctionClass()->modules)
            {
                for (auto f = DLIST_HEAD(MIR_item_t, m->items); f != NULL; f = DLIST_NEXT(MIR_item_t, f))
                {
                    if(f->item_type == MIR_data_item)
                    {
                        String s(f->u.data->name);
                        
                        if(s.isNotEmpty() && !s.startsWithChar('.'))
                        {
                            getFunctionClass()->dataItems.set(s, f->addr);
							size_t size = f->u.data->nel * _MIR_type_size(ctx, f->u.data->el_type);
							// MIR appends unnamed items to the same contiguous data section.
							for (auto next = DLIST_NEXT(MIR_item_t, f); next != NULL;
								next = DLIST_NEXT(MIR_item_t, next))
							{
								if (next->item_type == MIR_data_item && next->u.data->name == NULL)
									size += next->u.data->nel * _MIR_type_size(ctx, next->u.data->el_type);
								else if (next->item_type == MIR_bss_item && next->u.bss->name == NULL)
									size += next->u.bss->len;
								else if (next->item_type == MIR_ref_data_item && next->u.ref_data->name == NULL)
									size += _MIR_type_size(ctx, MIR_T_P);
								else if (next->item_type == MIR_lref_data_item && next->u.lref_data->name == NULL)
									size += _MIR_type_size(ctx, MIR_T_P);
								else
									break;
							}
							getFunctionClass()->dataSizes.set(s, size);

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
							getFunctionClass()->allFunctions.add(id);
						}

						auto main_func = f;
						
						jit::FunctionData fd;
						fd.id = NamespacedIdentifier::fromString(s);

						auto x = main_func->u.func;

						if (x->nres != 0)
							fd.returnType = TypeInfo(MirHelpers::getTypeFromMirEnum(x->res_types[0]), false, false);
						else
							fd.returnType = Types::ID::Void;

						for (uint32 i = 0; i < x->nargs; i++)
						{
							auto v = x->vars->varr[i];
							fd.addArgs(v.name, TypeInfo(MirHelpers::getTypeFromMirEnum(v.type)));
						}

						fd.function = MIR_gen(ctx, main_func);

						if (fd.function != nullptr)
							fd.function = main_func->u.func->machine_code;

						//fd.numBytes = main_func->u.func. u.func->num_bytes;

						getFunctionClass()->functionMap.emplace(s, fd);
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



juce::Result MirCompiler::getLastError() const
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
