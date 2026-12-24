/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 29
  error: ""
  filename: "inheritance/template_fixed_base"
END_TEST_DATA
*/

template <int Factor> struct Scale
{
	int apply(int input)
	{
		return input * Factor;
	}
};

template <int Bias> struct Node: public Scale<2>
{
	int process(int input)
	{
		return apply(input) + Bias;
	}
};

Node<5> instance;

int main(int input)
{
	return instance.process(input);
}
