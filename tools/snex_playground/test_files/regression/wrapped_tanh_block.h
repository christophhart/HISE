/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "zero2.wav"
  error: ""
  filename: "regression/wrapped_tanh_block"
END_TEST_DATA
*/
#include <math>
#include <wrap>

wrap::fix_block<16, math::tanh<1>> node;

void prepare(PrepareSpecs ps)
{
	node.prepare(ps);
}

int test(ProcessData<2>& data)
{
	node.process(data);
	return 0;
}
