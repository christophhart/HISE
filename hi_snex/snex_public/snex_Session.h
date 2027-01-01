#pragma once

#include <memory>
#include <utility>
#include <cstdint>
#include <functional>

namespace snex
{

#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
namespace jit
{
/** Compile one disposable cable network and report all observations and failures synchronously. */
using CableAssertion = std::function<void(const String&, const String&, const hise::UriLocation&)>;

struct LibraryTestResult
{
	hise::UriError error = hise::UriError::ok();
	bool assertionFailed = false;
	String summary;
	Array<hise::UriError> issues;
};

/** Compile and run the supplied library snapshot synchronously. */
LibraryTestResult runLibraryTests(const Diagnostics::Source& source);

/** Shared entry for the CLI and editor. A false return means the plan could not be compiled. */
bool runSourceTests(const Diagnostics::Source& source, bool standalone,
                    const ExternalPreprocessorDefinition::List& definitions, hise::UriErrorLogger& logger,
                    const CableAssertion& record, int& passed, int& total);

/** A standalone library's production source, including private handwritten node interfaces for DSL binding. */
struct LibraryTestSource
{
	/** Resolve production includes before binding the original DSL blocks. */
	bool prepare(const Diagnostics::Source& source, const ExternalPreprocessorDefinition::List& definitions,
	             hise::UriErrorLogger& logger, bool suites = false);

	/** Validate production, then execute the ordered plan in one fresh library instance. */
	bool runLibraryTests(const std::vector<scriptnode::dsl::Compiler::CableTest>& runs,
	                     hise::UriErrorLogger& logger, const CableAssertion& record, int& passed) const;

	Diagnostics::Report::Ptr analysis;
	Diagnostics::Source original;
	ExternalPreprocessorDefinition::List scopeDefinitions;
	String processed;
	StringArray linked;
	UriLocationBuilder::Ptr locations;
	bool hasTests = false;
};
bool runCableTest(const scriptnode::dsl::Compiler::CableTest& test, hise::UriErrorLogger& logger,
                  const CableAssertion& record);
}
#endif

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

	struct RawStringProvider : public CodeProvider
	{
		RawStringProvider(const String& code_, const String& uri_, const Identifier& instanceId_) :
			code(code_),
			uri(uri_),
			instanceId(instanceId_)
		{};

		String getUri() const override { return uri; }
		std::pair<bool, String> getContent(const String&) const override { return { true, code }; }
		bool saveCode(const String& newCode) override { code = newCode; return true; }
		Identifier getInstanceId() const override { return instanceId; }

		String uri;
		String code;
		Identifier instanceId;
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

	
	SnexSession(const CreateData& cd, std::unique_ptr<CodeProvider> source_);

	Result compile(const String& sourceSnapshot);

	Result compileFromSource();
	void setInitialStateTarget(jit::FunctionCollectionBase::InitialState* target) { initialState = target; }
	void clearRuntimeCallables() override;

	void finaliseRuntimeCallables() override;

	Result initialiseScriptnodeFunctions() override;

	/** Call after the source provider changes its URI or instance identity. */
	void sourceChanged();

	void setUseInterpreter(bool shouldUseInterpreter);
	bool isUsingInterpreter() const { return useInterpreter; }
#if USE_BACKEND
	enum class SessionType { Default, ScriptnodeGraph, DebugInstance };

	SessionType getSessionType() const { return sessionType; }
	void setSessionType(SessionType type) { sessionType = type; }
	String displayName;
#endif

	UriError convertToUriError(const Result& r);
	
	String getUriProcessorId() const override { return cd.getProcessorId(); }
	std::pair<bool, String> getUriContent(const String& uri) const override;
	hise::UriLocation getBaseLocation() const;

	const JitObject& getObject() const { return isUsingInterpreter() ? interpreterObject : jitObject; }
	jit::ComplexType::Ptr getMainClassType() const { return mainClassType; }
	const Result& getLastResult() const { return lastCompileResult; }
	/** Retrieve the original diagnostic after a failed compilation. */
	UriError getLastCompileError();
	jit::GlobalScope& getGlobalScope() { return scope; }
	CodeProvider& getCodeProvider() const { return *source; }
	int getNumChannels() const noexcept { return cd.numChannels; }

#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
	/** Get a fresh source context for this analysis, independent of the session's script directory. */
	virtual jit::SourceLibraries::Provider::Ptr getSourceLibraries() { return nullptr; }
#endif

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

	CreateData getCreateData() const { return cd; }
	bool isSnexExclusive() const { return snexExclusive; }
	const String& getExportSource() const { return exportSource; }
	const String& getExportNamespaces() const { return exportNamespaces; }
	const auto& getParameterEnums() const { return parameterEnums; }
	const StringArray& getUsedRuntimeSignatures() const { return usedRuntimeSignatures; }
	const auto& getCompiledNodeProperties() const { return scriptnodeFunctions.nodeProperties; }

protected:
	void registerCallbacks() override;
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	void replaceSourceBreakpoints(const String& uri, const Array<hise::UriBreakpoint>& breakpoints);
#endif

private:

#if USE_BACKEND
	SessionType sessionType = SessionType::Default;
#endif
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
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	// Owned by original documents, independently of this session's generated code editor.
	Array<hise::UriBreakpoint> sourceBreakpoints;
#endif

	std::unique_ptr<CodeProvider> source;
	bool useInterpreter;
	jit::FunctionCollectionBase::InitialState* initialState = nullptr;
	jit::GlobalScope scope;
	JitObject interpreterObject, jitObject;
#if SNEX_INTERPRETER_BACKEND
	ReferenceCountedObjectPtr<interpreter::Engine> currentInterpreter;
#endif
	jit::ComplexType::Ptr mainClassType;
	bool snexExclusive = false;
	String exportSource, exportNamespaces;
	std::map<String, StringArray> parameterEnums;
	StringArray usedRuntimeSignatures;

	JUCE_DECLARE_WEAK_REFERENCEABLE(SnexSession);
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexSession);
};

} // namespace snex
