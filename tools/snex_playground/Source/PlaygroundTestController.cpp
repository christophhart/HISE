#include "PlaygroundTestController.h"

using namespace juce;

PlaygroundTestController::PlaygroundTestController(snex::SnexSession::Ptr session_, PlaygroundCodeProvider& provider_) :
	session(session_),
	provider(provider_)
{
	jassert(session != nullptr);
	jassert(&session->getCodeProvider() == &provider);
	session->errorProvider.addListener(this, false);
}

PlaygroundTestController::~PlaygroundTestController()
{
	session->errorProvider.removeListener(this);
}

void PlaygroundTestController::sourceChanged()
{
	test.reset();
	requestedSnapshot.clear();
	compiledSnapshot.clear();
	preparationResult = Result::ok();
	shouldPrepare = false;
}

void PlaygroundTestController::setCompileSnapshot(const String& snapshot)
{
	requestedSnapshot = snapshot;
	shouldPrepare = true;
}

void PlaygroundTestController::reportTestFailure(const String& message)
{
	for (const auto& entry : session->errorProvider.getErrorList(hise::UriError::Runtime))
		if (entry.first.errorType == hise::UriError::Error && entry.first.errorMessage == message)
			return;

	hise::UriError error;
	error.errorType = hise::UriError::Error;
	error.errorMessage = "Test failed: " + message;
	error.fillLocation(session->getBaseLocation());
	error.line = 1;
	error.col = 1;
	session->errorProvider.logUriError(hise::UriError::Runtime, error);
}

void PlaygroundTestController::onClear(hise::UriErrorLogger::SourceType sourceType)
{
	if (!(sourceType & hise::UriError::Compilation) || !shouldPrepare)
		return;

	shouldPrepare = false;
	test.reset();
	compiledSnapshot.clear();
	preparationResult = Result::ok();

	if (provider.getUri() != "UnsavedTest.h" || requestedSnapshot.contains("BEGIN_TEST_DATA"))
	{
		test = std::make_unique<snex::jit::JitFileTestCase>(session->getGlobalScope(), requestedSnapshot);
		preparationResult = test->prepareSessionCompilation();
	}
}

void PlaygroundTestController::compilationSucceeded()
{
	if (preparationResult.failed())
	{
		reportTestFailure(preparationResult.getErrorMessage());
		return;
	}

	compiledSnapshot = requestedSnapshot;
}

Result PlaygroundTestController::runSelectedTest(const String& snapshot)
{
	if (test == nullptr || compiledSnapshot != snapshot || session->getLastResult().failed())
		return Result::ok();

	// Rebuild fixture inputs for each execution; compiled object state remains backend-owned.
	test = std::make_unique<snex::jit::JitFileTestCase>(session->getGlobalScope(), snapshot);
	return test->testWithCompiledObject(session->getObject(), session->getLastResult());
}
