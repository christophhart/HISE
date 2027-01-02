/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 90
  error: ""
  filename: "template/compiletime_bounds"
END_TEST_DATA
*/

template <int N> struct Store
{
	span<int, 7> data = { 0 };

	int run()
	{
		if constexpr (N < data.size())
			data[N] = 90;
		return data[6];
	}
};

int main(int input)
{
	Store<6> last;
	Store<7> end;
	Store<8> past;
	return last.run() + end.run() + past.run();
}
