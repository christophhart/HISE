#pragma once

#include <memory>
#include <utility>
#include <cstdint>
#include <functional>

namespace snex
{

/** A stable source and compilation context. Scheduling and test execution live outside this class. */
class SnexSession : public SnexCallableObjectBase,
					public hise::UriBreakpoint::Owner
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

	struct Factory : public snex::Types::CompilerFactory
	{
		Factory(bool interpreter, const StringArray& optimizations) :
		  CompilerFactory(optimizations),
		  useInterpreter(interpreter)
		{};

		Result addSourceToCompile(const UriLocation::WithExpression& bl, const String& source, int numChannels) override;

		std::pair<bool, String> createCppCode(const UriLocation::WithExpression& url) const override;

		void registerTypes();

		Identifier getFactoryId() const override { Identifier id(useInterpreter ? "interpreter" : "jit"); return id; }

		ReferenceCountedArray<SnexSession> getCompiledSessions(const std::vector<UriLocation::WithExpression>& urls) const
		{
			ReferenceCountedArray<SnexSession> list;

			for (auto l : createdObjects)
			{
				if (auto sn = dynamic_cast<SnexSession*>(l))
				{
					UriLocation::WithExpression thisUrl({ sn->getCodeProvider().getInstanceId().toString(), sn->getBaseLocation() });

					if (std::find(urls.begin(), urls.end(), thisUrl) != urls.end())
					{
						list.add(sn);
					}
				}
			}

			return list;
		}

	private:

		const bool useInterpreter = false;

		struct SessionItem : public ReferenceCountedObject
		{
			SnexSession::Ptr create(const SnexCallableObjectBase::CreateData& cd);

			UriLocation::WithExpression baseLocation;
			Value v;
			int numChannels;
		};

		ReferenceCountedArray<SessionItem> sessionItems;
	};

	SnexSession(const String& processorId_, std::unique_ptr<CodeProvider> source_, int numChannels_ = 2);

	Result compile(const String& sourceSnapshot);

	/** Rebuild node-specific transforms for a captured channel capacity before compiling.
	 *  The caller must serialize compilation with execution and backend selection.
	 *  Queued callers must capture transform inputs by value. Failed compilations
	 *  restore the previous transformers and capacity; existing executables remain valid.
	 */
	Result compile(const String& sourceSnapshot, int maximumChannels,
		const std::function<void(jit::GlobalScope&)>& configureTransforms);
	Result compileFromSource();
	void clearRuntimeCallables() override;

	void finaliseRuntimeCallables() override;

	/** Call after the source provider changes its URI or instance identity. */
	void sourceChanged();

	void setUseInterpreter(bool shouldUseInterpreter);
	bool isUsingInterpreter() const { return useInterpreter; }

	UriError convertToUriError(const Result& r);
	
	String getUriProcessorId() const override { return processorId; }
	std::pair<bool, String> getUriContent(const String& uri) const override;
	hise::UriLocation getBaseLocation() const;

	const JitObject& getObject() const { return isUsingInterpreter() ? interpreterObject : jitObject; }
	jit::ComplexType::Ptr getMainClassType() const { return mainClassType; }
	const Result& getLastResult() const { return lastResult; }
	jit::GlobalScope& getGlobalScope() { return scope; }
	CodeProvider& getCodeProvider() const { return *source; }
	int getNumChannels() const noexcept { return numChannels; }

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

	void checkRealtimeSafety(Diagnostics::Report::Ptr report);

	Result setOverrideOptimizations(const StringArray& optimizationList);

protected:
	void registerCallbacks() override;

private:

	StringArray forcedOptimizations;

	void setScriptnodeFunction(ScriptnodeCallbacks::ID cb, const FunctionData& f, const TypeInfo& firstArgFromInterpreter);

	bool runtimeCallablesFinalised = false;
	Array<NamespacedIdentifier> hiseRuntimeClasses;

	void refreshCallables();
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
	int numChannels;
	bool useInterpreter = false;
	jit::GlobalScope scope;
	JitObject interpreterObject, jitObject;
#if SNEX_INTERPRETER_BACKEND
	ReferenceCountedObjectPtr<interpreter::Engine> currentInterpreter;
#endif
	jit::ComplexType::Ptr mainClassType;
	Result lastResult = Result::ok();

	JUCE_DECLARE_WEAK_REFERENCEABLE(SnexSession);
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexSession);
};

} // namespace snex
