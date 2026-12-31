#include "snex_Session.h"
namespace snex
{

std::pair<bool, String> SnexSession::FileCodeProvider::getContent(const String& uri) const
{
	if (uri == getUri() && file.existsAsFile())
		return { true, file.loadFileAsString() };

	return { false, "Unknown SNEX source: " + uri };
}

SnexSession::ValueCodeProvider::ValueCodeProvider(Value& source, const String& uri_, const Identifier& instanceId_) :
	uri(uri_),
	instanceId(instanceId_)
{
	value.referTo(source);
}

std::pair<bool, String> SnexSession::ValueCodeProvider::getContent(const String& requestedUri) const
{
	if (requestedUri == uri)
		return { true, value.toString() };

	return { false, "Unknown SNEX source: " + requestedUri };
}

SnexSession::SnexSession(const CreateData& cd, std::unique_ptr<CodeProvider> source_):
	SnexCallableObjectBase(cd),
	source(std::move(source_)),
	errorProvider(*this),
	useInterpreter(false)
{
	getGlobalScope().getPolyHandler()->setEnabled(true);

	jassert(source != nullptr);
	jassert(cd.getProcessorId().isNotEmpty());
	jassert(cd.numChannels > 0);

	scope.projectNodes = cd.projectNodes;
	scope.setPreprocessorDefinitions(cd.preprocessors);
	scope.setUriClasses(&errorProvider, this, getBaseLocation());

	auto transformers = ScriptnodeCallbacks::createCodeTransformers(cd);

	for (auto transformer : transformers)
		scope.registerCodeTransformer(transformer);

	if (cd.optimizations.isEmpty())
	{
		for (auto o : OptimizationIds::Helpers::getAllIds())
			scope.addOptimization(o);
	}
	else
	{
		for (auto o : cd.optimizations)
			scope.addOptimization(o);
	}
}

void SnexSession::registerCallbacks()
{
	// The factory creates the session before HiseScript registers runtime functions.
}

void SnexSession::refreshCallables()
{
	functionMap.clear();
	scriptnodeFunctions.clear();

	for (const auto& item : getCallables())
		functionMap.push_back({ item.first, item.second });

	bumpCompileCounter();

	if (cd.context != CreateData::Context::RawFunctions)
	{
		lastCompileResult = initialiseScriptnodeFunctions();

		if (lastCompileResult.failed())
			functionMap.clear();
	}
}

void SnexSession::clearRuntimeCallables()
{
	functionMap.clear();

	this->scriptnodeFunctions.clear();

	bumpCompileCounter();

	{
		const juce::ScopedLock lock(breakpointLock);
#if SNEX_INTERPRETER_BACKEND
		if (currentInterpreter != nullptr)
			currentInterpreter->setBreakpointChecksEnabled(false);
		currentInterpreter = nullptr;
#endif
		setExecutor(nullptr);
	}

	interpreterObject = {};
	jitObject = {};
	mainClassType = nullptr;
	lastCompileResult = Result::ok();
	
	SnexCallableObjectBase::clearRuntimeCallables();
	scope.clearDebugMessages();
	errorProvider.logLocationTree(nullptr, sendNotificationAsync);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Debug);
	refreshBreakpointAttachments();

	for (auto s : hiseRuntimeClasses)
		getGlobalScope().deregisterObject(s);

	hiseRuntimeClasses.clear();

	runtimeCallablesFinalised = false;
}

void SnexSession::finaliseRuntimeCallables()
{
	if (runtimeCallablesFinalised)
		return;

	ReferenceCountedArray<jit::FunctionClass> newClasses;
	try
	{
		newClasses = scope.addRuntimeCallables(runtimeCallables);
	}
	catch (const String& error)
	{
		throw convertToUriError(Result::fail(error));
	}

	for (auto c : newClasses)
		hiseRuntimeClasses.add(c->getClassName());

	newClasses.clear();

	auto ok = compileFromSource();

	if (!ok.wasOk())
	{
		for (auto c : hiseRuntimeClasses)
			getGlobalScope().deregisterObject(c);

		hiseRuntimeClasses.clear();
		throw convertToUriError(ok);
	}

	runtimeCallablesFinalised = true;
}

