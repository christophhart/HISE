/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 19
  error: ""
  filename: "template/constexpr_parameter_member"
END_TEST_DATA
*/

template <int N> struct C
{
	static constexpr int getSize(int input)
	{
		return Math.max(N, input);
	}
};

static constexpr int Size = C<12>::getSize(19);

int main(int input)
{
	return Size;
}
