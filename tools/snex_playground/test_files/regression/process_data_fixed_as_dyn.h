/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "process2frame2.wav"
  output: "process2frame2.wav"
  error: ""
  filename: "regression/process_data_fixed_as_dyn"
END_TEST_DATA
*/

/** Setup: A fixed two-channel process-data object.
 *  Scenario: View it as dynamic, then cast back to the fixed type.
 *  Expected: Both views refer to the same data and the function returns zero.
 */
int test(ProcessData<2>& data)
{
	auto& dynamic = data.as<ProcessDataDyn>();
	auto& fixed = dynamic.as<ProcessData<2>>();
	return fixed.getNumChannels() - 2;
}