Result SnexSession::initialiseScriptnodeFunctions()
{
	if (!lastCompileResult.wasOk())
		return lastCompileResult;

	if (isUsingInterpreter())
		return interpreterObject.initialiseScriptnodeFunctions(this->scriptnodeFunctions);
	else
		return jitObject.initialiseScriptnodeFunctions(this->scriptnodeFunctions);
}

std::pair<bool, String> SnexSession::getUriContent(const String& uri) const
{
	return source->getContent(uri);
}

hise::UriLocation SnexSession::getBaseLocation() const
{
	return cd.url.second;
}

void SnexSession::sourceChanged()
{
	{
		const juce::ScopedLock lock(breakpointLock);
#if SNEX_INTERPRETER_BACKEND
		if (currentInterpreter != nullptr)
			currentInterpreter->setBreakpointChecksEnabled(false);
		currentInterpreter = nullptr;
#endif
	}
	refreshBreakpointAttachments();
	errorProvider.logLocationTree(nullptr, sendNotificationAsync);
	errorProvider.clearUriErrors(hise::UriError::Compilation);
	errorProvider.clearUriErrors(hise::UriError::Runtime);
	scope.setUriClasses(&this->errorProvider, this, getBaseLocation());
}

void SnexSession::setUseInterpreter(bool shouldUseInterpreter)
{
	if (isUsingInterpreter() == shouldUseInterpreter)
		return;

	useInterpreter = shouldUseInterpreter;

	scope.clearOptimizations();

	if (!cd.optimizations.isEmpty())
	{
		for (auto o : cd.optimizations)
			scope.addOptimization(o);
	}
	else if (!useInterpreter)
	{
		for (auto o : OptimizationIds::Helpers::getAllIds())
			scope.addOptimization(o);
	}

	{
		const juce::ScopedLock lock(breakpointLock);
#if SNEX_INTERPRETER_BACKEND
		updateBreakpointChecksUnderLock();
#endif
	}
	errorProvider.clearUriErrors(hise::UriError::Runtime);
	errorProvider.clearUriErrors(hise::UriError::Debug);
	if (interpreterObject && jitObject)
		refreshCallables();

	for (auto bl : backendListeners)
	{
		if (bl != nullptr)
			bl->onBackendSelection(shouldUseInterpreter);
	}
}

UriError SnexSession::convertToUriError(const Result& r)
{
	auto error = r.getErrorMessage();

	if (error.startsWith("Line "))
	{
		error = error.fromFirstOccurrenceOf("Line ", false, false);
		UriError e;
		e.fillLocation(getBaseLocation());
		e.errorType = UriError::Error;
		e.line = error.getIntValue();
		error = error.fromFirstOccurrenceOf("(", false, false);
		e.col = error.getIntValue();
		e.errorMessage = error.fromFirstOccurrenceOf(":", false, false);
		return e;
	}
	else
	{
		auto e = UriError::fail(error);
		e.fillLocation(getBaseLocation());
		return e;
	}
}

Result SnexSession::compileFromSource()
{
	auto content = getUriContent(source->getUri());

	if (!content.first)
		return Result::fail("Can't resolve " + source->getUri());

	if (content.first)
		return compile(content.second);

	lastCompileResult = Result::fail(content.second);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Diagnostics);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	reportCompilationError(lastCompileResult.getErrorMessage());
	return lastCompileResult;
}

