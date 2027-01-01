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


void SnexObjectDatabase::registerObjects(Compiler& c, int numChannels, const LibraryBuilderBase::List& libraries)
{
	if (c.snexLibraryChannelCount != -1)
		return;

	hise::UriErrorLogger::SimpleProfiler registration("type registration");
	NamespaceHandler::InternalSymbolSetter iss(c.getNamespaceHandler());

	InbuiltTypeLibraryBuilder iBuilder(c, numChannels);
	iBuilder.registerTypes();

	IndexLibrary indexBuilder(c, numChannels);
	indexBuilder.registerTypes();

	for (auto l : libraries)
		l->registerTypes();

	if (auto provider = c.getGlobalScope().projectNodes)
		registerProjectNodes(c, numChannels, provider);

	c.snexLibraryChannelCount = numChannels;
}

static LibraryBuilderBase::List resolveSnexLibraries(Compiler& c, int numChannels,
                                                    const Array<std::pair<int, Identifier>>& list, bool throwOnError)
{
	LibraryBuilderBase::List all;
	LibraryBuilderBase::List included;

	all.add(new MathNodeLibrary(c, numChannels));
	all.add(new CoreNodeLibrary(c, numChannels));
	all.add(new AnalyseNodeLibrary(c, numChannels));
	all.add(new RoutingNodeLibrary(c, numChannels));
	all.add(new ControlNodeLibrary(c, numChannels));
	all.add(new FxNodeLibrary(c, numChannels));
	all.add(new FilterNodeLibrary(c, numChannels));
	all.add(new DynamicsNodeLibrary(c, numChannels));
	all.add(new JuceNodeLibrary(c, numChannels));
	all.add(new DataLibraryBuilder(c, numChannels));
	all.add(new ParameterLibraryBuilder(c, numChannels));
	all.add(new ContainerLibraryBuilder(c, numChannels));
	all.add(new WrapLibraryBuilder(c, numChannels));
	all.add(new SampleAnalysisLibraryBuilder(c, numChannels));

#if JUCE_DEBUG
	Array<Identifier> idList;
	for (auto lib : all)
		idList.add(lib->getFactoryId());

	auto realList = SnexObjectDatabase::getAvailableLibraryList();

	jassert(idList.size() == realList.size());

	for (auto r : realList)
	{
		jassert(idList.contains(r));
	}

	for (auto r : idList)
	{
		jassert(realList.contains(r));
	}

#endif

	for (auto id : list)
	{
		bool found = false;

		for (auto lib : all)
		{
			if (lib->getFactoryId() == id.second)
			{
				included.addIfNotAlreadyThere(lib);
				found = true;
				break;
			}
		}

		if (!found)
		{
			if (throwOnError)
			{
				auto e = UriError::fail("Can't resolve #include " + id.second.toString().quoted('`'));
				e.fillLocation(c.getGlobalScope().getLocation());
				e.line = id.first;
				throw e;
			}

			return {};
		}
	}

	return included;
}

LibraryBuilderBase::List SnexObjectDatabase::resolveLibraries(Compiler& c, int numChannels, const StringArray& names)
{
	Array<std::pair<int, Identifier>> list;
	for (const auto& name : names)
	{
		if (!Identifier::isValidIdentifier(name))
			throw UriError::fail("Invalid library name: " + name);
		list.add(std::make_pair(0, Identifier(name)));
	}
	return resolveSnexLibraries(c, numChannels, list, true);
}

#if HISE_INCLUDE_SNEX_PREPROCESSOR
LibraryBuilderBase::List SnexObjectDatabase::parseIncludes(Compiler& c, int numChannels, const String& code,
                                                          bool throwOnError, String* exportSource)
{
	try
	{
		hise::UriErrorLogger::SimpleProfiler scan("include scanning");
		Preprocessor pp(code);
		pp.setCurrentFileName(c.getGlobalScope().getLocation().uri);
		pp.setIncludableLibraryNamespaces(getAvailableLibraryList());
		pp.addDefinitionsFromScope(c.getGlobalScope().getPreprocessorDefinitions());
		auto processed = pp.process();
		if (exportSource != nullptr)
			*exportSource = processed;
		auto list = pp.getIncludedLibraries();
		scan.flush();
		return resolveSnexLibraries(c, numChannels, list, throwOnError);
	}
	catch (ParserHelpers::Error& e)
	{
		if (throwOnError)
		{
			auto u = UriError::fail(e.errorMessage);
			u.fillLocation(c.getGlobalScope().getLocation());
			u.line = e.location.calculateLineNumber();
			u.col = e.location.calculateColNumber();
			u.charIndex = e.location.location - e.location.program;
			throw u;
		}
		return {};
	}
}
#endif

Array<Identifier> SnexObjectDatabase::getAvailableLibraryList()
{
	Array<Identifier> idList;

	idList.add(Identifier("math")); //MathNodeLibrary(c, numChannels));
	idList.add(Identifier("core")); //CoreNodeLibrary(c, numChannels));
	idList.add(Identifier("analyse"));
	idList.add(Identifier("routing"));
	idList.add(Identifier("control"));
	idList.add(Identifier("fx")); //FxNodeLibrary(c, numChannels));
	idList.add(Identifier("filters"));
	idList.add(Identifier("dynamics"));
	idList.add(Identifier("jdsp"));
	idList.add(Identifier("data")); //DataLibraryBuilder(c, numChannels));
	idList.add(Identifier("parameter"));
	idList.add(Identifier("container")); //ContainerLibraryBuilder(c, numChannels));
	idList.add(Identifier("wrap")); //WrapLibraryBuilder(c, numChannels));
	idList.add(Identifier("sample_analysis"));

	return idList;
}


