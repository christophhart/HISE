/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 1
  output: 7
  error: ""
  filename: "regression/namespace_root_constructor"
END_TEST_DATA
*/
struct Foo
{
	int v = 1;

	Foo()
	{
		v = 7;
	}
};

namespace A
{
	Foo x;
}

int main(int unused)
{
	return A::x.v;
}
