/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "zero2.wav"
  error: ""
  filename: "regression/process_data_dyn_as"
END_TEST_DATA
*/

/** Setup: A dynamic process-data object with two channels.
 *  Scenario: Cast it to a fixed two-channel reference.
 *  Expected: The reference exposes the fixed channel count without copying the object.
 */
int checkChannels(ProcessDataDyn& data)
{
	auto& fixed = data.as<ProcessData<2>>();
	return fixed.getNumChannels();
}

int test(ProcessData<2>& input)
{
	return checkChannels(input.as<ProcessDataDyn>()) - 2;
}
