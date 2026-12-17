namespace snex
{
class SnexFFTTest : public jit::FilterableUnitTest
{
public:
	SnexFFTTest() : FilterableUnitTest("snex_fft_tests", "snex_basic") {}

	void runTest() override
	{
		testSizeParameter();
		testReconfiguration();
		testWrapperAccess();
		testSpectrum();
		testInverse();
		testFallback();
		testInplace();
		testLevels();
		testFormats();
		testVectorBackends();
		testSnexVectorMath();
		testSnexFFTInfo();
		testSnexFFTWrapper();
		testSnexFFTProcessing();
		testSnexFFTIntegration();
		testSnexFFTModes();
		testSnexFFTPlayer();
		testSnexFFTExamples();
		testPortableFFTLifetime();
		testNativeRootLifetime();
		testNativeCopyPolicy();
		testConversionParity();
		testComplexArithmetic();
		testRealMath();
		profileVectorMath();
		testAnalysis();
		testSynthesis();
		testExternalFile();
		testCentreGrid();
		testInputHops();
		testOutputHops();
		testLoopPlayback();
		testSourceRate();
		testManualPosition();
		testXYZSelection();
	}

private:
	void testSizeParameter();
	void testReconfiguration();
	void testWrapperAccess();
	void testSpectrum();
	void testInverse();
	void testFallback();
	void testInplace();
	void testLevels();
	void testFormats();
	void testVectorBackends();
	void testSnexVectorMath();
	void testSnexFFTInfo();
	void testSnexFFTWrapper();
	void testSnexFFTProcessing();
	void testSnexFFTIntegration();
	void testSnexFFTModes();
	void testSnexFFTPlayer();
	void testSnexFFTExamples();
	void testPortableFFTLifetime();
	void testNativeRootLifetime();
	void testNativeCopyPolicy();
	void testConversionParity();
	void testComplexArithmetic();
	void testRealMath();
	void profileVectorMath();
	void testAnalysis();
	void testSynthesis();
	void testExternalFile();
	void testCentreGrid();
	void testInputHops();
	void testOutputHops();
	void testLoopPlayback();
	void testSourceRate();
	void testManualPosition();
	void testXYZSelection();
};
}
