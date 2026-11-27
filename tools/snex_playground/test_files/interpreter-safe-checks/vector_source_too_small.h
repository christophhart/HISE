/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: ""
  runtime_error: "vector source too small or null"
  filename: "interpreter-safe-checks/vector_source_too_small"
END_TEST_DATA
*/

int main(int input)
{
	span<float, 4> target = { 1.0f };
	span<float, 2> source = { 2.0f };
	block dst;
	block src;
	dst.referTo(target, target.size());
	src.referTo(source, source.size());
	dst += src;
	return input;
}
