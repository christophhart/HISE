/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "process2frame2.wav"
  output: "process2frame2.wav"
  error: ""
  filename: "regression/frame_processor_iteration"
END_TEST_DATA
*/

/** Setup: A two-channel ProcessData buffer and its FrameProcessor.
 *  Scenario: Iterate each frame with a range-based loop.
 *  Expected: The buffer remains unchanged and the function returns zero.
 */
int test(ProcessData<2>& data)
{
	auto frame = data.toFrameData();
	while (frame.next())
		for (auto& sample : frame)
			sample = sample;
	return 0;
}
