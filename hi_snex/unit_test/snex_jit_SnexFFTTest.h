namespace snex
{
class SnexFFTTest : public jit::FilterableUnitTest
{
public:
	SnexFFTTest() : FilterableUnitTest("snex_fft_tests", "snex_basic") {}

	void runTest() override
	{
		testWrapperAccess();
		testSpectrum();
		testInverse();
		testFallback();
		testInplace();
		testLevels();
		testAnalysis();
		testSynthesis();
		testExternalFile();
		testXYZSelection();
	}

private:
	void testWrapperAccess();
	void testSpectrum();
	void testInverse();
	void testFallback();
	void testInplace();
	void testLevels();
	void testAnalysis();
	void testSynthesis();
	void testExternalFile();
	void testXYZSelection();
};
}
