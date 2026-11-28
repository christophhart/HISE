/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 39
  error: ""
  filename: "regression/channel_template_deduction"
END_TEST_DATA
*/

struct MyProcessor
{
	template <int C> void process(ProcessData<C>& data) {}

	template <int C> void processFrame(span<float, C>& frame)
	{
		frame[0] = (float)(C * 13);
	}
};

MyProcessor instance;

void process1(ProcessData<1>& data) { instance.process(data); }
void process2(ProcessData<2>& data) { instance.process(data); }
void processFrame1(span<float, 1>& frame) { instance.processFrame(frame); }
void processFrame2(span<float, 2>& frame) { instance.processFrame(frame); }

int test(int input)
{
	span<float, 1> mono = { 0.0f };
	span<float, 2> stereo = { 0.0f, 0.0f };
	processFrame1(mono);
	processFrame2(stereo);
	return (int)(mono[0] + stereo[0]);
}
