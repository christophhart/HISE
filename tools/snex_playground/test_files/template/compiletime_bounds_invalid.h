/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: "Line 20(8): constant index out of bounds"
  filename: "template/compiletime_bounds_invalid"
END_TEST_DATA
*/

template <int N> struct Store
{
	span<int, 7> data = { 0 };

	int run()
	{
		if constexpr (N > data.size())
			data[N] = 90;
		return data[6];
	}
};

int main(int input)
{
	Store<8> past;
	return past.run();
}
