/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 48
  error: ""
  filename: "inheritance/template_dependent_base"
END_TEST_DATA
*/

template <int Factor> struct Scale
{
	int apply(int input)
	{
		return input * Factor;
	}
};

template <int NV> struct Node: public Scale<NV>
{
};

Node<1> mono;
Node<3> poly;

int main(int input)
{
	return mono.apply(input) + poly.apply(input);
}