snex::jit::ComplexType::Ptr PrepareSpecsJIT::createComplexType(Compiler& c, const Identifier& id)
{
	PrepareSpecs obj;

	auto st = new StructType(NamespacedIdentifier(id));
	ADD_SNEX_STRUCT_MEMBER(st, obj, sampleRate);
	ADD_SNEX_STRUCT_MEMBER(st, obj, blockSize);
	ADD_SNEX_STRUCT_MEMBER(st, obj, numChannels);

	auto ptr = (void*)obj.voiceIndex;

	st->addExternalMember("voiceIndex", obj, ptr, NamespaceHandler::Visibility::Private);
	SET_SNEX_DOCS(st, PrepareSpecs);

	st->finaliseExternalDefinition();

	return st;
}

snex::jit::ComplexType::Ptr FFTInfoJIT::createComplexType(Compiler&, const Identifier& id)
{
	// Respect the native trailing padding and array stride, not just the alignment of the fields.
	struct FrameType : StructType
	{
		using StructType::StructType;
		size_t getRequiredAlignment() const override { return alignof(FFTInfo); }
	};

	FFTInfo obj;
	auto st = new FrameType(NamespacedIdentifier(id));
	ADD_SNEX_STRUCT_MEMBER(st, obj, fftSize);
	ADD_SNEX_STRUCT_MEMBER(st, obj, numBins);
	ADD_SNEX_STRUCT_MEMBER(st, obj, hopSize);
	ADD_SNEX_STRUCT_MEMBER(st, obj, frameIndex);
	ADD_SNEX_STRUCT_MEMBER(st, obj, sampleRate);
	ADD_SNEX_STRUCT_MEMBER(st, obj, inputPosition);
	ADD_SNEX_STRUCT_MEMBER(st, obj, outputPosition);
	ADD_SNEX_STRUCT_MEMBER(st, obj, inputDelta);
	ADD_SNEX_STRUCT_MEMBER(st, obj, outputDelta);

	// Keep the arithmetic visible to MIR instead of binding opaque native calls.
	auto add = [st](const char* name, const char* expression, const char* arg = nullptr, ID type = ID::Integer)
	{
		FunctionData f;
		f.id = st->id.getChildId(name);
		f.setConst(true);
		f.returnType = ID::Double;
		StringArray args;
		if (arg != nullptr)
		{
			f.addArgs(arg, TypeInfo(type));
			args.add(arg);
		}

		f.inliner = Inliner::createHighLevelInliner(f.id, [args, expression](InlineData* b)
		{
			cppgen::Base code;
			code << "return " << expression << ";";
			return SyntaxTreeInlineParser(b, args, code).flush();
		});
		st->addJitCompiledMemberFunction(f);
	};

	add("getBinFrequency",
	    "this->fftSize > 0 ? (double)bin * (this->sampleRate / (double)this->fftSize) : 0.0", "bin");
	add("getBinIndex",
	    "this->sampleRate > 0.0 ? frequency * (double)this->fftSize / this->sampleRate : 0.0", "frequency", ID::Double);
	add("getFrequencyResolution",
	    "this->fftSize > 0 ? this->sampleRate / (double)this->fftSize : 0.0");
	add("getExpectedPhaseAdvance",
	    "this->fftSize > 0 ? 2.0 * Math.PI * (double)bin * this->inputDelta / (double)this->fftSize : 0.0", "bin");
	add("getInputTime",
	    "this->sampleRate > 0.0 ? this->inputPosition / this->sampleRate : 0.0");
	add("getOutputTime",
	    "this->sampleRate > 0.0 ? this->outputPosition / this->sampleRate : 0.0");
	SET_SNEX_DOCS(st, FFTInfo);
	st->finaliseExternalDefinition();
	return st;
}

