#pragma once

#include <cstdint>
#include <optional>
#include <deque>

/** Serial playground worker. Compilation supersedes queued tests; a pause can
 *  be cancelled without waiting for the worker to process another job.
 */
class PlaygroundTaskRunner : private juce::Thread,
	public UriBreakpoint::ThreadRunner
{
public:
	PlaygroundTaskRunner(snex::SnexSession::Ptr session_, PlaygroundCodeProvider& provider_,
		PlaygroundTestController& tests_);
	~PlaygroundTaskRunner() override;

	void compile(const juce::String& snapshot);
	void sourceChanged(const juce::File& file, const juce::String& snapshot);
	bool isPaused() const;

	// The worker can be paused before a test or at an interpreter breakpoint.
	bool pauseAtCheckpoint();
	bool shouldCancelExecution() const;

	void pauseAtBreakpoint(UriBreakpoint::Owner* o, const hise::UriError& event) override;
	void resumeBreakpoint(UriBreakpoint::Owner* o, UriBreakpoint::Owner::NextBreakpointAction a) override;
	void enqueueBreakpointEvaluation(UriBreakpoint::Owner* owner, const hise::UriLocation::WithExpression& expression,
		const UriBreakpoint::BreakpointEvaluator& callback) override;

	void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override;

private:
	struct ScopedBreakpointSleeper
	{
		ScopedBreakpointSleeper(PlaygroundTaskRunner& runner, UriBreakpoint::Owner* newSleeper, const hise::UriError& event);
		~ScopedBreakpointSleeper();

		void sendMessage(bool on);

		PlaygroundTaskRunner& runner;
		hise::UriError location;
		UriBreakpoint::Owner* prevOwner;
		bool messageSent = false;
	};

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

	struct BackendJob
	{
		bool useInterpreter = false;
		juce::String source;
		uint64_t generation = 0;
	};

	struct EvaluationJob
	{
		hise::UriBreakpoint::Owner* owner;
		hise::UriLocation::WithExpression expression;
		hise::UriBreakpoint::BreakpointEvaluator callback;
	};

	void run() override;
	void enqueueTest(uint64_t generation, const juce::String& snapshot);

	const snex::SnexSession::Ptr session;
	PlaygroundCodeProvider& provider;
	PlaygroundTestController& tests;
	mutable juce::CriticalSection queueLock;
	std::optional<SourceJob> pendingSourceChange;
	std::optional<BackendJob> pendingBackend;
	std::optional<CompileJob> pendingCompile;
	std::optional<CompileJob> pendingTest;
	std::deque<EvaluationJob> pendingEvaluations;
	uint64_t generation = 0;
	uint64_t selectionVersion = 0;
	bool stopping = false;
	bool cancelExecution = false;
	bool pauseNextTest = false;
	bool paused = false;
	bool breakpointPause = false;

	bool resumeRequested = false;
	WeakReference<UriBreakpoint::Owner> currentSleeper;
	UriBreakpoint::Owner::NextBreakpointAction resumeAction = UriBreakpoint::Owner::NextBreakpointAction::Resume;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaygroundTaskRunner);
};
