namespace snex
{
class SnexFFTTest : public jit::FilterableUnitTest
{
public:
	SnexFFTTest() : FilterableUnitTest("snex_fft_tests", "snex_basic") {}

	void runTest() override
	{
		testSpectrum();
		testInverse();
	}

private:
	void testSpectrum();
	void testInverse();
};
}
