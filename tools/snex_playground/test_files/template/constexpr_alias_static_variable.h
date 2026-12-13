/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 2
  error: ""
  filename: "template/constexpr_alias_static_variable"
END_TEST_DATA
*/

template <int N> struct C
{
    static constexpr int NumTables = 2;
};

using InstanceType = C<12>;

int main(int input)
{
    return InstanceType::NumTables;
}
