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


void SnexObjectDatabase::registerObjects(Compiler& c, int numChannels, const LibraryBuilderBase::List& libraries)
{
	if (c.snexLibraryChannelCount != -1)
		return;

	NamespaceHandler::InternalSymbolSetter iss(c.getNamespaceHandler());

	InbuiltTypeLibraryBuilder iBuilder(c, numChannels);
	iBuilder.registerTypes();

	IndexLibrary indexBuilder(c, numChannels);
	indexBuilder.registerTypes();

	for (auto l : libraries)
		l->registerTypes();


	c.snexLibraryChannelCount = numChannels;
}

LibraryBuilderBase::List SnexObjectDatabase::parseIncludes(Compiler& c, int numChannels, const String& code, bool throwOnError)
{
	LibraryBuilderBase::List all;
	LibraryBuilderBase::List included;

	all.add(new MathNodeLibrary(c, numChannels));
	all.add(new CoreNodeLibrary(c, numChannels));
	all.add(new FxNodeLibrary(c, numChannels));
	all.add(new DataLibraryBuilder(c, numChannels));
	all.add(new ContainerLibraryBuilder(c, numChannels));
	all.add(new WrapLibraryBuilder(c, numChannels));
	all.add(new SampleAnalysisLibraryBuilder(c, numChannels));

	Array<Identifier> idList;

	for (auto lib : all)
		idList.add(lib->getFactoryId());

	auto realList = getAvailableLibraryList();

#if JUCE_DEBUG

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

	Array<std::pair<int, Identifier>> list;

	try
	{
		Preprocessor pp(code);
		pp.setIncludableLibraryNamespaces(idList);
		pp.addDefinitionsFromScope(c.getGlobalScope().getPreprocessorDefinitions());
		pp.process();
		list = pp.getIncludedLibraries();
	}
	catch (ParserHelpers::Error& e)
	{
		if (throwOnError)
		{
			auto u = UriError::fail(e.errorMessage);

			u.fillLocation(c.getGlobalScope().getLocation());
			e.location.calculatePosition(true, true);
			u.line = e.location.getLine();
			u.col = e.location.getColNumber();
			u.charIndex = e.location.location - e.location.program;
			throw u;
		}
		
		return {};
	}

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

Array<Identifier> SnexObjectDatabase::getAvailableLibraryList()
{
	Array<Identifier> idList;

	idList.add(Identifier("math")); //MathNodeLibrary(c, numChannels));
	idList.add(Identifier("core")); //CoreNodeLibrary(c, numChannels));
	idList.add(Identifier("fx")); //FxNodeLibrary(c, numChannels));
	idList.add(Identifier("data")); //DataLibraryBuilder(c, numChannels));
	idList.add(Identifier("container")); //ContainerLibraryBuilder(c, numChannels));
	idList.add(Identifier("wrap")); //WrapLibraryBuilder(c, numChannels));
	idList.add(Identifier("sample_analysis"));

	return idList;
}


snex::jit::ComplexType::Ptr PrepareSpecsJIT::createComplexType(Compiler& c, const Identifier& id)
{
	PrepareSpecs obj;

	auto st = new StructType(NamespacedIdentifier(id));
	st->apiDescription = "Sample rate, maximum block size and channel count supplied to `prepare()`.";
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, sampleRate,
		"Processing rate in Hz. Recalculate time and frequency coefficients whenever `prepare` runs.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, blockSize,
		"Maximum number of samples per channel passed to `process`. Use this to size scratch buffers in `prepare`. "
		"Callbacks can be shorter, so use `getNumSamples()` on the current block for loop bounds.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, numChannels,
		"Number of audio channels this node will process. Allocate per-channel state for this many channels.");

	auto ptr = (void*)obj.voiceIndex;

	st->addExternalMember("voiceIndex", obj, ptr, NamespaceHandler::Visibility::Private);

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
	st->apiDescription = "FFT layout and timing for the current spectral frame.";
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, fftSize,
		"Time-domain samples per transform. Use `numBins` instead when iterating over the spectrum.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, numBins,
		"Bins per spectral plane, including DC at index 0 and Nyquist at `numBins - 1`.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, hopSize,
		"Nominal spacing in samples for the configured overlap. Actual frame spacing can differ.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, frameIndex, "Zero-based frame number since the last reset.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, sampleRate, "Audio sample rate in Hz, not the spectral frame rate.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, inputPosition, "Start of the analysis window in samples.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, outputPosition,
		"Start of the synthesis window in samples, before latency compensation.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, inputDelta, "Samples moved since the previous analysis window.");
	ADD_SNEX_DOCUMENTED_MEMBER(st, obj, outputDelta, "Samples moved since the previous synthesis window.");

	// Keep the arithmetic visible to MIR instead of binding opaque native calls.
	auto add = [st](const char* name, const char* summary, FunctionData::DocPairs fields,
	                const char* expression, const char* arg = nullptr, ID type = ID::Integer)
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

		f.document(summary, fields);
		f.inliner = Inliner::createHighLevelInliner(f.id, [args, expression](InlineData* b)
		{
			cppgen::Base code;
			code << "return " << expression << ";";
			return SyntaxTreeInlineParser(b, args, code).flush();
		});
		st->addJitCompiledMemberFunction(f);
	};

	add("getBinFrequency", "Converts a bin index to its centre frequency.",
	    { { "$returnType", "Frequency in Hz" }, { "bin", "Zero-based bin index" } },
	    "this->fftSize > 0 ? (double)bin * (this->sampleRate / (double)this->fftSize) : 0.0", "bin");
	add("getBinIndex", "Converts a frequency to a fractional bin position.",
	    { { "$returnType", "Bin index without rounding" }, { "frequency", "Frequency in Hz" } },
	    "this->sampleRate > 0.0 ? frequency * (double)this->fftSize / this->sampleRate : 0.0", "frequency", ID::Double);
	add("getFrequencyResolution", "Measures the spacing between adjacent bins.",
	    { { "$returnType", "Sample rate divided by FFT size, in Hz" } },
	    "this->fftSize > 0 ? this->sampleRate / (double)this->fftSize : 0.0");
	add("getExpectedPhaseAdvance", "Predicts phase rotation over the input frame interval.",
	    { { "$returnType", "Unwrapped phase advance in radians" }, { "bin", "Zero-based bin index" } },
	    "this->fftSize > 0 ? 2.0 * Math.PI * (double)bin * this->inputDelta / (double)this->fftSize : 0.0", "bin");
	add("getInputTime", "Converts the input sample position to time.",
	    { { "$returnType", "Input time in seconds" } },
	    "this->sampleRate > 0.0 ? this->inputPosition / this->sampleRate : 0.0");
	add("getOutputTime", "Converts the output sample position to time.",
	    { { "$returnType", "Output time in seconds" } },
	    "this->sampleRate > 0.0 ? this->outputPosition / this->sampleRate : 0.0");
	st->finaliseExternalDefinition();
	return st;
}

