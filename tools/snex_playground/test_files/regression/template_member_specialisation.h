/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 1
  output: 3753
  error: ""
  filename: "regression/template_member_specialisation"
END_TEST_DATA
*/
template <int N> struct Line
{
	span<float, N> data = { 0.0f };

	int size()
	{
		return data.size();
	}
};

Line<37> a;
Line<53> b;

int main(int x)
{
	return a.size() * 100 + b.size();
}
