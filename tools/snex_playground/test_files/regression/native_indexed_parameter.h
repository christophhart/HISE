/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 15
  error: ""
  filename: "regression/native_indexed_parameter"
END_TEST_DATA
*/

#include <math>

math::add<1> add;

int main(int input)
{
	span<float, 2> frame = { 3.0f };
	add.setParameter<0>((double)input);
	add.processFrame(frame);
	return (int)frame[0];
}
