/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 2
  error: ""
  filename: "template/constexpr_qualified_variable"
END_TEST_DATA
*/

template <int N> struct C
{
    static const int NumTables = 2;
};

int main(int input)
{
    return C<12>::NumTables;
}
