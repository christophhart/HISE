/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 19(17): Invalid parameter index 1"
  filename: "regression/native_invalid_parameter"
END_TEST_DATA
*/

#include <math>

math::add<1> add;

int main(int input)
{
	add.setParameter<1>(3.0);
	return input;
}
