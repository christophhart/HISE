#pragma once

#include <cstdint>
#include <optional>

/** Serial playground worker. Compilation supersedes queued tests; a pause can
 *  be cancelled without waiting for the worker to process another job.
 */
class PlaygroundTaskRunner : private juce::Thread,
							 public snex::SnexSession::BackendSelectionListener
{
public:
	PlaygroundTaskRunner(snex::SnexSession::Ptr session_, PlaygroundCodeProvider& provider_,
		PlaygroundTestController& tests_);
	~PlaygroundTaskRunner() override;

	void compile(const juce::String& snapshot);
	void sourceChanged(const juce::File& file, const juce::String& snapshot);
	void pauseBeforeNextTest();
	void resume();
	bool isPaused() const;

	// Called from the worker by future interpreter breakpoint checks.
	bool pauseAtCheckpoint();
	bool shouldCancelExecution() const;

	void onBackendSelection(bool useInterpreter) override;

private:
	struct CompileJob
	{
		juce::String source;
		uint64_t generation = 0;
		uint64_t selectionVersion = 0;
	};

	struct SourceJob
	{
		juce::File file;
		juce::String source;
	};

	void run() override;
	void enqueueTest(uint64_t generation, const juce::String& snapshot);

	const snex::SnexSession::Ptr session;
	PlaygroundCodeProvider& provider;
	PlaygroundTestController& tests;
	mutable juce::CriticalSection queueLock;
	std::optional<SourceJob> pendingSourceChange;
	std::optional<CompileJob> pendingCompile;
	std::optional<CompileJob> pendingTest;
	uint64_t generation = 0;
	uint64_t selectionVersion = 0;
	bool stopping = false;
	bool cancelExecution = false;
	bool pauseNextTest = false;
	bool paused = false;
	bool resumeRequested = false;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaygroundTaskRunner);
};