snex::jit::ComplexType::Ptr SampleDataJIT::createComplexType(Compiler& c, const Identifier& id)
{
	bool isMono = id == Identifier("MonoSample");

	auto st = new StructType(NamespacedIdentifier(id));

	auto blockType = c.getComplexType(NamespacedIdentifier("block"));

	

	ComplexType::Ptr spanType = new SpanType(TypeInfo(blockType, false, false), isMono ? 1 : 2);
	spanType = c.getNamespaceHandler().registerComplexTypeOrReturnExisting(spanType);

	ComplexType::Ptr loopRangeType = new SpanType(TypeInfo(Types::ID::Integer), 2,
		Types::span<int, 2, 8>::alignment());
	loopRangeType = c.getNamespaceHandler().registerComplexTypeOrReturnExisting(loopRangeType);

	st->addMember("rootNote", TypeInfo(Types::ID::Double));
	st->addMember("noteNumber", Types::ID::Double);
	st->addMember("loopRange", TypeInfo(loopRangeType));
	st->addMember("velocity", Types::ID::Integer);
	st->addMember("roundRobin", Types::ID::Integer);
	st->addMember("analysisData", TypeInfo(Types::ID::Pointer, true));
	st->setDefaultValue("analysisData", InitialiserList::makeSingleList(VariableStorage(nullptr, 0)));
	st->setVisibility("analysisData", NamespaceHandler::Visibility::Private);
	st->addMember("data", TypeInfo(spanType));

	st->setDefaultValue("rootNote", InitialiserList::makeSingleList(VariableStorage(-1)));
	st->setDefaultValue("noteNumber", InitialiserList::makeSingleList(VariableStorage(0)));
	st->setDefaultValue("velocity", InitialiserList::makeSingleList(VariableStorage(0)));
	st->setDefaultValue("roundRobin", InitialiserList::makeSingleList(VariableStorage(1)));
	

	st->setVisibility("rootNote", NamespaceHandler::Visibility::Public);
	st->setVisibility("noteNumber", NamespaceHandler::Visibility::Public);
	st->setVisibility("velocity", NamespaceHandler::Visibility::Public);
	st->setVisibility("roundRobin", NamespaceHandler::Visibility::Public);
	st->setVisibility("data", NamespaceHandler::Visibility::Public);
	st->setVisibility("loopRange", NamespaceHandler::Visibility::Public);

	FunctionData gpf;
	gpf.id = st->id.getChildId("getPitchFactor");
	gpf.setConst(true);
	gpf.returnType = TypeInfo(Types::ID::Double);

	gpf.inliner = Inliner::createHighLevelInliner(gpf.id, [](InlineData* b)
	{
		cppgen::Base c;
		c << "return Math.pow(2.0, (double)(this->noteNumber - this->rootNote) / 12.0);";
		return SyntaxTreeInlineParser(b, {}, c).flush();
	});

	st->addJitCompiledMemberFunction(gpf);
	
	{
		FunctionData ef;
		ef.id = st->id.getChildId("isEmpty");
		ef.setConst(true);
		ef.returnType = TypeInfo(Types::ID::Integer);

		ef.inliner = Inliner::createHighLevelInliner(ef.id, [](InlineData* b)
			{
				cppgen::Base c;
				c << "return this->data[0].size() == 0;";
				return SyntaxTreeInlineParser(b, {}, c).flush();
			});

		st->addJitCompiledMemberFunction(ef);
	}

	{
		FunctionData lr;
		lr.id = st->id.getChildId("setLoopRange");
		lr.setConst(true);
		lr.returnType = Types::ID::Void;
		lr.addArgs("index", TypeInfo(Types::ID::Dynamic, false, true));

		lr.inliner = Inliner::createHighLevelInliner(lr.id, [](InlineData* b)
		{
			cppgen::Base c;
			c << "idx.setLoopRange(this->loopRange[0], this->loopRange[1]);";
			return SyntaxTreeInlineParser(b, {"idx"}, c).flush();
		});

		st->addJitCompiledMemberFunction(lr);
	}
	
	{
		auto eType = c.getComplexType(NamespacedIdentifier("HiseEvent"));

		FunctionData fhe;
		fhe.id = st->id.getChildId("fromHiseEvent");
		fhe.addArgs("event", TypeInfo(eType, true, true));
		fhe.returnType = TypeInfo(Types::ID::Void);

		st->addJitCompiledMemberFunction(fhe);

		if (isMono)
			st->injectMemberFunctionPointer(fhe, (void*)NativeSampleDataWrappers::fromHiseEventStatic<1>);
		else
			st->injectMemberFunctionPointer(fhe, (void*)NativeSampleDataWrappers::fromHiseEventStatic<2>);
	}

	{
		FunctionData cf;
		cf.id = st->id.getChildId("clear");
		cf.returnType = TypeInfo(Types::ID::Void);

		st->addJitCompiledMemberFunction(cf);

		if (isMono)
			st->injectMemberFunctionPointer(cf, (void*)NativeSampleDataWrappers::clear<1>);
		else
			st->injectMemberFunctionPointer(cf, (void*)NativeSampleDataWrappers::clear<2>);
	}
	


	ComplexType::Ptr frameType = new SpanType(Types::ID::Float, isMono ? 1 : 2);
	frameType = c.getNamespaceHandler().registerComplexTypeOrReturnExisting(frameType);

	FunctionData subscript;
	subscript.id = st->id.getChildId(FunctionClass::getSpecialSymbol(st->id, FunctionClass::SpecialSymbols::Subscript));
	//subscript.addArgs("idx", TypeInfo(Types::ID::Dynamic, false, false));
	subscript.addArgs("idx", TypeInfo(Types::ID::Dynamic, false, false));
	subscript.returnType = TypeInfo(frameType, false, false);
	subscript.setConst(true);

	subscript.inliner = Inliner::createHighLevelInliner(subscript.id, [frameType, isMono](InlineData* b)
	{
		cppgen::Base c;
		String def;

		def << frameType->toString() << "d = { 0.0f };";
		c << def;

		c << "if(this->data[0].size() != 0)";

		{
			cppgen::StatementBlock sb(c);

				c << "d[0] = this->data[0][idx];";

			if (!isMono)
				c << "d[1] = this->data[1][idx];";
		}
		

		c << "return d;";
		
		return SyntaxTreeInlineParser(b, {"idx"}, c).flush();
	});

	st->addJitCompiledMemberFunction(subscript);

	if (isMono)
		SET_SNEX_DOCS(st, MonoSample);
	else
		SET_SNEX_DOCS(st, StereoSample);
	st->finaliseExternalDefinition();

	jassertEqual(st->getMemberOffset("analysisData"), isMono ? offsetof(MonoSample, analysisData)
	                                                       : offsetof(StereoSample, analysisData));
	jassertEqual(st->getMemberOffset("data"), isMono ? offsetof(MonoSample, data) : offsetof(StereoSample, data));
	auto originalSize = isMono ? sizeof(MonoSample) : sizeof(StereoSample);
	auto objSize = st->getRequiredByteSize();

	jassertEqual(objSize, originalSize);

	return st;
}

