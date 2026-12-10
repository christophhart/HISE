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

SnexSession::SnexSession(const String& processorId_, std::unique_ptr<CodeProvider> source_, int numChannels_):
	processorId(processorId_),
	source(std::move(source_)),
	numChannels(numChannels_),
	errorProvider(*this)
{
	jassert(source != nullptr);
	jassert(processorId.isNotEmpty());
	jassert(numChannels > 0);

	scope.setUriClasses(&errorProvider, this, getBaseLocation());

	for (auto o : OptimizationIds::Helpers::getAllIds())
		scope.addOptimization(o);
}

void SnexSession::registerCallbacks()
{
	// The factory creates the session before HiseScript registers runtime functions.
}

void SnexSession::refreshCallables()
{
	functionMap.clear();

	for (const auto& item : getCallables())
		functionMap.push_back({ item.first, item.second });

	if (isUsingInterpreter())
		lastCompileResult = interpreterObject.initialiseScriptnodeFunctions(this->scriptnodeFunctions);
	else
		lastCompileResult = jitObject.initialiseScriptnodeFunctions(this->scriptnodeFunctions);

	if (!lastCompileResult.wasOk())
	{
		errorProvider.logUriError(UriErrorLogger::SourceType::Compilation, UriError::fromResult(lastCompileResult, this));
	}

	bumpCompileCounter();
}