snex::jit::ComplexType::Ptr SampleDataJIT::createComplexType(Compiler& c, const Identifier& id)
{
	bool isMono = id == Identifier("MonoSample");

	auto st = new StructType(NamespacedIdentifier(id));
	st->apiDescription = "Borrowed sample channels with note, velocity, pitch and loop information.";

	auto blockType = c.getComplexType(NamespacedIdentifier("block"));

	

	ComplexType::Ptr spanType = new SpanType(TypeInfo(blockType, false, false), isMono ? 1 : 2);
	spanType = c.getNamespaceHandler().registerComplexTypeOrReturnExisting(spanType);

	ComplexType::Ptr loopRangeType = new SpanType(TypeInfo(Types::ID::Integer), 2,
		Types::span<int, 2, 8>::alignment());
	loopRangeType = c.getNamespaceHandler().registerComplexTypeOrReturnExisting(loopRangeType);

	st->addMember("rootNote", TypeInfo(Types::ID::Double),
		"MIDI note at which the sample plays at its original pitch. A cleared sample has a root note of -1.");
	st->addMember("noteNumber", Types::ID::Double,
		"Requested MIDI pitch. The difference from `rootNote` determines the transposition in semitones.");
	st->addMember("loopRange", TypeInfo(loopRangeType), "Loop start and exclusive end in samples.");
	st->addMember("velocity", Types::ID::Integer, "MIDI velocity used to select a sample layer.");
	st->addMember("roundRobin", Types::ID::Integer, "Round-robin group requested for sample selection. Defaults to 1.");
	st->addMember("analysisData", TypeInfo(Types::ID::Pointer, true));
	st->setDefaultValue("analysisData", InitialiserList::makeSingleList(VariableStorage(nullptr, 0)));
	st->setVisibility("analysisData", NamespaceHandler::Visibility::Private);
	st->addMember("data", TypeInfo(spanType), "Sample buffers indexed by channel, then by sample position.");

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

	gpf.document("Transposes the sample from its root note to the requested note.",
		{ { "$returnType", "Playback speed ratio, with 1 at the root note" } });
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

		ef.document("Checks the first audio channel.", { { "$returnType", "1 if it has no samples, otherwise 0" } });
		st->addJitCompiledMemberFunction(ef);
	}

	{
		FunctionData lr;
		lr.id = st->id.getChildId("setLoopRange");
		lr.setConst(true);
		lr.returnType = Types::ID::Void;
		lr.addArgs("idx", TypeInfo(Types::ID::Dynamic, false, true));

		lr.inliner = Inliner::createHighLevelInliner(lr.id, [](InlineData* b)
		{
			cppgen::Base c;
			c << "idx.setLoopRange(this->loopRange[0], this->loopRange[1]);";
			return SyntaxTreeInlineParser(b, {"idx"}, c).flush();
		});

		lr.document("Copies the sample loop boundaries to a looped index.",
			{ { "index", "Index to configure" } });
		st->addJitCompiledMemberFunction(lr);
	}
	
	{
		auto eType = c.getComplexType(NamespacedIdentifier("HiseEvent"));

		FunctionData fhe;
		fhe.id = st->id.getChildId("fromHiseEvent");
		fhe.addArgs("e", TypeInfo(eType, true, true));
		fhe.returnType = TypeInfo(Types::ID::Void);

		fhe.document("Updates the sample selection from an event.", { { "event", "Source MIDI event" } });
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

		cf.document("Clears the sample view without deleting the source audio.");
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

	st->addMember("dataType", TypeInfo(Types::ID::Integer), "Identifies the kind of external resource attached.");
	st->addMember("numSamples", TypeInfo(Types::ID::Integer), "Resource length, not the current audio block size.");
	st->addMember("numChannels", TypeInfo(Types::ID::Integer), "Channel count of the resource, not the output bus.");
	st->addMember("isXYZAudioData", TypeInfo(Types::ID::Integer));
	st->addMember("data", TypeInfo(Types::ID::Pointer, true), "Borrowed storage whose layout depends on `dataType`.");
	st->addMember("obj", TypeInfo(Types::ID::Pointer, true), "Opaque handle to the backing resource.");
	st->addMember("sampleRate", TypeInfo(Types::ID::Double),
		"Source audio rate in Hz. It can differ from the processing rate in `PrepareSpecs`.");
	
	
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
	rf.addArgs("b", TypeInfo(blockType, false, true));
	rf.addArgs("index", TypeInfo(Types::ID::Integer));
	rf.returnType = TypeInfo(Types::ID::Void);
	
	st->apiDescription = "A view of a host resource. Hold a `DataReadLock` while accessing its contents.";
	rf.document("Points a block at the resource without copying. Keep the read lock for the view's lifetime.",
		{ { "destination", "Block to redirect" }, { "channelIndex", "Zero-based channel to read" } });
	st->addJitCompiledMemberFunction(rf);
	st->injectMemberFunctionPointer(rf, (void*)NativeExternalDataWrappers::referTo);

	FunctionData df;
	df.id = st->id.getChildId("setDisplayedValue");
	df.addArgs("value", TypeInfo(Types::ID::Double));
	df.returnType = TypeInfo(Types::ID::Void);

	

	df.document("Updates the resource's display position.", { { "value", "Position to show in the UI" } });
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

	xyz.document("Checks for a sample map rather than a single audio file.",
		{ { "$returnType", "1 for XYZ data, otherwise 0" } });
	st->addJitCompiledMemberFunction(xyz);







	auto eType = c.getComplexType(NamespacedIdentifier("HiseEvent"));
	
	
	{
		auto monoType = c.getComplexType(NamespacedIdentifier("MonoSample"));
		FunctionData getMono;
		getMono.id = st->id.getChildId("getMonoSample");
		getMono.returnType = Types::ID::Integer;
		getMono.addArgs("d", TypeInfo(monoType, false, true));
		getMono.addArgs("e", TypeInfo(eType, true, true));
		getMono.document("Selects a mono sample for an event.",
			{ { "$returnType", "1 on success, otherwise 0" }, { "sample", "Receives the borrowed sample" },
			  { "event", "Event used to select the sample" } });
		st->addJitCompiledMemberFunction(getMono);
		st->injectMemberFunctionPointer(getMono, (void*)ExternalData::getXYZData<1>);
	}

	{
		auto stereoType = c.getComplexType(NamespacedIdentifier("StereoSample"));
		jassert(stereoType != nullptr);
		FunctionData getStereo;
		getStereo.id = st->id.getChildId("getStereoSample");
		getStereo.returnType = Types::ID::Integer;
		getStereo.addArgs("d", TypeInfo(stereoType, false, true));
		getStereo.addArgs("e", TypeInfo(eType, true, true));
		getStereo.document("Selects a stereo sample for an event.",
			{ { "$returnType", "1 on success, otherwise 0" }, { "sample", "Receives the borrowed sample" },
			  { "event", "Event used to select the sample" } });
		st->addJitCompiledMemberFunction(getStereo);
		st->injectMemberFunctionPointer(getStereo, (void*)ExternalData::getXYZData<2>);
	}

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

	obj->apiDescription = "A callback selected from the host's external function map.";
	obj->addDocumentedMethod("init", Wrapper::init, "Binds a callback from the function map.",
		{ { "map", "Host function map" }, { "index", "Function slot" } });
	auto ping = [obj](auto fn)
	{
		obj->addDocumentedMethod("ping", fn, "Invokes the bound callback.",
			{ { "value", "Argument passed to the host" } });
	};
	ping(Wrapper::ping<float>);
	ping(Wrapper::ping<int>);
	ping(Wrapper::ping<double>);
	ping(Wrapper::pingVoid);
	        
	return obj->finaliseAndReturn();
}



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
	struct CallbackTransformer : public FreeFunctionAnnotator
	{
		CallbackTransformer(const String& instanceTypeId, int numVoices_, int numChannels_,
			const Array<ID>& allowedCallbacks_):
		  numChannels(numChannels_),
		  allowedCallbacks(allowedCallbacks_),
		  instanceId(instanceTypeId)
		{
			instanceTypeString = instanceTypeId + "<" + String(numVoices_) + ">";
		}

		static LibraryNodeBase::ChannelConfig getChannelConfig(UriLocationTree::Ptr pf)
		{
			if (auto firstParameter = pf->getChild(0))
			{
				if (firstParameter->category == Identifier("template-parameter"))
				{
					auto isInt = (bool)firstParameter->data->getProperty("isIntegerParameter");

					if (isInt)
						return LibraryNodeBase::ChannelConfig::StereoMono;
					else
						return LibraryNodeBase::ChannelConfig::All;
				}

				auto ptr = dynamic_cast<ComplexType*>(firstParameter->data->getProperty("typeInfo").getObject());

				if (auto sp = dynamic_cast<SpanType*>(ptr))
				{
					auto numElements = sp->getNumElements();

					if (numElements == 1)
						return LibraryNodeBase::ChannelConfig::Mono;
					if (numElements == 2)
						return LibraryNodeBase::ChannelConfig::Stereo;
					
					return LibraryNodeBase::ChannelConfig::Dynamic;
				}

				if (auto dyn = dynamic_cast<DynType*>(ptr))
					return LibraryNodeBase::ChannelConfig::Dynamic;
				
				if (auto st = dynamic_cast<StructType*>(ptr))
				{
					if (st->id.id == Identifier("ProcessDataDyn"))
						return LibraryNodeBase::ChannelConfig::Dynamic;

					if (st->id.id == Identifier("ProcessData"))
					{
						auto nc = st->getTemplateInstanceParameters()[0].constant;

						if (nc == 1)
							return LibraryNodeBase::ChannelConfig::Mono;
						if (nc == 2)
							return LibraryNodeBase::ChannelConfig::Stereo;

						return LibraryNodeBase::ChannelConfig::Dynamic;
					}
				}
			}

			return LibraryNodeBase::ChannelConfig::Dynamic;
		}

		void processCode(Compiler& c, String& code)
		{
			int processChannelConfig = 0;
			int frameChannelConfig = 0;
			
			if (auto tree = Diagnostics::buildDiagnosticTree({ code, c.getGlobalScope().getLocation(), numChannels }))
			{
				if (auto classTree = tree->getSubTreeWithId(instanceId, true))
				{
					for (auto c : *classTree)
					{
						if (c->id == Identifier("process"))
							processChannelConfig |= (int)getChannelConfig(c);

						if (c->id == Identifier("processFrame"))
							frameChannelConfig |= (int)getChannelConfig(c);
					}
				}
			}

			auto libraries = SnexObjectDatabase::parseIncludes(c, numChannels, code, false);
			SnexObjectDatabase::registerObjects(c, numChannels, libraries);

			freeFunctions.clearQuick();
			templatedFunctions.clearQuick();

			for (int i = 0; i < (int)ID::numTotalFunctions; i++)
			{
				auto id = (ID)i;
				if (!allowedCallbacks.isEmpty() && !allowedCallbacks.contains(id))
					continue;

				auto fData = getPrototype(&c, id, numChannels);
				auto sigStart = fData.getSignature().upToFirstOccurrenceOf("(", true, true);

				if (!code.contains(sigStart))
					continue;

				if (id == ProcessFrameFunction || id == ProcessFunction)
				{
					auto mask = id == ProcessFrameFunction ? frameChannelConfig : processChannelConfig;

					if (mask & (int)LibraryNodeBase::ChannelConfig::Mono)
					{
						TemplateExpandData td;
						td.function = getPrototype(&c, id, 1);
						td.includeTemplateParameter = false;
						td.templateConstants = { 1 };
						templatedFunctions.add(td);
					}

					if (mask & (int)LibraryNodeBase::ChannelConfig::Stereo)
					{
						TemplateExpandData td;
						td.function = getPrototype(&c, id, 2);
						td.includeTemplateParameter = false;
						td.templateConstants = { 2 };
						templatedFunctions.add(td);
					}

					if (mask & (int)LibraryNodeBase::ChannelConfig::Dynamic)
					{
						fData = getPrototype(&c, id, -1);
						freeFunctions.add(fData);
					}
				}
				else
				{
					freeFunctions.add(fData);
				}
			}

			FreeFunctionAnnotator::processCode(c, code);
		}

		String instanceId;
		const int numChannels;
		const Array<ID> allowedCallbacks;
	};

	return new CallbackTransformer(instanceTypeId, numVoices, numChannels, allowedCallbacks);
}

