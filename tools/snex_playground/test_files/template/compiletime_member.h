/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "template/compiletime_member"
END_TEST_DATA
*/

#include <math>
#include <parameter>

template <typename List> struct Sender
{
	List parameters;

	template <int P> void send(double value)
	{
		parameters.template call<P>(value);
	}
};

using Control = parameter::plain<math::add<1>, 0>;
Sender<parameter::list<Control, Control>> sender;
math::add<1> node;

int main(int input)
{
	sender.parameters.template get<1>().template connect<0>(node);
	sender.send<1>((double)input);
	span<float, 2> data = { 0.0f };
	node.processFrame(data);
	return (int)data[0];
}
