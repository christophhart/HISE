/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "zero2.wav"
  error: ""
  filename: "regression/process_data_dyn_num_channels"
END_TEST_DATA
*/

/** Setup: A two-channel process-data block viewed through ProcessDataDyn.
 *  Scenario: Query the channel count on the dynamic view.
 *  Expected: The runtime channel count is two on both backends.
 */
int test(ProcessData<2>& data)
{
	return data.as<ProcessDataDyn>().getNumChannels() - 2;
}
