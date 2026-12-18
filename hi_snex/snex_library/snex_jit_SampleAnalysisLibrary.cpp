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
		data.document("Accesses all analysis elements.",
			{ { "$returnType", writer ? "Writable element storage" : "View of the stored results" } });
		st->addJitCompiledMemberFunction(data);

		auto add = [&](const char* name, TypeInfo result, void* target, const char* summary,
		               FunctionData::DocPairs fields = {})
		{
			auto f = method(st, name, result, target);
			f.document(summary, fields);
			st->addExternalMemberFunction(f);
		};
		if (writer)
		{
			auto advance = method(st, "flushElements", ID::Void, (void*)Writer::advance);
			advance.addArgs("count", TypeInfo(ID::Integer));
			advance.setDefaultParameter("count", VariableStorage(1));
			advance.document("Advances the write cursor.", { { "count", "Elements written, default 1" } });
			st->addExternalMemberFunction(advance);
			add("flushAnalysis", ID::Void, (void*)Writer::request, "Requests publication of the analysis results.");
			add("fail", ID::Void, (void*)Writer::fail, "Marks the current analysis pass as failed.");
			add("currentSlot", TypeInfo(range, false, true), (void*)Writer::current,
			    "Locates the write cursor.", { { "$returnType", "Writable view at the current slot" } });
			auto current = method(st, "getCurrentElement", element.withModifiers(false, true));
			current.inliner = Inliner::createHighLevelInliner(current.id, [](InlineData* b)
			{
				cppgen::Base code;
				code << "return this->currentSlot()[0];";
				return SyntaxTreeInlineParser(b, {}, code).flush();
			});
			current.document("Accesses the next element to write. Call `flushElements()` after writing.",
				{ { "$returnType", "Reference to the current element" } });
			st->addJitCompiledMemberFunction(current);
			if (segmented)
			{
				auto allocate = method(st, "setNumSegments", ID::Void, (void*)Writer::allocate);
				allocate.addArgs("count", TypeInfo(ID::Integer));
				allocate.markRealtimeUnsafe();
				allocate.document("Allocates segment boundaries outside the audio thread.",
					{ { "count", "Number of segments" } });
				st->addExternalMemberFunction(allocate);
				add("flushSegment", ID::Void, (void*)Writer::segment, "Closes the segment at the write cursor.");
			}
		}
		else
		{
			for (bool mono : { true, false })
			{
				auto ptr = mono ? (void*)Reader::refer<1> : (void*)Reader::refer<2>;
				auto refer = method(st, "referTo", ID::Void, ptr);
				auto type = c.getComplexType(NamespacedIdentifier(mono ? "MonoSample" : "StereoSample"));
				refer.addArgs("sample", TypeInfo(type, true, true));
				refer.document("Selects the sample's analysis data. Check `isValid()` before reading.",
					{ { "sample", "Sample selected from the external resource" } });
				st->addExternalMemberFunction(refer);
			}
			add("isValid", ID::Integer, (void*)Reader::isValid, "Checks for compatible analysis data.",
			    { { "$returnType", "1 if the reader is bound to valid data, otherwise 0" } });
			if (segmented)
			{
				add("getNumSegments", ID::Integer, (void*)Reader::size, "Reads the segmentation layout.",
				    { { "$returnType", "Number of available segments" } });
				auto segment = method(st, "getSegment", TypeInfo(range, false, true), (void*)Reader::segment);
				segment.addArgs("index", TypeInfo(ID::Integer));
				segment.document("Selects a segment without copying.",
					{ { "$returnType", "View of its elements" }, { "index", "Zero-based segment number" } });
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
			*d.r = StructType::canBeHeapElement(element, false, {}, StructType::HeapLayout::Numeric);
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
			{
				st->addMember("discard", element);
				// Primitive members do not synthesize defaults. A missing child drops the entire
				// enclosing initialiser, including the writer's key and layout, before heap placement.
				if (!element.isComplexType())
				{
					auto zero = VariableStorage(element.getType(), var(0));
					st->setDefaultValue("discard", InitialiserList::makeSingleList(zero));
				}
			}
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

	static void registerPass(Compiler& c)
	{
		using Pass = analysis_binding::Pass;
		static_assert(alignof(Pass) <= 16);
		auto st = new StructType(NamespacedIdentifier("AnalysisPass"));
		auto add = [&](Identifier name, TypeInfo result, void* target, TypeInfo arg = {}, bool pair = false)
		{
			FunctionData f;
			f.id = st->id.getChildId(name);
			f.function = target;
			f.returnType = result;
			if (arg.isValid())
				f.addArgs("value", arg);
			if (pair)
				f.addArgs("second", TypeInfo(ID::Integer));
			f.markRealtimeUnsafe();
			st->addExternalMemberFunction(f);
		};
		auto ref = [&c](const char* name, bool constant = false)
		{
			return TypeInfo(c.getComplexType(NamespacedIdentifier(name)), constant, true);
		};
		add(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Constructor), ID::Void, (void*)Pass::construct);
		add(FunctionClass::getSpecialSymbol(st->id, FunctionClass::Destructor), ID::Void, (void*)Pass::destroy);
		add("start", ID::Void, (void*)Pass::bind, ref("ExternalData", true));
		add("next", ID::Integer, (void*)Pass::advance);
		add("file", ref("ExternalData", true), (void*)Pass::source);
		add("select", ID::Void, (void*)Pass::select, ID::Integer, true);
		add("dimensions", ID::Void, (void*)Pass::dimensions, ID::Integer, true);
		add("begin", ID::Integer, (void*)Pass::child, ID::Integer, true);
		add("ok", ID::Integer, (void*)Pass::healthy);
		add("specs", ref("PrepareSpecs"), (void*)Pass::prepare);
		add("commit", ID::Integer, (void*)Pass::publish, ID::Integer);
		add("nextBlock", ID::Integer, (void*)Pass::chunk);
		add("block", ref("ProcessDataDyn"), (void*)Pass::process);
		st->setInternalProperty("UseMirLabels", true);
		st->setSizeFromObjectSize(sizeof(Pass));
		c.registerExternalComplexType(st);
	}

	static StructType* inner(StructType* st)
	{
		while (st != nullptr && (bool)st->getInternalProperty(WrapIds::IsObjectWrapper, false))
		{
			const int index = st->getInternalProperty(WrapIds::ObjectIndex, 0);
			if (!isPositiveAndBelow(index, st->getNumMembers()))
				return nullptr;

			st = dynamic_cast<StructType*>(st->getMemberComplexType(st->getMemberName(index)).get());
		}

		return st;
	}

	static Result emitChild(NamespaceHandler& nh, StructType* outer, const String& target, cppgen::Base& code)
	{
		auto st = inner(outer);
		if (st == nullptr || !(bool)st->getInternalProperty("AnalyserNode", false))
			return Result::fail("sample_analysis::processor requires SNEX_ANALYSER_NODE children");

		auto element = nh.getAliasType(st->id.getChildId("AnalysisType"));
		if (!element.isValid())
			return Result::fail("Missing AnalysisType on " + st->id.toString());

		FunctionClass::Ptr fc = outer->getFunctionClass();
		for (auto name : { "setExternalData", "prepare", "reset", "process" })
			if (!fc->hasFunction(fc->getClassName().getChildId(name)))
				return Result::fail(outer->id.toString() + ": missing offline callback " + name);

		const int key = st->getInternalProperty("AnalysisIndex", 0);
		const int policy = st->getInternalProperty("StoragePolicy", scriptnode::sample_analysis::Persistent);
		const int blockSize = st->getInternalProperty("ProcessingBufferSize", -1);
		const int tail = st->getInternalProperty("AnalysisTailSize", 0);
		const bool segmented = st->getInternalProperty("IsSegmented", false);
		const int alignment = (int)element.getRequiredAlignment();
		code << "pass.select(" << String(key) << ", " << String(policy) << ");";
		code << "pass.dimensions(" << String((int)element.getRequiredByteSize()) << ", "
		     << String(segmented ? -alignment : alignment) << ");";
		code << "if (pass.begin(" << String(blockSize) << ", " << String(tail) << ")) {";
		code << target << ".setExternalData(pass.file(), index);";
		code << "if (pass.ok()) " << target << ".prepare(pass.specs());";
		code << "if (pass.ok()) " << target << ".reset();";
		code << "if (pass.commit(1)) {";
		code << "while (pass.nextBlock()) { " << target << ".process(pass.block()); }";
		code << "if (pass.ok()) " << target << ".reset();";
		code << "pass.commit(0); } }";
		return Result::ok();
	}

	static void registerProcessor(Compiler& c, const NamespacedIdentifier& parent)
	{
		using Helpers = TemplateClassBuilder::VariadicHelpers;
		TemplateClassBuilder builder(c, parent.getChildId("processor"));
		builder.addVariadicTypeTemplateParameter("Analysers");
		builder.addFunction(Helpers::getFunction);
		builder.addInitFunction([](const Data& d, StructType* st)
		{
			if (d.tp.isEmpty())
			{
				*d.r = Result::fail("An analysis processor needs at least one analyser");
				return;
			}

			Helpers::initVariadicMembers<0>(d, st);
			if (d.r->failed())
				return;

			for (const auto& arg : d.tp)
			{
				auto child = inner(arg.type.getTypedIfComplexType<StructType>());
				if (child == nullptr || !(bool)child->getInternalProperty("AnalyserNode", false))
				{
					*d.r = Result::fail("Expected SNEX_ANALYSER_NODE child, got " + arg.type.toString());
					return;
				}
			}
		});
		builder.addFunction([&c](StructType* st)
		{
			using Call = Types::ScriptnodeCallbacks;
			auto f = Call::getPrototype(&c, Call::SetExternalDataFunction, 2);
			f.id = st->id.getChildId("setExternalData");
			f.markRealtimeUnsafe();
			f.inliner = Inliner::createHighLevelInliner(f.id, [st, &c](InlineData* b)
			{
				cppgen::Base code(cppgen::Base::OutputType::WrapInBlock);
				code << "AnalysisPass pass; pass.start(data); while (pass.next()) {";
				for (int i = 0; i < st->getNumMembers(); ++i)
				{
					auto name = st->getMemberName(i);
					auto child = dynamic_cast<StructType*>(st->getMemberComplexType(name).get());
					auto r = emitChild(c.getNamespaceHandler(), child, "this->" + name.toString(), code);
					if (r.failed())
						return r;
				}
				code << "}";
				return SyntaxTreeInlineParser(b, { "data", "index" }, code).flush();
			});
			return f;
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
	auto result = StructType::canBeHeapElement(element, true, {}, StructType::HeapLayout::Numeric);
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
	SampleAnalysisHelpers::registerPass(c);
	SampleAnalysisHelpers::registerProcessor(c, parent);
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