CodeTransformer::Ptr ScriptnodeCallbacks::createStaticPropertyTransformer(const SnexCallableObjectBase::CreateData& cd)
{
	struct StaticNodePropertyTransformer : public CodeTransformer
	{
		StaticNodePropertyTransformer(const SnexCallableObjectBase::CreateData& cd_):
		  cd(cd_)
		{}

		void processCode(Compiler& c, String& code) override
		{
			using namespace cppgen;

			cppgen::Base builder(Base::OutputType::AddTabs);

			builder.addComment("Static node properties", Base::CommentType::FillTo80Light);

			std::vector<Identifier> constexprClassMethods;
			std::map<Identifier, int> internalProperties;

			if (auto tree = Diagnostics::buildDiagnosticTree({ code, c.getGlobalScope().getLocation(), cd.numChannels }))
			{
				if (auto classTree = tree->getSubTreeWithId(cd.getInstanceId(), true))
				{
					for (auto c : *classTree)
					{
						auto isConstExpr = [](UriLocationTree& t)
						{
							return t.data->getProperty("isConst") &&
							 	   t.data->getProperty("isStatic") &&
								   (t.data->getProperty("typeInfo").toString() == "int");
						};

						if (c->category == Identifier("function") && isConstExpr(*c))
						{
							constexprClassMethods.push_back(c->id);
						}

						if (c->category == Identifier("variable") && isConstExpr(*c))
						{
							internalProperties[c->id] = (int)c->data->getProperty("Value");
						}
					}
				}
			}

			auto numVoices = cd.isPolyphonic() ? NUM_POLYPHONIC_VOICES : 1;

			String classId;
			classId << cd.getInstanceId() + "<" + String(numVoices) << ">";

			{
				builder << "static constexpr bool isPolyphonic()";
				cppgen::StatementBlock sb(builder);
				String body;
				body << "return " << (cd.isPolyphonic() ? "true" : "false") << ";";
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

			for (const auto& id : constexprClassMethods)
			{
				if(id == Identifier("isModNode")) emitConstExprFunction(id);
				if(id == Identifier("hasTail")) emitConstExprFunction(id);
				if(id == Identifier("isSuspendedOnSilence")) emitConstExprFunction(id);
				if(id == Identifier("getFixChannelAmount")) emitConstExprFunction(id);
				if(id == Identifier("isProcessingHiseEvent")) emitConstExprFunction(id);
				if(id == Identifier("isNormalisedModulation")) emitConstExprFunction(id);
			}

			ExternalData::forEachType([&](ExternalData::DataType dt)
			{
				auto id = ExternalData::getNumIdentifier(dt);

				if (internalProperties.find(id) != internalProperties.end())
				{
					String def;
					def << "static constexpr int " << id << " = " << classId << "::" << id << ";";
					builder << def;
				}
			});

			code << builder.toString();
		}

		const SnexCallableObjectBase::CreateData cd;
	};

	return new StaticNodePropertyTransformer(cd);
}

CodeTransformer::List ScriptnodeCallbacks::createCodeTransformers(const SnexCallableObjectBase::CreateData& cd)
{
	CodeTransformer::List transformers;

	if (cd.context == SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode)
	{
		auto instanceId = cd.getInstanceId();
		auto numChannels = cd.numChannels;

		auto numVoices = cd.isPolyphonic() ? NUM_POLYPHONIC_VOICES : 1;

		transformers.add(ScriptnodeCallbacks::createCodeTransformer(instanceId, numVoices, numChannels));

		if (!cd.parameters.empty())
			transformers.add(ScriptnodeCallbacks::createParameterTransformer(instanceId, numVoices, cd.parameters.size()));

		transformers.add(createStaticPropertyTransformer(cd));

	}

	return transformers;
}

int ScriptnodeCallbacks::getParameterCallbackIndex(const String& fname)
{
	if (fname.startsWith("setParameter"))
		return fname.getTrailingIntValue();

	return -1;
}

ScriptnodeCallbacks::ID ScriptnodeCallbacks::getCallbackId(const NamespacedIdentifier& p)
{
	// This must be handled extra because the enum is behind the numFunctions value
	// (as this is not an obligatory callback that must be defined).
	if (p.getIdentifier() == Identifier("handleModulation"))
		return ScriptnodeCallbacks::ID::HandleModulation;

	if (p.getIdentifier() == Identifier("setExternalData"))
		return ScriptnodeCallbacks::ID::SetExternalDataFunction;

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

#if 0
snex::jit::Inliner::Ptr SnexNodeBase::createInliner(const NamespacedIdentifier& id, const Array<void*>& functions)
{
	return Inliner::createAsmInliner(id, [id, functions](InlineData* b)
	{
		auto d = b->toAsmInlineData();

		FunctionData f;
		f.returnType = TypeInfo(Types::ID::Void);
		f.id = id;
		auto tp = d->templateParameters[0];

		int c = 2;

		f.function = functions[c];

		d->gen.emitFunctionCall(d->target, f, d->object, d->args);

		return Result::ok();
	});
}





TypeInfo SnexNodeBase::Wrappers::createFrameType(const SnexTypeConstructData& cd)
{
	ComplexType::Ptr st = new SpanType(TypeInfo(Types::ID::Float), cd.numChannels);

	return TypeInfo(cd.c.getNamespaceHandler().registerComplexTypeOrReturnExisting(st), false, true);
}

#endif




}
}
