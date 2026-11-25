/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "process2frame2.wav"
  output: 1
  error: ""
  filename: "regression/index_frame_processor"
END_TEST_DATA
*/

using IntIndex = index::clamped<2, false>;
using FloatIndex = index::normalised<float, IntIndex>;
index::lerp<FloatIndex> idx;

int test(ProcessData<2>& data)
{
	auto frame = data.toFrameData();
	if (!frame.next())
		return 0;

	idx = 0.25f;
	float sample = idx.getFrom(frame);
	return sample > 0.49f && sample < 0.51f;
}
