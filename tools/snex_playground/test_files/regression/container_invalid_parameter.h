/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 21(21): Invalid container parameter index 1"
  filename: "regression/container_invalid_parameter"
END_TEST_DATA
*/

#include <math>
#include <parameter>
#include <container>

container::chain<parameter::plain<math::add<1>, 0>, math::add<1>> network;

int main(int input)
{
	network.setParameter<1>(3.0);
	return input;
}
