/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: "Line 21(15): Invalid chain connection index 2"
  filename: "regression/parameter_chain_invalid_connect"
END_TEST_DATA
*/

#include <math>
#include <parameter>
using Target = math::add<1>;
using Leaf = parameter::plain<Target, 0>;
parameter::chain<ranges::Identity, Leaf, Leaf> amount;
Target target;
int main(int x)
{
	amount.connect<2>(target);
	return x;
}
