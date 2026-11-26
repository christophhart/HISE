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
	session->addBackendSelectionListener(this);
	session->setBreakpointExecutor(this);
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
		pendingTest.reset();
		pendingEvaluations.clear();
	}

	notify();
	waitForThreadToExit(-1);
	session->setBreakpointExecutor(nullptr);
	session->removeBackendSelectionListener(this);
}

void PlaygroundTaskRunner::sourceChanged(const File& file, const String& snapshot)
{
	{
		const juce::ScopedLock lock(queueLock);
		++generation;
		cancelExecution = true;
		pauseNextTest = false;
		pendingSourceChange = SourceJob { file, snapshot };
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

void PlaygroundTaskRunner::onBackendSelection(bool)
{
	// Backend selection is made on the message thread; only the test runs on the worker.
	const auto snapshot = provider.getDocument().getAllContent();
	uint64_t currentGeneration;
	{
		const juce::ScopedLock lock(queueLock);
		++selectionVersion;
		if (paused)
			cancelExecution = true;
		pendingEvaluations.clear();
		currentGeneration = generation;
	}
	enqueueTest(currentGeneration, snapshot);
}

void PlaygroundTaskRunner::pauseBeforeNextTest()
{
	const juce::ScopedLock lock(queueLock);
	pauseNextTest = true;
	resumeRequested = false;
}

void PlaygroundTaskRunner::resume()
{
	{
		const juce::ScopedLock lock(queueLock);
		pauseNextTest = false;
		resumeRequested = paused;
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
			session->evaluateOnBreakpointWorker(evaluation->expression, evaluation->callback);
		else
			wait(-1);
	}
}

bool PlaygroundTaskRunner::pauseAtBreakpoint(const std::function<void()>& onPaused)
{
	{
		const juce::ScopedLock lock(queueLock);
		breakpointPause = true;
		paused = true;
	}

	onPaused();
	auto resumed = pauseAtCheckpoint();

	{
		const juce::ScopedLock lock(queueLock);
		breakpointPause = false;
	}

	return resumed;
}

void PlaygroundTaskRunner::enqueueBreakpointEvaluation(const hise::UriLocation::WithExpression& expression,
	const snex::SnexSession::BreakpointEvaluator& callback)
{
	{
		const juce::ScopedLock lock(queueLock);
		if (!paused || !breakpointPause || stopping || cancelExecution)
			return;

		pendingEvaluations.push_back({ expression, callback });
	}

	notify();
}

void PlaygroundTaskRunner::run()
{
	for (;;)
	{
		std::optional<SourceJob> file;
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

			juce::Result result = juce::Result::ok();
			{
				const juce::ScopedReadLock readLock(session->getExecutionLock());
				result = tests.runSelectedTest(testJob->source);
			}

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