snex::jit::ComplexType::Ptr ExternalDataJIT::createComplexType(Compiler& c, const Identifier& id)
{
	ExternalData obj;

	auto st = new StructType(NamespacedIdentifier(id));

	st->addMember("dataType", TypeInfo(Types::ID::Integer));
	st->addMember("numSamples", TypeInfo(Types::ID::Integer));
	st->addMember("numChannels", TypeInfo(Types::ID::Integer));
	st->addMember("isXYZAudioData", TypeInfo(Types::ID::Integer));
	st->addMember("data", TypeInfo(Types::ID::Pointer, true));
	st->addMember("obj", TypeInfo(Types::ID::Pointer, true));
	st->addMember("sampleRate", TypeInfo(Types::ID::Double));
	
	
	st->setDefaultValue("dataType",		InitialiserList::makeSingleList(VariableStorage(0)));
	st->setDefaultValue("numSamples",	InitialiserList::makeSingleList(VariableStorage(0)));
	st->setDefaultValue("numChannels",	InitialiserList::makeSingleList(VariableStorage(0)));
	st->setDefaultValue("data",			InitialiserList::makeSingleList(VariableStorage(nullptr, 0)));
	st->setDefaultValue("obj",			InitialiserList::makeSingleList(VariableStorage(nullptr, 0)));
	st->setDefaultValue("sampleRate",	InitialiserList::makeSingleList(VariableStorage(0.0)));
	st->setDefaultValue("isXYZAudioData", InitialiserList::makeSingleList(VariableStorage(0)));
	
	st->setVisibility("dataType",	 NamespaceHandler::Visibility::Public);
	st->setVisibility("numSamples",	 NamespaceHandler::Visibility::Public);
	st->setVisibility("numChannels", NamespaceHandler::Visibility::Public);
	st->setVisibility("data",		 NamespaceHandler::Visibility::Public);
	st->setVisibility("obj",		 NamespaceHandler::Visibility::Public);
	st->setVisibility("sampleRate",	 NamespaceHandler::Visibility::Public);
	st->setVisibility("isXYZAudioData", NamespaceHandler::Visibility::Private);
	
	auto blockType = c.getNamespaceHandler().getComplexType(NamespacedIdentifier("block"));

	FunctionData rf;
	rf.id = st->id.getChildId("referBlockTo");
	rf.addArgs("destination", TypeInfo(blockType, false, true));
	rf.addArgs("channelIndex", TypeInfo(Types::ID::Integer));
	rf.returnType = TypeInfo(Types::ID::Void);
	
	st->addJitCompiledMemberFunction(rf);
	st->injectMemberFunctionPointer(rf, (void*)NativeExternalDataWrappers::referTo);

	FunctionData df;
	df.id = st->id.getChildId("setDisplayedValue");
	df.addArgs("value", TypeInfo(Types::ID::Double));
	df.returnType = TypeInfo(Types::ID::Void);

	

	st->addJitCompiledMemberFunction(df);
	st->injectMemberFunctionPointer(df, (void*)NativeExternalDataWrappers::setDisplayValueStatic);
	
	FunctionData xyz;
	xyz.id = st->id.getChildId("isXYZ");
	xyz.setConst(true);
	xyz.returnType = Types::ID::Integer;
	xyz.inliner = Inliner::createHighLevelInliner(xyz.id, [](InlineData* b)
	{
		cppgen::Base c;
		c << "return this->isXYZAudioData != 0;";
		return SyntaxTreeInlineParser(b, {}, c).flush();
	});

	st->addJitCompiledMemberFunction(xyz);







	auto eType = c.getComplexType(NamespacedIdentifier("HiseEvent"));
	
	
	{
		auto monoType = c.getComplexType(NamespacedIdentifier("MonoSample"));
		FunctionData getMono;
		getMono.id = st->id.getChildId("getMonoSample");
		getMono.returnType = Types::ID::Integer;
		getMono.addArgs("sample", TypeInfo(monoType, false, true));
		getMono.addArgs("event", TypeInfo(eType, true, true));
		st->addJitCompiledMemberFunction(getMono);
		st->injectMemberFunctionPointer(getMono, (void*)ExternalData::getXYZData<1>);
	}

	{
		auto stereoType = c.getComplexType(NamespacedIdentifier("StereoSample"));
		jassert(stereoType != nullptr);
		FunctionData getStereo;
		getStereo.id = st->id.getChildId("getStereoSample");
		getStereo.returnType = Types::ID::Integer;
		getStereo.addArgs("sample", TypeInfo(stereoType, false, true));
		getStereo.addArgs("event", TypeInfo(eType, true, true));
		st->addJitCompiledMemberFunction(getStereo);
		st->injectMemberFunctionPointer(getStereo, (void*)ExternalData::getXYZData<2>);
	}

	SET_SNEX_DOCS(st, ExternalData);
	st->finaliseExternalDefinition();



	auto originalSize = sizeof(ExternalData);
	auto rSize = st->getRequiredByteSize();

	jassertEqual(rSize, originalSize);
	
	return st;
}

