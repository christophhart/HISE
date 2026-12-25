/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 353935
  error: ""
  filename: "inheritance/template_parameter_list"
END_TEST_DATA
*/

#include <math>
#include <parameter>
#include <container>

template <int NV> struct Network: public container::chain<
	parameter::list<parameter::plain<math::add<NV>, 0>, parameter::plain<math::add<NV>, 0>>,
	math::add<NV>, math::mul<NV>, math::add<NV>>
{
	Network()
	{
		getParameter<0>().connect<0>(get<0>());
		getParameter<1>().connect<0>(get<2>());
		get<1>().setParameter<0>(2.0);
	}
};

Network<1> network;

int render(int input)
{
	span<float, 2> data = { 0.0f };
	data[0] = (float)input;
	network.processFrame(data);
	return (int)data[0];
}

int main(int input)
{
	network.setParameter<0>(3.0);
	network.setParameter<1>(5.0);
	int a = render(input);
	network.setParameter<0>(5.0);
	int b = render(input);
	network.setParameter<1>(1.0);
	int c = render(input);
	return a * 10000 + b * 100 + c;
}
