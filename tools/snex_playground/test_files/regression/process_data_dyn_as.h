/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 2
  output: 2
  error: ""
  filename: "regression/process_data_dyn_as"
END_TEST_DATA
*/

/** Setup: A dynamic process-data object with two channels.
 *  Scenario: Cast it to a fixed two-channel reference.
 *  Expected: The reference exposes the fixed channel count without copying the object.
 */
int test(int channels)
{
	ProcessDataDyn data;
	data.numChannels = channels;
	auto& fixed = data.as<ProcessData<2>>();
	return fixed.getNumChannels();
}
