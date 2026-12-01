#include "PlaygroundTaskRunner.h"

using namespace juce;

PlaygroundTaskRunner::PlaygroundTaskRunner(snex::SnexSession::Ptr session_, PlaygroundCodeProvider& provider_,
	PlaygroundTestController& tests_) :
	juce::Thread("SNEX Playground Worker"),
	session(session_),
	provider(provider_),
	tests(tests_)
{
	jassert(session != nullptr);
	session->setThreadRunner(this);
	startThread();
}

PlaygroundTaskRunner::~PlaygroundTaskRunner()
{
	signalThreadShouldExit();
	{
		const juce::ScopedLock lock(queueLock);
		stopping = true;
		cancelExecution = true;
		pendingCompile.reset();
		pendingBackend.reset();
		pendingTest.reset();
		pendingEvaluations.clear();
	}

	notify();
	waitForThreadToExit(-1);
	session->setThreadRunner(nullptr);
}

void PlaygroundTaskRunner::sourceChanged(const File& file, const String& snapshot)
{
	{
		const juce::ScopedLock lock(queueLock);
		++generation;
		cancelExecution = true;
		pauseNextTest = false;
		pendingSourceChange = SourceJob { file, snapshot };
		if (pendingBackend)
		{
			pendingBackend->source = snapshot;
			pendingBackend->generation = generation;
		}
		pendingCompile.reset();
		pendingTest.reset();
		pendingEvaluations.clear();
	}

	notify();
}

void PlaygroundTaskRunner::compile(const String& snapshot)
{
	{
		const juce::ScopedLock lock(queueLock);
		++generation;
		cancelExecution = true;
		pauseNextTest = false;
		pendingCompile = CompileJob { snapshot, generation };
		pendingTest.reset();
		pendingEvaluations.clear();
	}
	
	notify();
}

void PlaygroundTaskRunner::enqueueTest(uint64_t jobGeneration, const String& snapshot)
{
	{
		const juce::ScopedLock lock(queueLock);
		if (jobGeneration != generation || pendingCompile || pendingSourceChange || stopping)
			return;

		pendingTest = CompileJob { snapshot, jobGeneration, selectionVersion };
	}

	notify();
}

void PlaygroundTaskRunner::toggleBackend(UriBreakpoint::Owner* owner, const String& backend)
{
	if (owner != session.get() || (backend != "interpreter" && backend != "jit"))
	{
		jassertfalse;
		return;
	}

	resumeBreakpoint(owner, UriBreakpoint::Owner::NextBreakpointAction::Resume);
	const auto snapshot = provider.getDocument().getAllContent();

	{
		const juce::ScopedLock lock(queueLock);
		if (stopping)
			return;

		++selectionVersion;
		cancelExecution = true;
		pauseNextTest = false;
		pendingTest.reset();
		pendingEvaluations.clear();
		pendingBackend = BackendJob { backend == "interpreter", snapshot, generation };
	}

	notify();
}

bool PlaygroundTaskRunner::isPaused() const
{
	const juce::ScopedLock lock(queueLock);
	return paused;
}

bool PlaygroundTaskRunner::shouldCancelExecution() const
{
	const juce::ScopedLock lock(queueLock);
	return cancelExecution || stopping;
}

bool PlaygroundTaskRunner::pauseAtCheckpoint()
{
	for (;;)
	{
		std::optional<EvaluationJob> evaluation;
		{
			const juce::ScopedLock lock(queueLock);
			paused = true;

			if (resumeRequested || cancelExecution || stopping)
			{
				paused = false;
				resumeRequested = false;
				pendingEvaluations.clear();
				return !cancelExecution && !stopping;
			}

			if (breakpointPause && !pendingEvaluations.empty())
			{
				evaluation = std::move(pendingEvaluations.front());
				pendingEvaluations.pop_front();
			}
		}

		if (evaluation)
		{
			if (auto e = evaluation->owner->getExecutor())
			{
				try
				{
					auto v = e->evaluateOnBreakpoint(evaluation->expression);
					auto rf = evaluation->callback;

					MessageManager::callAsync([rf, v]()
					{
						rf(v);
					});
				}
				catch (UriError& e)
				{
					jassertfalse;
				}
			}
		}
			
		else
			wait(-1);
	}
}

PlaygroundTaskRunner::ScopedBreakpointSleeper::ScopedBreakpointSleeper(PlaygroundTaskRunner& runner_, UriBreakpoint::Owner* o, const hise::UriError& event):
  runner(runner_),
  location(event),
  prevOwner(runner.currentSleeper)
{
	{
		const juce::ScopedLock lock(runner.queueLock);
		runner.breakpointPause = true;
		runner.currentSleeper = o;
		runner.paused = true;
		runner.resumeAction = UriBreakpoint::Owner::NextBreakpointAction::Resume;
	}

	sendMessage(true);
}

