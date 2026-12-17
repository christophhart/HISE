/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex
{
namespace jit
{
using namespace juce;

struct SampleAnalysisHelpers
{
	using Writer = analysis_binding::Writer;
	using Reader = analysis_binding::Reader;
	using ID = Types::ID;
	using Data = TemplateObject::ConstructData;

	static FunctionData method(StructType* st, const char* name, TypeInfo result, void* target = nullptr)
	{
		FunctionData f;
		f.id = st->id.getChildId(name);
		f.returnType = result;
		f.function = target;
		return f;
	}

	static void integer(StructType* st, Identifier id, int value)
	{
		st->addMember(id, ID::Integer);
		st->setDefaultValue(id, InitialiserList::makeSingleList(VariableStorage(value)));
	}

	static void addMethods(Compiler& c, StructType* st, bool writer, bool segmented, const TypeInfo& element,
	                       ComplexType::Ptr range)
	{
		auto bind = Types::ScriptnodeCallbacks::getPrototype(&c, Types::ScriptnodeCallbacks::SetExternalDataFunction, 2);
		bind.id = st->id.getChildId("setExternalData");
		bind.function = writer ? (void*)Writer::bind : (void*)Reader::bind;
		st->addExternalMemberFunction(bind);

		auto data = method(st, "getData", TypeInfo(st->getMemberComplexType("elements"), false, true));
		data.inliner = Inliner::createHighLevelInliner(data.id, [st](InlineData* b)
		{
			auto d = b->toSyntaxTreeData();
			d->target = new Operations::MemoryReference(d->location, d->object,
				TypeInfo(st->getMemberComplexType("elements"), false, true), (int)st->getMemberOffset("elements"));
			return Result::ok();
		});
		st->addJitCompiledMemberFunction(data);

		if (writer)
		{
			auto advance = method(st, "flushElements", ID::Void, (void*)Writer::advance);
			advance.addArgs("count", TypeInfo(ID::Integer));
			advance.setDefaultParameter("count", VariableStorage(1));
			st->addExternalMemberFunction(advance);
			st->addExternalMemberFunction(method(st, "flushAnalysis", ID::Void, (void*)Writer::request));
			st->addExternalMemberFunction(method(st, "fail", ID::Void, (void*)Writer::fail));
			st->addExternalMemberFunction(method(st, "currentSlot", TypeInfo(range, false, true), (void*)Writer::current));
			auto current = method(st, "getCurrentElement", element.withModifiers(false, true));
			current.inliner = Inliner::createHighLevelInliner(current.id, [](InlineData* b)
			{
				cppgen::Base code;
				code << "return this->currentSlot()[0];";
				return SyntaxTreeInlineParser(b, {}, code).flush();
			});
			st->addJitCompiledMemberFunction(current);
			if (segmented)
			{
				auto allocate = method(st, "setNumSegments", ID::Void, (void*)Writer::allocate);
				allocate.addArgs("count", TypeInfo(ID::Integer));
				allocate.markRealtimeUnsafe();
				st->addExternalMemberFunction(allocate);
				st->addExternalMemberFunction(method(st, "flushSegment", ID::Void, (void*)Writer::segment));
			}
		}
		else
		{
			st->addExternalMemberFunction(method(st, "isValid", ID::Integer, (void*)Reader::isValid));
			if (segmented)
			{
				st->addExternalMemberFunction(method(st, "getNumSegments", ID::Integer, (void*)Reader::size));
				auto segment = method(st, "getSegment", TypeInfo(range, false, true), (void*)Reader::segment);
				segment.addArgs("index", TypeInfo(ID::Integer));
				st->addExternalMemberFunction(segment);
			}
		}
	}

	static void registerHelper(Compiler& c, bool writer)
	{
		TemplateClassBuilder builder(c, NamespacedIdentifier(writer ? "AnalysisWriter" : "AnalysisReader"));
		builder.addTypeTemplateParameter("ElementType");
		builder.addIntTemplateParameter("Index");
		builder.addIntTemplateParameter("Segmented");
		builder.addInitFunction([&c, writer](const Data& d, StructType* st)
		{
			if (!d.expectTemplateParameterAmount(3))
				return;

			const auto element = d.tp[0].type;
			*d.r = StructType::canBeHeapElement(element, false);
			if (d.r->failed())
				return;

			const int segmented = d.tp[2].constant;
			if (segmented != 0 && segmented != 1)
			{
				*d.r = Result::fail("IsSegmented must be 0 or 1");
				return;
			}

			auto array = [&](TypeInfo type, bool owning)
			{
				auto mode = owning ? DynType::Storage::Owned : DynType::Storage::Borrowed;
				return d.handler->registerComplexTypeOrReturnExisting(new DynType(type, mode));
			};
			auto range = array(element, false);
			integer(st, "analysisKey", d.tp[1].constant);
			integer(st, "stride", (int)element.getRequiredByteSize());
			integer(st, "alignment", (int)element.getRequiredAlignment());
			integer(st, "segmented", segmented);
			if (writer)
			{
				st->addMember("scope", TypeInfo(ID::Pointer, true));
				st->setDefaultValue("scope", InitialiserList::makeSingleList(VariableStorage(nullptr, 0)));
				integer(st, "count", 0);
				integer(st, "segments", 0);
				integer(st, "pending", 0);
				st->addMember("slot", TypeInfo(range));
			}
			else
				integer(st, "valid", 0);

			st->addMember("elements", TypeInfo(writer ? array(element, true) : range));
			if (segmented)
				st->addMember("offsets", TypeInfo(array(ID::Integer, writer)));
			if (writer)
				st->addMember("discard", element);
			else if (segmented)
				st->addMember("slice", TypeInfo(range));

			for (int i = 0; i < st->getNumMembers(); ++i)
				st->setVisibility(st->getMemberName(i), NamespaceHandler::Visibility::Private);

			addMethods(c, st, writer, segmented != 0, element, range);
			st->finaliseExternalDefinition();
			const auto size = writer ? sizeof(Writer) : sizeof(Reader);
			const auto data = writer ? offsetof(Writer, elements) : offsetof(Reader, elements);
			if (st->getMemberOffset("elements") != data || (segmented && st->getMemberOffset("offsets") != size)
			    || (writer && (st->getMemberOffset("scope") != offsetof(Writer, cursor)
			        || st->getMemberOffset("slot") != offsetof(Writer, slot)
			        || st->getMemberOffset("discard") != size + segmented * sizeof(Types::HeapStorage)))
			    || (!writer && segmented && st->getMemberOffset("slice") != size + offsetof(Reader::Index, slice)))
				*d.r = Result::fail("Analysis helper layout mismatch");
		});
		builder.flush();
	}

	static Result aliases(NamespaceHandler& nh, TypeInfo element, int key, int segmented)
	{
		const auto parent = nh.getCurrentNamespaceIdentifier();
		for (auto name : { "Reader", "Writer" })
		{
			Result result = Result::ok();
			TemplateParameter::List args { TemplateParameter(element), TemplateParameter(key), TemplateParameter(segmented) };
			auto type = nh.createTemplateInstantiation({ NamespacedIdentifier(String("Analysis") + name), {} }, args, result);
			if (result.failed())
				return result;
			if (type == nullptr)
				return Result::fail("SNEX_ANALYSER_NODE requires #include <sample_analysis>");

			nh.addSymbol(parent.getChildId(name), TypeInfo(type), NamespaceHandler::UsingAlias, {});
		}
		return Result::ok();
	}
};
}

namespace Types
{
using namespace jit;

Result SampleAnalysisLibraryBuilder::installAliases(NamespaceHandler& nh)
{
	const auto id = nh.getCurrentNamespaceIdentifier();
	auto element = nh.getAliasType(id.getChildId("AnalysisType"));
	if (!element.isValid())
		return Result::fail("Missing AnalysisType");

	for (auto name : { "AnalysisIndex", "ProcessingBufferSize", "IsSegmented", "AnalysisTailSize", "StoragePolicy" })
	{
		const auto child = id.getChildId(name);
		const auto declared = nh.getVariableType(child);
		if (!declared.isValid() && (String(name) == "AnalysisTailSize" || String(name) == "StoragePolicy"))
			continue;

		auto constant = nh.getConstantValue(child);
		if (declared.getType() != ID::Integer || constant.getType() != ID::Integer)
			return Result::fail(String(name) + " must be a compile-time integer");

		const auto value = constant.toInt();
		if (String(name) == "ProcessingBufferSize" && value != -1 && value <= 0)
			return Result::fail("ProcessingBufferSize must be positive or -1");
		if (String(name) == "AnalysisTailSize" && value < 0)
			return Result::fail("AnalysisTailSize cannot be negative");
		if (String(name) == "StoragePolicy" && !isPositiveAndBelow(value, 3))
			return Result::fail("Invalid StoragePolicy");
	}

	return SampleAnalysisHelpers::aliases(nh, element, nh.getConstantValue(id.getChildId("AnalysisIndex")).toInt(),
	                                     nh.getConstantValue(id.getChildId("IsSegmented")).toInt());
}

Result SampleAnalysisLibraryBuilder::registerNative(Compiler& compiler, Identifier name, TypeInfo element,
	size_t size, int key, bool segmented, int blockSize, int tail, int policy, void* construct, void* destroy,
	void* bind, void* prepare, void* process, void* reset)
{
	auto result = StructType::canBeHeapElement(element);
	if (result.failed())
		return result;

	auto id = NamespacedIdentifier("sample_analysis").getChildId(name);
	if (compiler.getComplexType(id) != nullptr)
		return Result::fail("Duplicate native analyser " + name.toString());

	auto st = new StructType(id);
	st->setInternalProperty("AnalyserNode", 1);
	st->setInternalProperty("UseMirLabels", true);
	st->setInternalProperty("AnalysisIndex", key);
	st->setInternalProperty("IsSegmented", (int)segmented);
	st->setInternalProperty("ProcessingBufferSize", blockSize);
	st->setInternalProperty("AnalysisTailSize", tail);
	st->setInternalProperty("StoragePolicy", policy);
	auto lifecycle = [st](FunctionClass::SpecialSymbols symbol, void* target)
	{
		FunctionData f;
		f.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, symbol));
		f.returnType = TypeInfo(ID::Void);
		f.function = target;
		st->addExternalMemberFunction(f);
	};
	lifecycle(FunctionClass::Constructor, construct);
	lifecycle(FunctionClass::Destructor, destroy);
	using Call = ScriptnodeCallbacks;
	auto callback = [&](Call::ID which, void* target)
	{
		auto f = Call::getPrototype(&compiler, which, -1);
		f.id = id.getChildId(f.id.getIdentifier());
		f.function = target;
		f.markRealtimeUnsafe();
		st->addExternalMemberFunction(f);
	};
	callback(Call::SetExternalDataFunction, bind);
	callback(Call::PrepareFunction, prepare);
	callback(Call::ProcessFunction, process);
	callback(Call::ResetFunction, reset);
	st->setSizeFromObjectSize(size);
	st->finaliseExternalDefinition();
	compiler.registerExternalComplexType(st);
	auto& nh = compiler.getNamespaceHandler();
	NamespaceHandler::ScopedNamespaceSetter scope(nh, id);
	nh.addSymbol(id.getChildId("AnalysisType"), element, NamespaceHandler::UsingAlias, {});
	return SampleAnalysisHelpers::aliases(nh, element, key, segmented ? 1 : 0);
}

