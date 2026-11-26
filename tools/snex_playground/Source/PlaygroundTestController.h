#pragma once

#include <memory>

#include "PlaygroundCodeProvider.h"

/** Standalone test-file workflow. The session owns the source provider and
 *  outlives this controller.
 */
class PlaygroundTestController : public snex::SnexSession::BackendSelectionListener,
	public hise::UriErrorLogger::Listener
{
public:
	PlaygroundTestController(snex::SnexSession::Ptr session_, PlaygroundCodeProvider& provider_);
	~PlaygroundTestController() override;

	void sourceChanged();
	void postCompileCallback() override;

	void onBackendSelection(bool useInterpreter) override;
	void onError(const hise::UriError&, int) override {}
	void onClear(hise::UriErrorLogger::SourceType sourceType) override;
	int getSourceTypeMask() const override { return hise::UriError::Compilation; }

private:
	void reportTestFailure(const juce::String& message);
	void runTest(const juce::Result& compilationResult);

	const snex::SnexSession::Ptr session;
	PlaygroundCodeProvider& provider;
	juce::String requestedSnapshot;
	juce::String compiledSnapshot;
	juce::Result preparationResult = juce::Result::ok();
	std::unique_ptr<snex::jit::JitFileTestCase> test;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaygroundTestController);
};