ComplexType::Ptr ExternalFunctionJIT::createComplexType(Compiler& c, const Identifier& id)
{
	ExternalFunction s;

	auto obj = new StructType(NamespacedIdentifier(id));

	ADD_SNEX_PRIVATE_MEMBER(obj, s, unused);
	ADD_SNEX_PRIVATE_MEMBER(obj, s, index);

	obj->addMember("parent",	   TypeInfo(Types::ID::Pointer, true));
	obj->setVisibility("parent",   NamespaceHandler::Visibility::Private);
	obj->setDefaultValue("parent", InitialiserList::makeSingleList(VariableStorage(nullptr, 0)));

	obj->addExternalMemberFunction("init", Wrapper::init);
	obj->addExternalMemberFunction("ping", Wrapper::ping<float>);
	obj->addExternalMemberFunction("ping", Wrapper::ping<int>);
	obj->addExternalMemberFunction("ping", Wrapper::ping<double>);
	obj->addExternalMemberFunction("ping", Wrapper::pingVoid);
	SET_SNEX_DOCS(obj, ExternalFunction);
	        
	return obj->finaliseAndReturn();
}



static Array<FunctionData> getCallbackMethods(StructType& receiver, const Identifier& name)
{
	auto id = receiver.id.getChildId(name);
	FunctionClass::Ptr functions = receiver.getFunctionClass();
	Array<FunctionData> matches;
	functions->addMatchingFunctions(matches, id);
	if (matches.isEmpty())
	{
		int offset = 0;
		ComplexType::Ptr base;
		receiver.findMatchesFromBaseClasses(matches, id, offset, base);
	}
	return matches;
}

#if HISE_INCLUDE_SNEX_PREPROCESSOR
CodeTransformer::Ptr ScriptnodeCallbacks::createParameterTransformer(const String& instanceTypeId, int numVoices, int numParameters)
{
	struct ParameterTransformer : public FreeFunctionAnnotator
	{
		ParameterTransformer(const String& instanceTypeId, int numVoices_, int numParameters)
		{
			instanceTypeString = instanceTypeId + "<" + String(numVoices_) + ">";

			std::vector<int> templateConstants;

			for (int i = 0; i < numParameters; i++)
				templateConstants.push_back(i);

			void(*setParameterPrototype)(double) = nullptr;

			TemplateExpandData td;
			td.function = FunctionData::create("setParameter", setParameterPrototype);
			td.includeTemplateParameter = true;
			td.templateConstants = templateConstants;

			templatedFunctions.add(td);
		}
	};

	return new ParameterTransformer(instanceTypeId, numVoices, numParameters);
}

CodeTransformer::Ptr ScriptnodeCallbacks::createCodeTransformer(const String& instanceTypeId, int numVoices, int numChannels,
	const Array<ID>& allowedCallbacks)
{
	return createWrapper(instanceTypeId, numVoices, numChannels, allowedCallbacks, WrapMode::Callbacks);
}

