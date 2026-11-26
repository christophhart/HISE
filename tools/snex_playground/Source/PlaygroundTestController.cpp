#include "PlaygroundTestController.h"

using namespace juce;

PlaygroundTestController::PlaygroundTestController(snex::SnexSession::Ptr session_, PlaygroundCodeProvider& provider_) :
	session(session_),
	provider(provider_)
{
	jassert(session != nullptr);
	jassert(&session->getCodeProvider() == &provider);
	session->addListener(this, false);
	session->addBackendSelectionListener(this);
}

PlaygroundTestController::~PlaygroundTestController()
{
	session->removeListener(this);
	session->removeBackendSelectionListener(this);
}

void PlaygroundTestController::sourceChanged()
{
	test.reset();
	requestedSnapshot.clear();
	compiledSnapshot.clear();
	preparationResult = Result::ok();
}

void PlaygroundTestController::reportTestFailure(const String& message)
{
	for (const auto& entry : session->getErrorList(hise::UriError::Runtime))
		if (entry.first.errorType == hise::UriError::Error && entry.first.errorMessage == message)
			return;

	hise::UriError error;
	error.errorType = hise::UriError::Error;
	error.errorMessage = "Test failed: " + message;
	error.fillLocation(session->getBaseLocation());
	error.line = 1;
	error.col = 1;
	session->logUriError(hise::UriError::Runtime, error);
}

void PlaygroundTestController::onClear(hise::UriErrorLogger::SourceType sourceType)
{
	if (!(sourceType & hise::UriError::Compilation))
		return;

	test.reset();
	compiledSnapshot.clear();
	requestedSnapshot = provider.getDocument().getAllContent();
	preparationResult = Result::ok();

	if (provider.getSourceFile().existsAsFile() || requestedSnapshot.contains("BEGIN_TEST_DATA"))
	{
		test = std::make_unique<snex::jit::JitFileTestCase>(session->getGlobalScope(), requestedSnapshot);
		preparationResult = test->prepareSessionCompilation();
	}
}

void PlaygroundTestController::postCompileCallback()
{
	if (requestedSnapshot != provider.getDocument().getAllContent())
		return;

	if (preparationResult.failed())
	{
		reportTestFailure(preparationResult.getErrorMessage());
		return;
	}

	compiledSnapshot = requestedSnapshot;

	if (test != nullptr)
		runTest(session->getLastResult());
}

void PlaygroundTestController::onBackendSelection(bool)
{
	if (test == nullptr || compiledSnapshot.isEmpty() ||
		compiledSnapshot != provider.getDocument().getAllContent() || session->getLastResult().failed())
		return;

	// Recreate the fixture so its input and expected-output state does not carry across runs.
	auto nextTest = std::make_unique<snex::jit::JitFileTestCase>(session->getGlobalScope(), compiledSnapshot);
	auto preparation = nextTest->prepareSessionCompilation();

	if (preparation.failed())
	{
		reportTestFailure(preparation.getErrorMessage());
		return;
	}

	test = std::move(nextTest);
	runTest(session->getLastResult());
}

void PlaygroundTestController::runTest(const Result& compilationResult)
{
	jassert(test != nullptr);
	const auto testResult = test->testWithCompiledObject(session->getObject(), compilationResult);

	if (testResult.failed())
		reportTestFailure(testResult.getErrorMessage());
}
