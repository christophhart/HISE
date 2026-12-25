/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 15
  error: ""
  filename: "regression/inherited_parameter_callback"
END_TEST_DATA
*/

#include <math>
#include <parameter>
#include <container>

#parameters <Offset>
export { Amount[0 .. 10, DefaultValue:3]; };
#endparameters

template <int NV> struct Offset: public container::chain<parameter::plain<math::add<NV>, 0>, math::add<NV>>
{
	SNEX_NODE(Offset);

	Offset()
	{
		getParameter<0>().connect<0>(get<0>());
	}
};

Offset<1> node;

int main(int input)
{
	node.setParameter<0>(3.0);
	span<float, 2> frame = { 0.0f };
	frame[0] = (float)input;
	node.processFrame(frame);
	return (int)frame[0];
}
