#pragma once

#include <atomic>
#include <memory>
#include <utility>
#include <cstdint>

namespace snex
{

/** A stable source and compilation context. Scheduling and test execution live outside this class. */
class SnexSession : public ReferenceCountedObject,
	public hise::UriErrorLogger,
	public hise::UriBreakpoint::Owner,
	public ExternalDataHolder
#if SNEX_INTERPRETER_BACKEND
	, public interpreter::Engine::BreakpointClient
#endif
{
public:
	using Ptr = ReferenceCountedObjectPtr<SnexSession>;

	struct BreakpointExecutor
	{
		virtual ~BreakpointExecutor() = default;
		virtual bool pauseAtBreakpoint(const std::function<void()>& onPaused) = 0;
		virtual void resumeBreakpoint() = 0;
		virtual void enqueueBreakpointEvaluation(const UriLocation::WithExpression& expression,
			const BreakpointEvaluator& callback) = 0;
		JUCE_DECLARE_WEAK_REFERENCEABLE(BreakpointExecutor);
	};

	struct BackendSelectionListener
	{
		virtual ~BackendSelectionListener() {};
		virtual void onBackendSelection(bool useInterpreter) = 0;
		virtual void postCompileCallback() {}

		JUCE_DECLARE_WEAK_REFERENCEABLE(BackendSelectionListener);
	};

	struct CodeProvider
	{
		virtual ~CodeProvider() = default;
		virtual String getUri() const = 0;
		virtual std::pair<bool, String> getContent(const String& uri) const = 0;
		virtual bool saveCode(const String& code) = 0;
		virtual Identifier getInstanceId() const = 0;
	};

	struct FileCodeProvider : public CodeProvider
	{
		explicit FileCodeProvider(const File& sourceFile) : file(sourceFile) {}

		String getUri() const override { return file.getFullPathName(); }
		std::pair<bool, String> getContent(const String& uri) const override;
		bool saveCode(const String& code) override { return file.replaceWithText(code); }
		Identifier getInstanceId() const override { return file.getFileNameWithoutExtension(); }

		File file;
	};

	struct ValueCodeProvider : public CodeProvider
	{
		ValueCodeProvider(Value& source, const String& uri_, const Identifier& instanceId_);

		String getUri() const override { return uri; }
		std::pair<bool, String> getContent(const String& requestedUri) const override;
		bool saveCode(const String& code) override { value.setValue(code); return true; }
		Identifier getInstanceId() const override { return instanceId; }

		Value value;
		String uri;
		Identifier instanceId;
	};

	SnexSession(const String& processorId_, std::unique_ptr<CodeProvider> source_, int numChannels_ = 2);

	Result compile(const String& sourceSnapshot);
	Result compileFromSource();

	/** Call after the source provider changes its URI or instance identity. */
	void sourceChanged();

	void setUseInterpreter(bool shouldUseInterpreter);
	bool isUsingInterpreter() const { return useInterpreter.load(); }

	void handleAsyncUpdate() override {}
	String getUriProcessorId() const override { return processorId; }
	std::pair<bool, String> getUriContent(const String& uri) const override;
	hise::UriLocation getBaseLocation() const;

	const JitObject& getObject() const { return useInterpreter.load() ? interpreterObject : jitObject; }
	juce::ReadWriteLock& getExecutionLock() { return executionLock; }
	jit::ComplexType::Ptr getMainClassType() const { return mainClassType; }
	const Result& getLastResult() const { return lastResult; }
	jit::GlobalScope& getGlobalScope() { return scope; }
	CodeProvider& getCodeProvider() const { return *source; }

	void setExternalDataHolder(ExternalDataHolder* holder) { externalData = holder; }
	int getNumDataObjects(ExternalData::DataType type) const override;
	Table* getTable(int index) override;
	SliderPackData* getSliderPack(int index) override;
	MultiChannelAudioBuffer* getAudioFile(int index) override;
	FilterDataObject* getFilterData(int index) override;
	SimpleRingBuffer* getDisplayBuffer(int index) override;
	bool removeDataObject(ExternalData::DataType type, int index) override;
	void linkTo(ExternalData::DataType type, ExternalDataHolder& src, int srcIndex, int dstIndex) override;

	void addBackendSelectionListener(BackendSelectionListener* l)
	{
		backendListeners.addIfNotAlreadyThere(l);
	}

	void removeBackendSelectionListener(BackendSelectionListener* l)
	{
		backendListeners.removeAllInstancesOf(l);
	}

	void setBreakpointExecutor(BreakpointExecutor* executor);
	std::pair<AttachState, hise::UriBreakpoint> attachBreakpoint(const hise::UriBreakpoint& bp) override;
	void onUriBreakpointChange(const hise::UriBreakpoint& bp, UriBreakpointListener::ChangeType changeType) override;
	void onBreakpointClear() override;
	UriLocation moveInstructionPointer(const hise::UriBreakpoint&) override { return {}; }
	void stopOnBreakpoint(const hise::UriError& event) override;
	void resumeExecution(NextBreakpointAction action) override;
	void evaluateExpressionOnBreakpoint(const UriLocation::WithExpression& expression,
		const BreakpointEvaluator& callback) override;

	/** Called on the execution worker while it holds the session's read lock. */
	void evaluateOnBreakpointWorker(const UriLocation::WithExpression& expression, const BreakpointEvaluator& callback);

private:

	void reportCompilationError(const String& message, UriLocationBuilder::Ptr locations = nullptr);
	void refreshBreakpointAttachments();
#if SNEX_INTERPRETER_BACKEND
	// Caller holds breakpointLock; the execution worker owns the resolved statement map.
	void updateBreakpointChecksUnderLock();
	bool stopAtBreakpoint(const hise::UriError& event) override;
	void refreshBreakpoints(interpreter::Engine& engine) override;
#endif

	Array<WeakReference<BackendSelectionListener>> backendListeners;
	mutable juce::CriticalSection breakpointLock;
	Array<hise::UriBreakpoint> requestedBreakpoints;
	std::atomic<uint64_t> breakpointRevision { 1 };
	WeakReference<BreakpointExecutor> breakpointExecutor;
#if SNEX_INTERPRETER_BACKEND
	ReferenceCountedObjectPtr<interpreter::Engine> currentInterpreter;
#endif

	String processorId;
	std::unique_ptr<CodeProvider> source;
	const int numChannels;
	std::atomic<bool> useInterpreter { false };
	juce::ReadWriteLock executionLock;
	jit::GlobalScope scope;
	JitObject interpreterObject, jitObject;
	jit::ComplexType::Ptr mainClassType;
	Result lastResult = Result::ok();
	WeakReference<ExternalDataHolder> externalData;

	JUCE_DECLARE_WEAK_REFERENCEABLE(SnexSession);
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexSession);
};

} // namespace snex