Result SnexSession::compile(const String& sourceText)
{
	auto sourceSnapshot = sourceText;
	auto linkedNamespaces = cd.linkedNamespaces;
	exportNamespaces.clear();
	UriErrorLogger::SimpleProfiler sp("source compilation");

	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Diagnostics);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	scope.clearDebugMessages();

	jit::Compiler compiler(scope);
	compiler.setContext(cd.context);
	compiler.setUseInterpreter(isUsingInterpreter());
	compiler.setInitialStateTarget(std::exchange(initialState, nullptr));
	compiler.setUriErrorLogger(&errorProvider, getBaseLocation());
	
	try
	{
		UriErrorLogger::SimpleProfiler sp("registering libraries");
#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
		if (sourceSnapshot.contains("#include"))
		{
			auto status = jit::SourceLibraries::prepareHandwritten(getSourceLibraries(), sourceSnapshot,
				getBaseLocation(), scope.getPreprocessorDefinitions(), &linkedNamespaces);

			if (!status.wasOk())
				throw status;
		}
#endif
		// Reuse the include scan before the SNEX-only node transformers inject root callbacks.
		auto libraries = SnexObjectDatabase::parseIncludes(compiler, cd.numChannels, sourceSnapshot, true, &exportSource);
		Types::SnexObjectDatabase::registerObjects(compiler, cd.numChannels, libraries);
	}
	catch (UriError& e)
	{
		e.processorId = getBaseLocation().processorId;
		if (e.uri.isEmpty())
			e.uri = getBaseLocation().uri;

		lastCompileResult = Result::fail(e.errorMessage);
		errorProvider.logUriError(hise::UriError::SourceType::Compilation, e);
		return lastCompileResult;
	}
	
	compiler.setLinkedNamespaces(linkedNamespaces);
	auto compiledObjects = compiler.compileJitAndInterpreter(sourceSnapshot, cd.numChannels);
	parameterEnums = compiler.getNamespaceHandler().parameterEnums;
	snexExclusive = compiler.isSnexExclusive();
	usedRuntimeSignatures = compiler.getUsedRuntimeSignatures();
	lastCompileResult = compiler.getCompileResult();

	if (lastCompileResult.wasOk() && compiledObjects.first && compiledObjects.second)
	{
		// The include scan and compiler share preprocessing; scriptnode transformers
		// append callbacks, leaving the parsed namespace prefix at the same offsets.
		if (const int end = compiler.getLinkedNamespaceEnd())
		{
			const auto prefix = compiler.getPreprocessedCode().substring(0, end);

			if (!exportSource.startsWith(prefix))
				return lastCompileResult = Result::fail("Source transformer changed the linked namespace prefix");

			exportNamespaces = prefix;
			exportSource = exportSource.substring(end);
		}

		interpreterObject = compiledObjects.first;
		jitObject = compiledObjects.second;

		

#if SNEX_INTERPRETER_BACKEND
		if (auto* engine = dynamic_cast<interpreter::Engine*>(interpreterObject.getFunctionCollection()))
		{
			setExecutor(engine);
			
			{
				const juce::ScopedLock lock(breakpointLock);
				if (currentInterpreter != nullptr)
					currentInterpreter->setBreakpointChecksEnabled(false);
				currentInterpreter = engine;
				updateBreakpointChecksUnderLock();
			}
			errorProvider.logLocationTree(engine->getLocationTree(), sendNotificationAsync);
			refreshBreakpointAttachments();
		}
#endif
	}

	if (lastCompileResult.wasOk())
	{
		jit::ComplexType::Ptr compiledClass;
		auto instanceId = source->getInstanceId();

		if (instanceId.isValid())
		{
			auto classId = NamespacedIdentifier(instanceId);
			compiledClass = compiler.getComplexType(classId);

			for (const auto& templateType : compiler.getNamespaceHandler().getTemplateClassTypes())
			{
				if (templateType.id.id != classId)
					continue;

				int voiceAmount = 1;

				if (auto ph = scope.getPolyHandler())
					if (ph->isEnabled())
						voiceAmount = NUM_POLYPHONIC_VOICES;

				// Only use instances created while compiling the source. Instantiating a new class here
				// would run template passes after the compiler's temporary scopes have been released.
				compiledClass = compiler.getNamespaceHandler().getExistingTemplateInstantiation(
					classId, { jit::TemplateParameter(voiceAmount) });
				break;
			}
		}

		mainClassType = compiledClass;
		refreshCallables();

		for (auto bl : backendListeners)
		{
			if (bl != nullptr)
				bl->postCompileCallback();
		}
	}
	else
	{
		bool hasCompilerError = false;

		for (const auto& entry : errorProvider.getErrorList(hise::UriError::Compilation))
			if (entry.first.errorType == hise::UriError::Error)
				hasCompilerError = true;

		if (!hasCompilerError)
			reportCompilationError(lastCompileResult.getErrorMessage(), compiler.getUriLocationBuilder());
	}

	return lastCompileResult;
}

