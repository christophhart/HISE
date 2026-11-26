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

SnexSession::SnexSession(const String& processorId_, std::unique_ptr<CodeProvider> source_, int numChannels_) :
	processorId(processorId_),
	source(std::move(source_)),
	numChannels(numChannels_)
{
	jassert(source != nullptr);
	jassert(processorId.isNotEmpty());
	jassert(numChannels > 0);
	scope.setUriErrorLogger(this, getBaseLocation());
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
		++breakpointRevision;
	}
	refreshBreakpointAttachments();
	logLocationTree(nullptr, sendNotificationAsync);
	clearUriErrors(hise::UriError::Compilation);
	clearUriErrors(hise::UriError::Runtime);
	scope.setUriErrorLogger(this, getBaseLocation());
}

void SnexSession::setUseInterpreter(bool shouldUseInterpreter)
{
	if (useInterpreter.exchange(shouldUseInterpreter) != shouldUseInterpreter)
	{

		{
			const juce::ScopedLock lock(breakpointLock);
			++breakpointRevision;
#if SNEX_INTERPRETER_BACKEND
			updateBreakpointChecksUnderLock();
#endif
		}
		clearUriErrors(hise::UriError::Runtime);
		clearUriErrors(hise::UriError::Debug);

		for (auto bl : backendListeners)
		{
			if (bl != nullptr)
				bl->onBackendSelection(shouldUseInterpreter);
		}
	}

}

Result SnexSession::compileFromSource()
{
	auto content = getUriContent(source->getUri());

	if (content.first)
		return compile(content.second);

	lastResult = Result::fail(content.second);
	clearUriErrors(hise::UriError::SourceType::Compilation);
	clearUriErrors(hise::UriError::SourceType::Runtime);
	reportCompilationError(lastResult.getErrorMessage());
	return lastResult;
}

Result SnexSession::compile(const String& sourceSnapshot)
{
	const juce::ScopedWriteLock writeLock(executionLock);
	clearUriErrors(hise::UriError::SourceType::Compilation);
	clearUriErrors(hise::UriError::SourceType::Runtime);
	scope.clearDebugMessages();

	jit::Compiler compiler(scope);
	compiler.setUseInterpreter(useInterpreter.load());
	compiler.setUriErrorLogger(this, getBaseLocation());
	Types::SnexObjectDatabase::registerObjects(compiler, numChannels);

	auto compiledObjects = compiler.compileJitAndInterpreter(sourceSnapshot);

	if ((bool)compiledObjects.first)
	{
		interpreterObject = compiledObjects.first;
		jitObject = compiledObjects.second;
#if SNEX_INTERPRETER_BACKEND
		if (auto* engine = dynamic_cast<interpreter::Engine*>(interpreterObject.getFunctionCollection()))
		{
			engine->setBreakpointClient(this);
			{
				const juce::ScopedLock lock(breakpointLock);
				if (currentInterpreter != nullptr)
					currentInterpreter->setBreakpointChecksEnabled(false);
				currentInterpreter = engine;
				updateBreakpointChecksUnderLock();
			}
			logLocationTree(engine->getLocationTree(), sendNotificationAsync);
			refreshBreakpointAttachments();
		}
#endif
	}

	lastResult = compiler.getCompileResult();

	if (lastResult.wasOk())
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

				compiledClass = compiler.getComplexType(classId, { jit::TemplateParameter(voiceAmount) }, true);
				break;
			}
		}

		mainClassType = compiledClass;

		for (auto bl : backendListeners)
		{
			if (bl != nullptr)
				bl->postCompileCallback();
		}
	}
	else
	{
		bool hasCompilerError = false;

		for (const auto& entry : getErrorList(hise::UriError::Compilation))
			if (entry.first.errorType == hise::UriError::Error)
				hasCompilerError = true;

		if (!hasCompilerError)
			reportCompilationError(lastResult.getErrorMessage(), compiler.getUriLocationBuilder());
	}

	return lastResult;
}

void SnexSession::setBreakpointExecutor(BreakpointExecutor* executor)
{
	const juce::ScopedLock lock(breakpointLock);
	breakpointExecutor = executor;
#if SNEX_INTERPRETER_BACKEND
	updateBreakpointChecksUnderLock();
#endif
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

	++breakpointRevision;
#if SNEX_INTERPRETER_BACKEND
	updateBreakpointChecksUnderLock();
#endif
}

