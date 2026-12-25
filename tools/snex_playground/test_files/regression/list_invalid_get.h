/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 21(16): Invalid container parameter index 2"
  filename: "regression/list_invalid_get"
END_TEST_DATA
*/

#include <math>
#include <parameter>

using Control = parameter::plain<math::add<1>, 0>;
parameter::list<Control, Control> controls;

int main(int input)
{
	controls.get<2>().call(1.0);
	return input;
}
