/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 4
  output: 4
  error: ""
  filename: "regression/anonymous_block_constructor"
END_TEST_DATA
*/
struct Box
{
	int value = 0;
	Box(int input) { value = input; }
};

int test(int input)
{
	Box local(input);
	return local.value;
}
