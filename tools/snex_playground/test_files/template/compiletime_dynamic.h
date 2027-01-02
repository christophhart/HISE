/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: "Line 15(20): Can't assign static constant to a dynamic expression"
  filename: "template/compiletime_dynamic"
END_TEST_DATA
*/

int main(int input)
{
	if constexpr (input)
		return 1;
	return 0;
}
