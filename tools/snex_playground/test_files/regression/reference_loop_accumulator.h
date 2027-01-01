/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: -1
  output: 5
  error: ""
  filename: "regression/reference_loop_accumulator"
END_TEST_DATA
*/

void add(int& total, int value)
{
	total += value;
}

int main(int x)
{
	span<int, 3> values = { 1, 2, 3 };
	int total = x;
	for (auto& value : values)
		add(total, value);
	return total;
}