CodeTransformer::Ptr ScriptnodeCallbacks::createWrapper(const String& instanceTypeId, int numVoices, int numChannels,
                                                      const Array<ID>& allowedCallbacks, WrapMode mode)
{
	struct CallbackTransformer : public FreeFunctionAnnotator
	{
		CallbackTransformer(const String& instanceTypeId, int numVoices_, int numChannels_,
			const Array<ID>& allowedCallbacks_, WrapMode mode_):
		  mode(mode_),
		  numChannels(numChannels_),
		  allowedCallbacks(allowedCallbacks_),
		  classId(NamespacedIdentifier::fromString(instanceTypeId)),
		  numVoices(numVoices_)
		{
			instanceTypeString = instanceTypeId + "<" + String(numVoices_) + ">";
		}

		static bool supports(StructType& receiver, const FunctionData& prototype, int channels)
		{
			if (prototype.id.getIdentifier() == Identifier("connectToRuntimeTarget"))
				return ScriptnodeCallbacks::hasRuntimeTargetCallback(receiver);

			for (const auto& method : getCallbackMethods(receiver, prototype.id.getIdentifier()))
			{
				if (method.templateParameters.isEmpty())
				{
					if (method.matchesArgumentTypes(prototype)) return true;
					continue;
				}
				if (channels == 0 || method.templateParameters.size() != 1 || method.args.size() != 1 ||
				    method.returnType != prototype.returnType) continue;

				auto argument = method.args[0].typeInfo;
				if (argument.isTemplateType()) return true;
				if (channels < 0) continue;
				auto count = TemplateParameter(channels).withId(method.templateParameters[0].argumentId);
				TemplateParameter::List arguments { count };
				Operations::TemplateParameterResolver resolver(arguments);
				if (resolver.processType(argument).wasOk() && argument == prototype.args[0].typeInfo)
					return true;
			}
			return false;
		}

		void processCode(Compiler& c, String& code) override
		{
			// Resolve the actual voice specialization without compiling bodies or running constructors.
			Compiler inspection(c.getGlobalScope());
			inspection.getNamespaceHandler().parameterEnums = c.getNamespaceHandler().parameterEnums;
			auto imports = SnexObjectDatabase::resolveLibraries(inspection, numChannels, c.sourceLibraries);
			SnexObjectDatabase::registerObjects(inspection, numChannels, imports);
			auto r = inspection.parsePreparedDeclarations(code);
			if (r.failed())
			{
				auto text = r.getErrorMessage();
				if (!text.startsWith("Line ")) throw UriError::fail(text);
				auto error = UriError::fail(text.fromFirstOccurrenceOf(":", false, false).trim());
				error.line = text.substring(5).getIntValue();
				error.col = text.fromFirstOccurrenceOf("(", false, false).getIntValue();
				throw error;
			}
			auto type = inspection.getComplexType(classId, { TemplateParameter(numVoices) });
			auto receiver = dynamic_cast<StructType*>(type.get());
			if (receiver == nullptr) throw UriError::fail("Cannot resolve wrapped node " + instanceTypeString);

			if (mode != WrapMode::Properties) appendCallbacks(c, inspection, *receiver, code);
			if (mode != WrapMode::Callbacks) appendProperties(inspection, *receiver, code);
		}

		void appendCallbacks(Compiler& c, Compiler& inspection, StructType& receiver, String& code)
		{
			auto libraries = SnexObjectDatabase::resolveLibraries(c, numChannels, c.sourceLibraries);
			SnexObjectDatabase::registerObjects(c, numChannels, libraries);

			freeFunctions.clearQuick();
			templatedFunctions.clearQuick();

			for (int i = 0; i < (int)ID::numTotalFunctions; i++)
			{
				auto id = (ID)i;
				if (!allowedCallbacks.isEmpty() && !allowedCallbacks.contains(id))
					continue;

				if (id == OptionalOffset) continue;
				auto name = getPrototype(&inspection, id, numChannels).id.getIdentifier();
				for (const auto& method : getCallbackMethods(receiver, name))
				{
					auto result = validateCallback(inspection, method);
					if (result.failed()) throw UriError::fail(result.getErrorMessage());
				}
				if (id == ProcessFrameFunction || id == ProcessFunction)
				{
					for (int channels : { 1, 2, -1 })
						if (supports(receiver, getPrototype(&inspection, id, channels), channels))
							freeFunctions.add(getPrototype(&c, id, channels));
				}
				else if (supports(receiver, getPrototype(&inspection, id, numChannels), 0))
					freeFunctions.add(getPrototype(&c, id, numChannels));
			}

			FreeFunctionAnnotator::processCode(c, code);
			if (c.sourceLibraries.contains("routing"))
			{
				int placement = 0;
				appendCableBindings(receiver, instanceId.toString(), code, placement);
			}
		}

		static void appendCableBindings(StructType& type, const String& path, String& code, int& placement)
		{
			// Resolved member names include inherited and wrapped storage. Walk owned placements,
			// not template arguments or borrowed destinations. Connection forwarding stays explicit.
			if (type.id.toString() == "routing::global_cable")
			{
				auto parameter = type.getMemberComplexType("parameters");
				if (!parameter || parameter->getActualTypeString() == "parameter::empty") return;
				auto suffix = String(placement++);
				code << "\nvoid snexCableValue" << suffix << "(double v) { " << path << ".getParameter().call(v); }\n";
				code << "void snexCableBind" << suffix << "(const CableBinding& b) { " << path << ".endpoint.bind(b); }\n";
				return;
			}
			for (int i = 0; i < type.getNumMembers(); ++i)
			{
				auto name = type.getMemberName(i);
				auto member = type.getMemberTypeInfo(name);
				if (!member.isRef())
					if (auto child = member.getTypedIfComplexType<StructType>())
						appendCableBindings(*child, path + "." + name.toString(), code, placement);
			}
		}

		void appendProperties(Compiler& inspection, StructType& receiver, String& code) const
		{
			using namespace cppgen;

			cppgen::Base builder(Base::OutputType::AddTabs);

			builder.addComment("Static node properties", Base::CommentType::FillTo80Light);

			{
				builder << "static constexpr bool isPolyphonic()";
				cppgen::StatementBlock sb(builder);
				String body;
				body << "return " << (numVoices > 1 ? "true" : "false") << ";";
				builder << body;
			}

			auto emitConstExprFunction = [&](const Identifier& id)
			{
				String f;
				f << "static constexpr ";
				
				if (id == Identifier("getFixChannelAmount"))
					f << "int ";
				else
					f << "bool ";
				
				f << id << "()";
				builder << f;
				cppgen::StatementBlock sb(builder);
				String body;
				body << "return instance." << id << "();";
				builder << body;
			};

			for (auto name : { "isModNode", "hasTail", "isSuspendedOnSilence", "getFixChannelAmount",
			                   "isProcessingHiseEvent", "isNormalisedModulation" })
			{
				for (const auto& m : getCallbackMethods(receiver, name))
				{
					if (m.args.isEmpty() && m.returnType.isStatic() && m.returnType.isConst() &&
					    m.returnType.getType() == Types::ID::Integer)
					{
						emitConstExprFunction(name);
						break;
					}
				}
			}

			ExternalData::forEachType([&](ExternalData::DataType dt)
			{
				auto id = ExternalData::getNumIdentifier(dt);

				auto value = inspection.getNamespaceHandler().getConstantValue(classId.getChildId(id));
				if (value.getType() == Types::ID::Integer)
				{
					String def;
					def << "static constexpr int " << id << " = " << instanceTypeString << "::" << id << ";";
					builder << def;
				}
			});

			code << builder.toString();
		}

		const WrapMode mode;
		const int numChannels;
		const Array<ID> allowedCallbacks;
		const NamespacedIdentifier classId;
		const int numVoices;
	};

	return new CallbackTransformer(instanceTypeId, numVoices, numChannels, allowedCallbacks, mode);
}

