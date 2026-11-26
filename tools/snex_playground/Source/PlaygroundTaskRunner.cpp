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
	}
	
	notify();
	waitForThreadToExit(-1);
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
		resumeRequested = true;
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
		{
			const juce::ScopedLock lock(queueLock);
			paused = true;

			if (resumeRequested || cancelExecution || stopping)
			{
				paused = false;
				resumeRequested = false;
				return !cancelExecution && !stopping;
			}
		}

		wait(-1);
	}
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
				isCurrent = testJob->generation == generation &&
					testJob->selectionVersion == selectionVersion;
			}

			if (isCurrent && result.failed())
				tests.reportTestFailure(result.getErrorMessage());

			continue;
		}

		this->wait(500);
	}
}
