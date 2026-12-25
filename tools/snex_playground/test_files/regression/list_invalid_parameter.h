/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 22(24): Invalid container parameter index 2"
  filename: "regression/list_invalid_parameter"
END_TEST_DATA
*/

#include <math>
#include <parameter>
#include <container>

using Control = parameter::plain<math::add<1>, 0>;
container::chain<parameter::list<Control, Control>, math::add<1>> network;

int main(int input)
{
	network.getParameter<2>().connect<0>(network.get<0>());
	return input;
}
