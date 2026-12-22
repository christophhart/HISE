/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "zero2.wav"
  error: ""
  filename: "regression/fx_reverb_process_overloads"
END_TEST_DATA
*/

/** Setup: A silent stereo block and a native reverb with scriptnode help disabled in the playground.
 *  Scenario: Set damping and call both mono and stereo process overloads.
 *  Expected: Registration and processing work without documentation and the block stays silent.
 */
#include <fx>

fx::reverb r;

int test(ProcessData<2>& data)
{
	r.setDamping(0.5);
	r.process(data.as<ProcessData<1>>());
	r.process(data);
	return 0;
}