Result SampleAnalysisLibraryBuilder::registerTypes()
{
	auto& nh = c.getNamespaceHandler();
	SampleAnalysisHelpers::registerHelper(c, false);
	SampleAnalysisHelpers::registerHelper(c, true);
	const auto parent = getLibraryNamespace();
	{
		NamespaceHandler::ScopedNamespaceSetter scope(nh, parent);
		int value = 0;
		for (auto name : { "Temporary", "Resident", "Persistent" })
		{
			auto id = parent.getChildId(name);
			nh.addSymbol(id, TypeInfo(ID::Integer, true, false, true), NamespaceHandler::Constant, {});
			nh.addConstant(id, VariableStorage(value++));
		}
	}

	auto id = parent.getChildId("Reader");
	TemplateObject reader({ id, {} });
	reader.argList.add(TemplateParameter(id.getChildId("Analyser"), TypeInfo()));
	reader.makeClassType = [](const TemplateObject::ConstructData& d) -> ComplexType::Ptr
	{
		if (!d.expectTemplateParameterAmount(1) || !d.expectIsComplexType(0))
			return nullptr;

		if (auto st = d.tp[0].type.getTypedIfComplexType<StructType>())
		{
			auto alias = d.handler->getAliasType(st->id.getChildId("Reader"));
			if (st->getInternalProperty("AnalyserNode", false) && alias.isComplexType())
				return alias.getComplexType();
		}

		*d.r = Result::fail("Reader requires a completed analyser");
		return nullptr;
	};
	c.addTemplateClass(reader);
	return Result::ok();
}
}
}
