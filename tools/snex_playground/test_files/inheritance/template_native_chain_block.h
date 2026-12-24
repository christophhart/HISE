/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: ProcessData<2>
  input: "zero2.wav"
  output: "half2.wav"
  error: ""
  filename: "inheritance/template_native_chain_block"
END_TEST_DATA
*/

#include <math>
#include <parameter>
#include <container>

template <int NV> struct Network: public container::chain<parameter::empty, math::add<NV>, math::mul<NV>>
{
	void configure()
	{
		get<0>().setValue(0.25);
		this->get<1>().setValue(2.0);
	}
};

Network<NUM_POLYPHONIC_VOICES> network;

int test(ProcessData<2>& data)
{
	network.configure();
	network.process(data);
	return 0;
}
