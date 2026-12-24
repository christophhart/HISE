/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 32
  error: ""
  filename: "inheritance/template_plain_parameter"
END_TEST_DATA
*/

#include <math>
#include <parameter>
#include <container>

template <int NV> struct Network: public container::chain<parameter::plain<math::add<NV>, 0>, math::add<NV>>
{
	void bind()
	{
		auto& target = this->get<0>();
		this->getParameter<0>().connect<0>(target);
	}
};

Network<1> first;
Network<1> second;

int main(int input)
{
	// An update before binding must not dereference the null target.
	first.setParameter<0>(99.0);
	first.bind();
	second.bind();
	first.setParameter<0>(3.0);
	second.setParameter<0>(5.0);
	span<float, 2> data = { 0.0f };
	first.processFrame(data);
	first.setParameter<0>((double)input);
	first.processFrame(data);
	second.processFrame(data);
	first.processFrame(data);
	return (int)data[0];
}
