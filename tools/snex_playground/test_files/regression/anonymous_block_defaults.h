/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 4
  output: 13
  error: ""
  filename: "regression/anonymous_block_defaults"
END_TEST_DATA
*/
// The constructor must not overwrite the default value of pad.
struct Box
{
	int pad = 9;
	int value = 0;
	Box(int input) { value = input; }
};

int test(int input)
{
	Box local(input);
	return local.pad + local.value;
}
