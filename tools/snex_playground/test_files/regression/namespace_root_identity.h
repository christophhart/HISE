/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 1
  output: 7335
  error: ""
  filename: "regression/namespace_root_identity"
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
	int n = 2;
	Foo x;
}

namespace B
{
	int n = 3;
}

int A_n = 5;

int main(int x)
{
	A::n += x;
	return A::x.v * 1000 + A::n * 100 + B::n * 10 + A_n;
}
