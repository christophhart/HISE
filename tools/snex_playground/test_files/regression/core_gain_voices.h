/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/core_gain_voices"
END_TEST_DATA
*/

#include <core>

core::gain<1> monoGain;
core::gain<NUM_POLYPHONIC_VOICES> selectedGain;

int main(int input)
{
	monoGain.setGain(-18.0);
	monoGain.setSmoothing(20.0);
	monoGain.setResetValue(-12.0);
	selectedGain.setGain(-6.0);
	selectedGain.reset();
	return input;
}
