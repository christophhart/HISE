/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 66
  error: ""
  filename: "inheritance/template_root_constructor"
END_TEST_DATA
*/

template <int N> struct Base
{
	int value = 1;

	Base()
	{
		value += N;
	}
};

template <int N> struct Derived: public Base<N>
{
	Derived()
	{
		value *= 2;
	}
};

Derived<1> first;
Derived<3> second;

int main(int input)
{
	Derived<2> local;
	return input + 10 * first.value + second.value + local.value;
}
