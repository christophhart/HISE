/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 2
  output: 30
  error: ""
  filename: "regression/wrapped_member_cursor"
END_TEST_DATA
*/
template <int N> struct Ring
{
	span<int, N> data = { 10, 20, 30 };
	int position = 0;

	int read()
	{
		index::wrapped<N, false> cursor(position);
		return data[cursor];
	}
};

Ring<3> ring;

int main(int x)
{
	ring.position = x;
	return ring.read();
}
