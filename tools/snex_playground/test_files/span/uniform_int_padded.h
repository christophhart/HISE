/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: -6
  error: ""
  filename: "span/uniform_int_padded"
END_TEST_DATA
*/

span<int, 203> data = { -3 };

int main(int input)
{
	return data[0] + data[202];
}
