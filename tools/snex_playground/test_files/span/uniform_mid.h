/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 14
  error: ""
  filename: "span/uniform_mid"
END_TEST_DATA
*/

span<int, 96> data = { 7 };

int main(int input)
{
	return data[0] + data[95];
}
