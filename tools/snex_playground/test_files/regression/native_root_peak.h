/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/native_root_peak"
END_TEST_DATA
*/

#include <core>

core::peak peak;

int test(int input)
{
	return input;
}