CodeTransformer::Ptr ScriptnodeCallbacks::createStaticPropertyTransformer(const SnexCallableObjectBase::CreateData& cd)
{
	return createWrapper(cd.getInstanceId(), cd.isPolyphonic() ? NUM_POLYPHONIC_VOICES : 1,
	                     cd.numChannels, {}, WrapMode::Properties);
}

CodeTransformer::List ScriptnodeCallbacks::createCodeTransformers(const SnexCallableObjectBase::CreateData& cd)
{
	CodeTransformer::List transformers;

	if (cd.context == SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode)
	{
		auto instanceId = cd.getInstanceId();
		auto numChannels = cd.numChannels;

		auto numVoices = cd.isPolyphonic() ? NUM_POLYPHONIC_VOICES : 1;

		transformers.add(createWrapper(instanceId, numVoices, numChannels, {}, WrapMode::Both));

		if (!cd.parameters.empty())
			transformers.add(ScriptnodeCallbacks::createParameterTransformer(instanceId, numVoices, cd.parameters.size()));

	}

	return transformers;
}

#endif // HISE_INCLUDE_SNEX_PREPROCESSOR

int ScriptnodeCallbacks::getParameterCallbackIndex(const String& fname)
{
	return SnexCallableObjectBase::FunctionCollection::ParameterCall::getParameterCallbackIndex(fname);
}

bool ScriptnodeCallbacks::isRuntimeTargetCallback(const FunctionData& f)
{
	if (f.returnType.getType() != Types::ID::Void || f.args.size() != 2 || !f.templateParameters.isEmpty())
		return false;

	const auto& flag = f.args.getReference(0).typeInfo;
	const auto& connection = f.args.getReference(1).typeInfo;
	return flag.getType() == Types::ID::Integer && !flag.isRef() && connection.isConst() && connection.isRef()
	    && connection.isComplexType() && connection.getComplexType()->getActualTypeString() == "runtime_target::connection";
}

Result ScriptnodeCallbacks::validateCallback(Compiler& compiler, const FunctionData& method)
{
	const auto id = getCallbackId(method.id);
	if (id == OptionalOffset) return Result::ok();
	const bool audio = id == ProcessFunction || id == ProcessFrameFunction;
	StringArray expected;
	for (int channels : { 2, 1, -1 })
	{
		auto prototype = getPrototype(&compiler, id, channels);
		expected.add(prototype.getSignature({}, false));
		if (method.returnType != prototype.returnType || method.args.size() != prototype.args.size())
			continue;

		bool matches = true;
		for (int i = 0; i < method.args.size(); ++i)
		{
			auto argument = method.args[i].typeInfo;
			const auto& required = prototype.args[i].typeInfo;
			if (argument.isRef() != required.isRef() || (required.isRef() && argument.isConst() != required.isConst()))
				matches = false;
			if (audio && method.templateParameters.size() == 1)
			{
				if (argument.isTemplateType()) continue;
				if (channels < 0) { matches = false; break; }
				auto count = TemplateParameter(channels).withId(method.templateParameters[0].argumentId);
				TemplateParameter::List arguments { count };
				Operations::TemplateParameterResolver resolver(arguments);
				if (resolver.processType(argument).failed()) matches = false;
			}
			if (argument != required) matches = false;
		}
		if (matches && (method.templateParameters.isEmpty() || (audio && method.templateParameters.size() == 1)))
			return Result::ok();
		if (!audio) break;
	}
	expected.removeDuplicates(false);
	return Result::fail("Invalid callback signature: " + method.getSignature({}, false)
	                    + ". Expected: " + expected.joinIntoString(" or "));
}

bool ScriptnodeCallbacks::hasRuntimeTargetCallback(StructType& receiver)
{
	for (const auto& method : getCallbackMethods(receiver, "connectToRuntimeTarget"))
		if (isRuntimeTargetCallback(method))
			return true;
	return false;
}

ScriptnodeCallbacks::ID ScriptnodeCallbacks::getCallbackId(const NamespacedIdentifier& p)
{
	// This must be handled extra because the enum is behind the numFunctions value
	// (as this is not an obligatory callback that must be defined).
	if (p.getIdentifier() == Identifier("handleModulation"))
		return ScriptnodeCallbacks::ID::HandleModulation;

	if (p.getIdentifier() == Identifier("setExternalData"))
		return ScriptnodeCallbacks::ID::SetExternalDataFunction;

	if (p.getIdentifier() == Identifier("connectToRuntimeTarget"))
		return ScriptnodeCallbacks::ID::ConnectToRuntimeTarget;

	if(p.getIdentifier() == Identifier("getPlotValue"))
		return ScriptnodeCallbacks::ID::GetPlotValue;

	auto l = getIds(p.getParent());

	for (int i = 0; i < l.size(); i++)
	{
		if (l[i] == p)
			return (ScriptnodeCallbacks::ID)i;
	}

	return ScriptnodeCallbacks::ID::OptionalOffset;
}

juce::Array<snex::NamespacedIdentifier> ScriptnodeCallbacks::getIds(const NamespacedIdentifier& p)
{
	Array<NamespacedIdentifier> ids;

	ids.add(p.getChildId("prepare"));
	ids.add(p.getChildId("reset"));
	ids.add(p.getChildId("handleHiseEvent"));
	ids.add(p.getChildId("process"));
	ids.add(p.getChildId("processFrame"));

	return ids;
}

