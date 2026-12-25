/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 1221
  error: ""
  filename: "regression/chain_generic_channels"
END_TEST_DATA
*/

#include <parameter>
#include <container>

template <int NV> struct Child
{
	SNEX_NODE(Child);
	template <int C> void processFrame(span<float, C>& frame)
	{
		frame[0] = (float)C;
	}
};

container::chain<parameter::empty, Child<1>> chain;

int main(int input)
{
	span<float, 1> mono = { 0.0f };
	span<float, 2> stereo = { 0.0f };
	chain.processFrame(mono);
	chain.processFrame(stereo);
	return input * 100 + (int)stereo[0] * 10 + (int)mono[0];
}