std::pair<SnexSession::AttachState, hise::UriBreakpoint> SnexSession::attachBreakpoint(const hise::UriBreakpoint& bp)
{
#if SNEX_INTERPRETER_BACKEND
	ReferenceCountedObjectPtr<interpreter::Engine> engine;
	Array<hise::UriBreakpoint> requested;
	{
		const juce::ScopedLock lock(breakpointLock);
		engine = currentInterpreter;
		requested = requestedBreakpoints;
	}

	if (engine != nullptr && bp.expression == "true" && bp.breakOnHit)
	{
		if (auto* statement = engine->resolveBreakpoint(bp))
		{
			for (const auto& existing : requested)
			{
				if (existing.matches(bp))
					continue;

				if (engine->resolveBreakpoint(existing) == statement)
					return { AttachState::Duplicate, bp };
			}

			auto resolved = bp;
			resolved.fillLocation(statement->locationBuilder->createLocation((int)statement->astNode[interpreter::AstIds::charIndex]));
			return { AttachState::OK, resolved };
		}
	}
#endif
	return { AttachState::Unresolved, bp };
}

void SnexSession::onUriBreakpointChange(const hise::UriBreakpoint& bp, UriBreakpointListener::ChangeType changeType)
{
	if (changeType == UriBreakpointListener::ChangeType::AttachStateChange)
		return;

	const juce::ScopedLock lock(breakpointLock);

	for (int i = requestedBreakpoints.size(); --i >= 0;)
		if (requestedBreakpoints.getReference(i).matches(bp))
			requestedBreakpoints.remove(i);

	if (changeType != UriBreakpointListener::ChangeType::Removed)
		requestedBreakpoints.add(bp);

#if SNEX_INTERPRETER_BACKEND
	updateBreakpointChecksUnderLock();
#endif
}

void SnexSession::onBreakpointClear()
{
	const juce::ScopedLock lock(breakpointLock);
	requestedBreakpoints.clear();
#if SNEX_INTERPRETER_BACKEND
	updateBreakpointChecksUnderLock();
#endif
}

void SnexSession::refreshBreakpointAttachments()
{
	WeakReference<SnexSession> weakThis(this);
	MessageManager::callAsync([weakThis]()
	{
		if (auto* session = weakThis.get())
		{
			auto breakpoints = session->resetAttachmentAndCreateBreakpointList();

			for (const auto& bp : breakpoints)
				session->setBreakpointState(session->attachBreakpoint(bp), sendNotificationSync);
		}
	});
}

#if SNEX_INTERPRETER_BACKEND
void SnexSession::updateBreakpointChecksUnderLock()
{
	if (currentInterpreter == nullptr)
		return;

	const bool active = isUsingInterpreter() && getThreadRunner(false) != nullptr;
	const Array<hise::UriBreakpoint> empty;
	const bool hasTargets = currentInterpreter->queueBreakpointUpdate(active ? requestedBreakpoints : empty);
	currentInterpreter->setBreakpointChecksEnabled(hasTargets);
}

#endif



