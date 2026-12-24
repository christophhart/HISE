/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 80
  error: ""
  filename: "inheritance/template_base_methods"
END_TEST_DATA
*/

template <int Factor> struct Base
{
	int value = 0;

	template <int P> void setParameter(double v)
	{
		value = (int)v * Factor + P;
	}

	template <int I> int get()
	{
		return value + I;
	}
};

template <int NV> struct Node: public Base<NV>
{
	int read()
	{
		return get<2>();
	}
};

Node<2> node;
Node<1> other;

int main(int input)
{
	node.setParameter<3>((double)input);
	other.setParameter<2>((double)input);
	return node.get<5>() + node.read() + other.get<5>();
}
