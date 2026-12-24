/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 30
  error: ""
  filename: "inheritance/template_native_chain"
END_TEST_DATA
*/

#include <math>
#include <parameter>
#include <container>

template <int NV> struct Network: public container::chain<parameter::empty, math::add<NV>, math::mul<NV>>
{
};

Network<1> network;

int main(int input)
{
	span<float, 2> frame = { 0.0f };
	frame[0] = (float)input;
	network.get<0>().setValue(3.0);
	network.get<1>().setValue(2.0);
	network.processFrame(frame);
	return (int)frame[0];
}
