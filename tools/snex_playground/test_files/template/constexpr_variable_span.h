/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 19
  error: ""
  filename: "template/constexpr_variable_span"
END_TEST_DATA
*/

constexpr int Size = 19;
span<float, Size> data = { 1.0f };

int main(int input)
{
	return (int)data.size();
}