juce::Array<snex::jit::FunctionData> ScriptnodeCallbacks::getAllPrototypes(Compiler* c, int numChannels)
{
	Array<FunctionData> f;

	for (int i = 0; i < OptionalOffset; i++)
	{
		f.add(getPrototype(c, (ID)i, numChannels));
	}

	return f;
}

snex::jit::FunctionData ScriptnodeCallbacks::getPrototype(Compiler* c, ID id, int numChannels)
{
	FunctionData f;

	ComplexType::Ptr p;
	NamespacedIdentifier nid;

	switch (id)
	{
	case PrepareFunction: 
	{
		f.id = NamespacedIdentifier("prepare");
		f.returnType = TypeInfo(Types::ID::Void);

		nid = NamespacedIdentifier("PrepareSpecs");

		if (c != nullptr)
			p = c->getComplexType(nid);
		else
			p = new StructType(nid, {});

		f.addArgs("specs", TypeInfo(p, false, false));
		f.document("Configures the node before processing.", { { "specs", "Audio and voice settings" } });
		break;
	}
		
	case ProcessFunction:
	{
		f.id = NamespacedIdentifier("process");
		f.returnType = TypeInfo(Types::ID::Void);

		if (numChannels == -1)
		{
			NamespacedIdentifier pId("ProcessDataDyn");

			if (c != nullptr)
				f.addArgs("data", TypeInfo(c->getComplexType(pId), false, true));
		}
		else
		{
			NamespacedIdentifier pId("ProcessData");
			TemplateParameter ct(numChannels);
			ct.argumentId = pId.getChildId("NumChannels");
			if (c != nullptr)
				f.addArgs("data", TypeInfo(c->getComplexType(pId, ct), false, true));
		}

		if (c != nullptr)
			f.document("Processes a block in place.", { { "data", "Audio channels and events" } });
		break;
	}
	case ResetFunction:
		f.id = NamespacedIdentifier("reset");
		f.returnType = TypeInfo(Types::ID::Void);
		f.document("Clears the node's processing state.");
		break;
	case ProcessFrameFunction:
	{
		f.id = NamespacedIdentifier("processFrame");
		f.returnType = TypeInfo(Types::ID::Void);


		if (numChannels == -1)
		{
			NamespacedIdentifier pId("block");

			if (c != nullptr)
				f.addArgs("data", TypeInfo(c->getComplexType(pId), false, true));
		}
		else
		{
			ComplexType::Ptr t = new SpanType(TypeInfo(Types::ID::Float), numChannels);

			if (c != nullptr)
				f.addArgs("frame", TypeInfo(c->registerExternalComplexType(t), false, true));
		}

		if (c != nullptr)
			f.document("Processes one sample across all channels.",
				{ { numChannels == -1 ? "data" : "frame", "Writable frame with one sample per channel" } });
		break;
	}
	case HandleEventFunction:
	{
		f.id = NamespacedIdentifier("handleHiseEvent");
		f.returnType = TypeInfo(Types::ID::Void);

		nid = NamespacedIdentifier("HiseEvent");

		if (c != nullptr)
			p = c->getComplexType(nid, {});
		else
			p = new StructType(nid);

		f.addArgs("e", TypeInfo(p, false, true));
		f.document("Handles an incoming event.", { { "e", "Event to inspect or modify" } });
		break;
	}
	case HandleModulation:
	{
		f.id = NamespacedIdentifier("handleModulation");
		f.returnType = TypeInfo(Types::ID::Integer);
		f.addArgs("value", TypeInfo(Types::ID::Double, false, true));
		f.document("Reports changes to the node's modulation output.",
			{ { "$returnType", "Nonzero if the output changed" }, { "value", "Receives the new output" } });
		break;
	}
	case GetPlotValue:
	{
		f.id = NamespacedIdentifier("getPlotValue");
		f.returnType = TypeInfo(Types::ID::Double);
		f.addArgs("getMagnitude", TypeInfo(Types::ID::Integer));
		f.addArgs("freqNormalised", TypeInfo(Types::ID::Double));
		f.document("Samples the node's frequency response.",
			{ { "$returnType", "Response at the requested frequency" },
			  { "getMagnitude", "Nonzero for magnitude, zero for phase" },
			  { "freqNormalised", "Normalised frequency" } });
		break;
	}
	case ConnectToRuntimeTarget:
	{
		f.id = NamespacedIdentifier("connectToRuntimeTarget");
		f.returnType = Types::ID::Void;
		nid = NamespacedIdentifier::fromString("runtime_target::connection");
		if (c != nullptr)
			p = c->getComplexType(nid);
		else
			p = new StructType(nid);
		f.addArgs("addConnection", Types::ID::Integer);
		f.addArgs("connection", TypeInfo(p, true, true));
		f.document("Connects or disconnects a host-owned runtime target.",
			{ { "addConnection", "Nonzero to connect" }, { "connection", "Borrowed host connection" } });
		break;
	}
	case SetExternalDataFunction:
	{
		f.id = NamespacedIdentifier("setExternalData");
		f.returnType = Types::ID::Void;

		nid = NamespacedIdentifier("ExternalData");

		if (c != nullptr)
			p = c->getComplexType(nid, {});
		else
			p = new StructType(nid);

		f.addArgs("data", TypeInfo(p, true, true));
		f.addArgs("index", Types::ID::Integer);
		f.document("Binds or updates a host resource.",
			{ { "data", "External resource descriptor" }, { "index", "Resource slot" } });
		break;
	}
	}

	return f;
}





}
}