void SnexSession::onBreakpointClear()
{
	const juce::ScopedLock lock(breakpointLock);
	requestedBreakpoints.clear();
	++breakpointRevision;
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

void SnexSession::stopOnBreakpoint(const hise::UriError& event)
{
#if SNEX_INTERPRETER_BACKEND
	stopAtBreakpoint(event);
#else
	ignoreUnused(event);
#endif
}

void SnexSession::resumeExecution(NextBreakpointAction)
{
	WeakReference<BreakpointExecutor> executor;
	{
		const juce::ScopedLock lock(breakpointLock);
		executor = breakpointExecutor;
	}

	if (auto* active = executor.get())
		active->resumeBreakpoint();
}

void SnexSession::evaluateExpressionOnBreakpoint(const UriLocation::WithExpression& expression,
	const BreakpointEvaluator& callback)
{
	WeakReference<BreakpointExecutor> executor;
	{
		const juce::ScopedLock lock(breakpointLock);
		executor = breakpointExecutor;
	}

	if (auto* active = executor.get())
		active->enqueueBreakpointEvaluation(expression, callback);
}

#if SNEX_INTERPRETER_BACKEND
void SnexSession::updateBreakpointChecksUnderLock()
{
	if (currentInterpreter == nullptr)
		return;

	bool hasExecutableBreakpoint = false;

	if (isUsingInterpreter() && breakpointExecutor.get() != nullptr)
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

	currentInterpreter->setBreakpointChecksEnabled(hasExecutableBreakpoint);
}

bool SnexSession::stopAtBreakpoint(const hise::UriError& event)
{
	WeakReference<BreakpointExecutor> executor;
	{
		const juce::ScopedLock lock(breakpointLock);
		executor = breakpointExecutor;
	}

	if (auto* active = executor.get())
	{
		WeakReference<SnexSession> weakThis(this);
		auto resumed = active->pauseAtBreakpoint([weakThis, event]()
		{
			MessageManager::callAsync([weakThis, event]()
			{
				if (auto* session = weakThis.get())
					session->sendUriBreakpointEvent(event);
			});
		});

		MessageManager::callAsync([weakThis]()
		{
			if (auto* session = weakThis.get())
				session->sendUriBreakpointEvent(hise::UriError::ok());
		});

		return resumed;
	}

	return true;
}

void SnexSession::refreshBreakpoints(interpreter::Engine& engine)
{
	if (engine.getBreakpointRevision() == breakpointRevision.load())
		return;

	Array<hise::UriBreakpoint> snapshot;
	uint64_t revision;
	{
		const juce::ScopedLock lock(breakpointLock);
		if (isUsingInterpreter())
			snapshot = requestedBreakpoints;
		revision = breakpointRevision.load();
	}

	engine.setResolvedBreakpoints(snapshot);
	engine.setBreakpointRevision(revision);
}
#endif

void SnexSession::evaluateOnBreakpointWorker(const UriLocation::WithExpression& expression, const BreakpointEvaluator& rf)
{
	// The execution driver calls this while paused, then returns the value on the message thread.
	if (isUsingInterpreter() && (bool)interpreterObject)
	{
		auto value = interpreterObject.evaluateExpressionAtLocation(expression);
		MessageManager::callAsync([rf, value]() { rf(value); });
	}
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

	logUriError(hise::UriError::SourceType::Compilation, error);
}

int SnexSession::getNumDataObjects(ExternalData::DataType type) const
{
	if (auto holder = externalData.get())
		return holder->getNumDataObjects(type);

	return 0;
}

Table* SnexSession::getTable(int index)
{
	if (auto holder = externalData.get())
		return holder->getTable(index);

	return nullptr;
}

SliderPackData* SnexSession::getSliderPack(int index)
{
	if (auto holder = externalData.get())
		return holder->getSliderPack(index);

	return nullptr;
}

MultiChannelAudioBuffer* SnexSession::getAudioFile(int index)
{
	if (auto holder = externalData.get())
		return holder->getAudioFile(index);

	return nullptr;
}

FilterDataObject* SnexSession::getFilterData(int index)
{
	if (auto holder = externalData.get())
		return holder->getFilterData(index);

	return nullptr;
}

SimpleRingBuffer* SnexSession::getDisplayBuffer(int index)
{
	if (auto holder = externalData.get())
		return holder->getDisplayBuffer(index);

	return nullptr;
}

bool SnexSession::removeDataObject(ExternalData::DataType type, int index)
{
	if (auto holder = externalData.get())
		return holder->removeDataObject(type, index);

	return false;
}

void SnexSession::linkTo(ExternalData::DataType type, ExternalDataHolder& src, int srcIndex, int dstIndex)
{
	if (auto holder = externalData.get())
		holder->linkTo(type, src, srcIndex, dstIndex);
}

} // namespace snex
