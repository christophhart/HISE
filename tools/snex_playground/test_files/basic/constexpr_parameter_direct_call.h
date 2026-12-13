/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 19
  error: ""
  filename: "basic/constexpr_parameter_direct_call"
END_TEST_DATA
*/

static constexpr int getSize(int input)
{
	return Math.max(12, input);
}

int main(int input)
{
	return getSize(19);
}
