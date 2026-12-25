/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/parameter_list_call"
END_TEST_DATA
*/

#include <math>
#include <parameter>

using Control = parameter::plain<math::add<1>, 0>;
parameter::list<Control, Control> controls;
math::add<1> node;

int main(int input)
{
	controls.get<1>().connect<0>(node);
	controls.call<1>((double)input);
	span<float, 2> data = { 0.0f };
	node.processFrame(data);
	return (int)data[0];
}
