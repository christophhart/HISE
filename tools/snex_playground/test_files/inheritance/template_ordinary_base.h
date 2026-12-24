/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 17
  error: ""
  filename: "inheritance/template_ordinary_base"
END_TEST_DATA
*/

struct Base
{
	int offset = 5;

	int apply(int input)
	{
		return input + offset;
	}
};

template <int NV> struct Node: public Base
{
};

Node<1> instance;

int main(int input)
{
	return instance.apply(input);
}
