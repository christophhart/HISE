/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "zero2.wav"
  error: ""
  filename: "regression/frame_processor_last_frame"
END_TEST_DATA
*/

/** Setup: A silent stereo block and its FrameProcessor.
 *  Scenario: Modify only the last frame and exhaust next(), then read the channel buffers.
 *  Expected: The last frame is written back when next() returns false.
 */
int test(ProcessData<2>& data)
{
	int numSamples = data.getNumSamples();
	if (numSamples == 0)
		return 1;

	auto frame = data.toFrameData();
	int frameIndex = 0;

	while (frame.next())
	{
		if (frameIndex == numSamples - 1)
		{
			frame[0] = 1.0f;
			frame[1] = -1.0f;
		}

		++frameIndex;
	}

	auto left = data[0];
	auto right = data[1];
	int last = numSamples - 1;
	int failed = frameIndex != numSamples || left[last] != 1.0f || right[last] != -1.0f;

	// Restore the silent input so the audio fixture remains unchanged.
	left[last] = 0.0f;
	right[last] = 0.0f;
	return failed;
}
