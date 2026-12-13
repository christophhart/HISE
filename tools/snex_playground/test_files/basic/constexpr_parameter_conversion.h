/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 22
  error: ""
  filename: "basic/constexpr_parameter_conversion"
END_TEST_DATA
*/

static constexpr int getSize(float input)
{
	return (int)input + 3;
}

static constexpr int Size = getSize(19);

int main(int input)
{
	return Size;
}
