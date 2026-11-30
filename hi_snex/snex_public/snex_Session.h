#pragma once

#include <atomic>
#include <memory>
#include <utility>
#include <cstdint>
#include <functional>

namespace snex
{

/** A stable source and compilation context. Scheduling and test execution live outside this class. */
class SnexSession : public ReferenceCountedObject,
					public hise::UriBreakpoint::Owner,
					public ExternalDataHolder
{
public:
	using Ptr = ReferenceCountedObjectPtr<SnexSession>;

	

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

	/** Rebuild node-specific transforms for a captured channel capacity before compiling.
	 *  Configure is called under the session's compilation lock; it must not access
	 *  audio-thread state or a shared source provider. Queued callers must capture
	 *  transform inputs by value. Failed compilations restore the previous
	 *  transformers and capacity; existing executables remain valid.
	 */
	Result compile(const String& sourceSnapshot, int maximumChannels,
		const std::function<void(jit::GlobalScope&)>& configureTransforms);
	Result compileFromSource();

	/** Call after the source provider changes its URI or instance identity. */
	void sourceChanged();

	void setUseInterpreter(bool shouldUseInterpreter);
	bool isUsingInterpreter() const { return useInterpreter.load(); }

	UriError convertToUriError(const Result& r);
	
	String getUriProcessorId() const override { return processorId; }
	std::pair<bool, String> getUriContent(const String& uri) const override;
	hise::UriLocation getBaseLocation() const;

	const JitObject& getObject() const { return useInterpreter.load() ? interpreterObject : jitObject; }
	juce::ReadWriteLock& getExecutionLock() { return executionLock; }
	jit::ComplexType::Ptr getMainClassType() const { return mainClassType; }
	const Result& getLastResult() const { return lastResult; }
	jit::GlobalScope& getGlobalScope() { return scope; }
	CodeProvider& getCodeProvider() const { return *source; }
	int getNumChannels() const noexcept { return numChannels.load(std::memory_order_acquire); }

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

	std::pair<AttachState, hise::UriBreakpoint> attachBreakpoint(const hise::UriBreakpoint& bp) override;
	void onUriBreakpointChange(const hise::UriBreakpoint& bp, UriBreakpointListener::ChangeType changeType) override;
	void onBreakpointClear() override;
	
	struct SnexErrorLogger : public UriErrorLogger
	{
		SnexErrorLogger(SnexSession& parent_) :
			parent(parent_)
		{};

		String getUriProcessorId() const override { return parent.getUriProcessorId(); }
		std::pair<bool, String> getUriContent(const String& uri) const override
		{
			return parent.getUriContent(uri);
		}

		void handleAsyncUpdate() override {}

		SnexSession& parent;
	} errorProvider;

	std::map<Identifier, Callable> getCallables();

private:

	void reportCompilationError(const String& message, UriLocationBuilder::Ptr locations = nullptr);
	void refreshBreakpointAttachments();
#if SNEX_INTERPRETER_BACKEND
	// Caller holds breakpointLock; the execution worker owns the resolved statement map.
	void updateBreakpointChecksUnderLock();
#endif

	Array<WeakReference<BackendSelectionListener>> backendListeners;
	mutable juce::CriticalSection breakpointLock;
	Array<hise::UriBreakpoint> requestedBreakpoints;

	String processorId;
	std::unique_ptr<CodeProvider> source;
	std::atomic<int> numChannels;
	std::atomic<bool> useInterpreter { false };
	juce::ReadWriteLock executionLock;
	jit::GlobalScope scope;
	JitObject interpreterObject, jitObject;
#if SNEX_INTERPRETER_BACKEND
	ReferenceCountedObjectPtr<interpreter::Engine> currentInterpreter;
#endif
	jit::ComplexType::Ptr mainClassType;
	Result lastResult = Result::ok();
	WeakReference<ExternalDataHolder> externalData;

	JUCE_DECLARE_WEAK_REFERENCEABLE(SnexSession);
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexSession);
};

} // namespace snex