std::map<Identifier, Callable> SnexSession::getCallables()
{
	std::map<Identifier, Callable> map;

	for (auto f : interpreterObject.getFunctionIds())
	{
		if (f.isInGlobalNamespace())
		{
			auto fi = interpreterObject[f];
			auto ji = jitObject[f];

			auto fToUse = isUsingInterpreter() ? fi : ji;

			auto scriptnodeCallback = ScriptnodeCallbacks::getCallbackId(fi.id);

			if(scriptnodeCallback != ScriptnodeCallbacks::OptionalOffset &&
			   scriptnodeCallback != ScriptnodeCallbacks::ResetFunction)
				continue;

			jassert(fi.isResolved() && ji.isResolved());

			auto isFloatBlock = [](const jit::TypeInfo& type)
			{
				return type == Types::ID::Block ||
					(type.isComplexType() && type.getComplexType()->getActualTypeString() == "dyn<float>");
			};

			if (fi.args.size() > Callable::NumMaxArguments ||
				fi.returnType.isComplexType() || isFloatBlock(fi.returnType))
			{
				// Complex returns need an ownership contract before becoming a HiseScript var.
				continue;
			}

			Callable cb;

			std::vector<Types::ID> argTypes;

			bool hasComplexArgs = false;

			for (auto a : fi.args)
			{
				auto t = isFloatBlock(a.typeInfo) ? Types::ID::Block : a.typeInfo.getType();

				hasComplexArgs |= t == Types::ID::Pointer;

				argTypes.push_back(t);
				cb.addArgs(t);
			}

			

			if (hasComplexArgs)
				continue;
			
			cb.returnType = fi.returnType.getType();

			WeakReference<SnexSession> weakSession(this);

			cb.callback = [argTypes, fToUse, weakSession](const var::NativeFunctionArgs& a)
			{
				try
				{
					VariableStorage args[Callable::NumMaxArguments];
					block blockViews[Callable::NumMaxArguments];

					for (int i = 0; i < a.numArguments; i++)
					{
						if (argTypes[i] == Types::ID::Block)
						{
							if (auto buffer = a.arguments[i].getBuffer())
							{
								blockViews[i] = block(buffer->begin(), buffer->size);
								args[i].set(&blockViews[i], sizeof(block));
							}
							else
								throw UriError::fail("SNEX callback expects a Buffer at argument " + String(i + 1));
						}
						else
							args[i] = VariableStorage(argTypes[i], a.arguments[i]);
					}

					if (fToUse.returnType == Types::ID::Void)
					{
						fToUse.callVoidDynamic(args, a.numArguments);
						return var();
					}
					else
					{
						return fToUse.callDynamic(args, a.numArguments).toVar();
					}
				}
				catch (snex::interpreter::Engine::CallError& e)
				{
					if (auto* session = weakSession.get())
						session->errorProvider.logUriError(UriErrorLogger::SourceType::Runtime, e.e);
					return var();
				}
			};

			map[fi.id.id] = cb;
		}
	}

	return map;
}

void SnexSession::checkRealtimeSafety(Diagnostics::Report::Ptr report)
{
	if (report != nullptr && !runtimeCallables.empty())
		Diagnostics::checkRealtimeSafety(report, runtimeCallables);
}



void SnexSession::reportCompilationError(const String& message, UriLocationBuilder::Ptr locations)
{
	hise::UriError error;
	error.errorType = hise::UriError::ErrorType::Error;
	error.errorMessage = message;
	error.fillLocation(getBaseLocation());
	error.line = 1;
	error.col = 1;

	if (message.startsWith("Line"))
	{
		error.line = message.fromFirstOccurrenceOf("Line", false, false).getIntValue();

		if (message.contains("("))
			error.col = message.fromFirstOccurrenceOf("(", false, false).getIntValue();

		if (message.contains(":"))
			error.errorMessage = message.fromFirstOccurrenceOf(":", false, false).trim();
	}

	if (locations != nullptr)
		error.fillLocation(locations->createLocationFromLineAndCol(error.line, error.col));

	errorProvider.logUriError(hise::UriError::SourceType::Compilation, error);
}

} // namespace snex
