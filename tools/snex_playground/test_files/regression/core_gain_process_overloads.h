/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "zero2.wav"
  error: ""
  filename: "regression/core_gain_process_overloads"
END_TEST_DATA
*/

/** Setup: A stereo block and a native gain node.
 *  Scenario: Call the mono, stereo, and dynamic process overloads in one MIR function.
 *  Expected: All overloads resolve and the silent buffer remains unchanged.
 */

#include <core>

core::gain<1> gain;

int test(ProcessData<2>& data)
{
	gain.process(data.as<ProcessData<1>>());
	gain.process(data);
	gain.process(data.as<ProcessDataDyn>());
	return 0;
}
