/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 1
  output: 33
  error: ""
  filename: "regression/namespace_root_variables"
END_TEST_DATA
*/
namespace A
{
	int n = 2;
}

namespace B
{
	int n = 3;
}

int main(int x)
{
	A::n += x;
	return A::n * 10 + B::n;
}
