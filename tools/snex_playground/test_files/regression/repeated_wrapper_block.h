/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "half2.wav"
  error: ""
  filename: "regression/repeated_wrapper_block"
END_TEST_DATA
*/
#include <math>
#include <wrap>
#include <parameter>
#include <container>

using Pair = container::chain<parameter::empty, wrap::fix<2, math::add<1>>, wrap::fix_block<8, math::add<1>>>;
wrap::fix_block<8, Pair> node;

int test(ProcessData<2>& data)
{
	node.getObject().get<1>().setParameter<0>(0.5);
	node.process(data);
	return 0;
}