PlaygroundTaskRunner::ScopedBreakpointSleeper::~ScopedBreakpointSleeper()
{
	sendMessage(false);

	const juce::ScopedLock lock(runner.queueLock);
	runner.breakpointPause = false;
	runner.currentSleeper = prevOwner;
}

void PlaygroundTaskRunner::ScopedBreakpointSleeper::sendMessage(bool on)
{
	auto breakpointOwner = runner.currentSleeper;

	if (messageSent || breakpointOwner == nullptr)
		return;

	jassert(breakpointOwner != nullptr);

	const auto event = on ? location : UriError::ok();
	MessageManager::callAsync([breakpointOwner, event]()
	{
		if (auto* owner = breakpointOwner.get())
			owner->sendUriBreakpointEvent(event);
	});

	if (!on)
	{
		UriBreakpoint::Owner::NextBreakpointAction action;
		{
			const juce::ScopedLock lock(runner.queueLock);
			action = runner.cancelExecution || runner.stopping
				? UriBreakpoint::Owner::NextBreakpointAction::Resume : runner.resumeAction;
			runner.resumeAction = UriBreakpoint::Owner::NextBreakpointAction::Resume;
		}

		if (auto executor = breakpointOwner->getExecutor())
			executor->setNextBreakpointAction(action);

		messageSent = true;
	}
}

void PlaygroundTaskRunner::pauseAtBreakpoint(UriBreakpoint::Owner* o, const hise::UriError& event)
{
	bool shouldResume;
	{
		ScopedBreakpointSleeper sleeper(*this, o, event);
		shouldResume = pauseAtCheckpoint();
	}

	if (!shouldResume)
		throw event;
}

void PlaygroundTaskRunner::resumeBreakpoint(UriBreakpoint::Owner* o, UriBreakpoint::Owner::NextBreakpointAction a)
{
	{
		const juce::ScopedLock lock(queueLock);
		if (currentSleeper != o || !paused || !breakpointPause || stopping)
			return;

		pauseNextTest = false;
		resumeRequested = true;
		resumeAction = a;
	}

	notify();
}

void PlaygroundTaskRunner::enqueueBreakpointEvaluation(UriBreakpoint::Owner* owner, const hise::UriLocation::WithExpression& expression,
	const UriBreakpoint::BreakpointEvaluator& callback)
{
	{
		const juce::ScopedLock lock(queueLock);
		if (!paused || !breakpointPause || stopping || cancelExecution)
			return;

		pendingEvaluations.push_back({ owner, expression, callback });
	}

	notify();
}

void PlaygroundTaskRunner::run()
{
	for (;;)
	{
		std::optional<SourceJob> file;
		std::optional<BackendJob> backendJob;
		std::optional<CompileJob> compileJob;
		std::optional<CompileJob> testJob;
		bool pauseTest = false;

		{
			const juce::ScopedLock lock(queueLock);

			if (stopping || threadShouldExit())
				return;

			if (pendingSourceChange)
			{
				file = std::move(pendingSourceChange);
				pendingSourceChange.reset();
			}
			else if (pendingBackend)
			{
				backendJob = std::move(pendingBackend);
				pendingBackend.reset();
				cancelExecution = false;
			}
			else if (pendingCompile)
			{
				compileJob = std::move(pendingCompile);
				pendingCompile.reset();
				cancelExecution = false;
			}
			else if (pendingTest)
			{
				testJob = std::move(pendingTest);
				pendingTest.reset();
				cancelExecution = false;
				pauseTest = pauseNextTest;
				pauseNextTest = false;
			}
		}

		if (file)
		{
			provider.activateSourceFile(file->file, file->source);
			tests.sourceChanged();
			session->sourceChanged();
			continue;
		}
		else if (backendJob)
		{
			session->setUseInterpreter(backendJob->useInterpreter);
			enqueueTest(backendJob->generation, backendJob->source);
			continue;
		}
		else if (compileJob)
		{
			provider.setActiveSnapshot(compileJob->source);
			tests.setCompileSnapshot(compileJob->source);
			auto result = session->compile(compileJob->source);

			if (result.wasOk())
			{
				bool isCurrent;
				{
					const juce::ScopedLock lock(queueLock);
					isCurrent = compileJob->generation == generation;
				}

				if (isCurrent)
				{
					tests.compilationSucceeded();

					if (tests.hasTest())
						enqueueTest(compileJob->generation, compileJob->source);
				}
			}
			continue;
		}
		else if (testJob)
		{
			if (pauseTest && !pauseAtCheckpoint())
				continue;

			if (shouldCancelExecution())
				continue;

			juce::Result result = tests.runSelectedTest(testJob->source);

			bool isCurrent;
			{
				const juce::ScopedLock lock(queueLock);
				isCurrent = !stopping && testJob->generation == generation &&
					testJob->selectionVersion == selectionVersion;
			}

			if (isCurrent && result.failed())
				tests.reportTestFailure(result.getErrorMessage());

			continue;
		}

		this->wait(500);
	}
}