void SnexSession::clearRuntimeCallables()
{
	functionMap.clear();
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
	lastResult = Result::ok();
	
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

std::pair<bool, String> SnexSession::getUriContent(const String& uri) const
{
	return source->getContent(uri);
}

hise::UriLocation SnexSession::getBaseLocation() const
{
	hise::UriLocation location;
	location.processorId = processorId;
	location.uri = source->getUri();
	return location;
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

	if (!forcedOptimizations.isEmpty())
	{
		for (auto o : forcedOptimizations)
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

	lastResult = Result::fail(content.second);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Diagnostics);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	reportCompilationError(lastResult.getErrorMessage());
	return lastResult;
}

Result SnexSession::compile(const String& sourceSnapshot)
{
	return compile(sourceSnapshot, getNumChannels(), {});
}

Result SnexSession::compile(const String& sourceSnapshot, int maximumChannels,
	const std::function<void(jit::GlobalScope&)>& configureTransforms)
{
	errorProvider.clearUriErrors(hise::UriError::SourceType::Compilation);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Diagnostics);
	errorProvider.clearUriErrors(hise::UriError::SourceType::Runtime);
	scope.clearDebugMessages();

	if (maximumChannels < 1 || (maximumChannels != getNumChannels() && !configureTransforms))
	{
		lastResult = Result::fail("A channel-capacity change requires new code transformers");
		reportCompilationError(lastResult.getErrorMessage());
		return lastResult;
	}

	OwnedArray<jit::CodeTransformer> previousTransformers;
	if (configureTransforms)
	{
		scope.swapCodeTransformers(previousTransformers);
		configureTransforms(scope);
	}

	jit::Compiler compiler(scope);
	compiler.setUseInterpreter(isUsingInterpreter());
	compiler.setUriErrorLogger(&errorProvider, getBaseLocation());
	

	try
	{
		auto libraries = SnexObjectDatabase::parseIncludes(compiler, maximumChannels, sourceSnapshot, true);
		Types::SnexObjectDatabase::registerObjects(compiler, maximumChannels, libraries);
	}
	catch (UriError& e)
	{
		e.processorId = getBaseLocation().processorId;
		e.uri = getBaseLocation().uri;
		lastResult = Result::fail(e.errorMessage);
		errorProvider.logUriError(hise::UriError::SourceType::Compilation, e);
		return lastResult;
	}
	

	auto compiledObjects = compiler.compileJitAndInterpreter(sourceSnapshot);
	lastResult = compiler.getCompileResult();

	if (lastResult.wasOk() && compiledObjects.first && compiledObjects.second)
	{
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

	if (lastResult.wasOk())
	{
		numChannels = maximumChannels;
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

				compiledClass = compiler.getComplexType(classId, { jit::TemplateParameter(voiceAmount) }, true);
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
		if (configureTransforms)
			scope.swapCodeTransformers(previousTransformers);

		bool hasCompilerError = false;

		for (const auto& entry : errorProvider.getErrorList(hise::UriError::Compilation))
			if (entry.first.errorType == hise::UriError::Error)
				hasCompilerError = true;

		if (!hasCompilerError)
			reportCompilationError(lastResult.getErrorMessage(), compiler.getUriLocationBuilder());
	}

	return lastResult;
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

	bool hasExecutableBreakpoint = false;

	if (isUsingInterpreter() && getThreadRunner(false) != nullptr)
	{
		for (const auto& bp : requestedBreakpoints)
		{
			if (bp.enabled && bp.breakOnHit && bp.expression == "true" &&
				currentInterpreter->resolveBreakpoint(bp) != nullptr)
			{
				hasExecutableBreakpoint = true;
				break;
			}
		}
	}

	currentInterpreter->queueBreakpointUpdate(isUsingInterpreter() ? requestedBreakpoints : Array<hise::UriBreakpoint>());
	currentInterpreter->setBreakpointChecksEnabled(hasExecutableBreakpoint);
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

Result SnexSession::setOverrideOptimizations(const StringArray& optimizationList)
{
	auto all = OptimizationIds::Helpers::getAllIds();

	forcedOptimizations.clear();

	for (auto o : optimizationList)
	{
		if (all.contains(o))
			forcedOptimizations.add(o);
		else
		{
			forcedOptimizations.clear();
			return Result::fail("Unknown optimization " + o.quoted());
		}
	}

	scope.clearOptimizations();

	for (auto o : forcedOptimizations)
		scope.addOptimization(o);

	return Result::ok();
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

Result SnexSession::Factory::addSourceToCompile(const UriLocation::WithExpression& bl, const String& source, int numChannels)
{
	auto ni = new SessionItem();
	ni->v.setValue(source);
	ni->baseLocation = bl;
	ni->numChannels = numChannels;
	sessionItems.add(ni);

	rebuild();

	return Result::ok();
}

std::pair<bool, String> SnexSession::Factory::createCppCode(const UriLocation::WithExpression& url) const
{
	// use the interpreter one...
	if (!useInterpreter)
		return { false, String() };

	for (auto obj : createdObjects)
	{
		if (auto s = dynamic_cast<SnexSession*>(obj))
		{
			auto locationMatch = s->getBaseLocation() == url.second;
			auto idMatch = s->getCodeProvider().getInstanceId().toString() == url.first;

			if (locationMatch && idMatch)
			{
				cppgen::SnexSessionExporter exporter;
				return { true, exporter.createCppCode(s) };
			}
		}
	}

	return { false, String() };
}

void SnexSession::Factory::registerTypes()
{
	this->items.clear();

	for (auto si : sessionItems)
	{
		auto interpreter = useInterpreter;
		auto opt = optimizations;

		this->items.push_back([si, interpreter, opt](const SnexCallableObjectBase::CreateData& cd)
		{
			SnexCallableObjectBase::Ptr p;

			if (auto session = si->create(cd))
			{
				session->setOverrideOptimizations(opt);
				session->setUseInterpreter(interpreter);
				p = session.get();
			}
				
			return p;
		});
	}
}

SnexSession::Ptr SnexSession::Factory::SessionItem::create(const SnexCallableObjectBase::CreateData& cd)
{
	if (cd.uri == baseLocation.second.uri &&
		cd.instanceId == baseLocation.first)
	{
		std::unique_ptr<SnexSession::CodeProvider> cp;
		cp.reset(new SnexSession::ValueCodeProvider(v, baseLocation.second.uri, baseLocation.first));
		return new SnexSession(baseLocation.second.processorId, std::move(cp), numChannels);
	}

	return nullptr;
}

} // namespace snex
