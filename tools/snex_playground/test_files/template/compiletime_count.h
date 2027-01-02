/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 23
  error: ""
  filename: "template/compiletime_count"
END_TEST_DATA
*/

#include <parameter>

parameter::list<parameter::empty, parameter::empty> a;
parameter::list<parameter::empty, parameter::empty, parameter::empty> b;

int main(int input)
{
	constexpr int slots = a.getNumParameters();
	return slots * 10 + b.getNumParameters();
}
