/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 14
  error: ""
  filename: "span/uniform_nested"
END_TEST_DATA
*/

struct Inner
{
	float value = 1.5f;
};

struct Outer
{
	Inner inner;
	int number = 7;
};

span<Outer, 104> data = { {{1.5f}, 7} };

int main(int input)
{
	return data[0].number + data[103].number;
}
