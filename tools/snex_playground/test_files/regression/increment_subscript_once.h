/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 221
  error: ""
  filename: "regression/increment_subscript_once"
END_TEST_DATA
*/

int cursor = 0;

int nextIndex()
{
	int old = cursor;
	cursor += 1;
	return old;
}

int test(int input)
{
	span<int, 3> values = { 1, 2, 3 };
	cursor = 0;
	values[nextIndex()]++;
	return values[0] * 100 + values[1] * 10 + cursor;
}
