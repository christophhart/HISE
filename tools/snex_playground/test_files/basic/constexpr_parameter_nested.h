/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 19
  error: ""
  filename: "basic/constexpr_parameter_nested"
END_TEST_DATA
*/

static constexpr int getInput()
{
	return 19;
}

static constexpr int getSize(int input)
{
	return Math.max(12, input);
}

static constexpr int Size = getSize(getInput());

int main(int input)
{
	return Size;
}
