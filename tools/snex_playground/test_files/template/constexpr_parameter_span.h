/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 19
  error: ""
  filename: "template/constexpr_parameter_span"
END_TEST_DATA
*/

static constexpr int getSize(int input)
{
	return Math.max(12, input);
}

constexpr int Size = getSize(19);
span<float, Size> data = { 1.0f };

int main(int input)
{
	return (int)data.size();
}
