/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 1
  error: ""
  filename: "template/constexpr_member_constant_expression"
END_TEST_DATA
*/

template <int N> struct C
{
    static constexpr int value()
    {
        return N > 1;
    }
};

int main(int input)
{
    static const int value = C<12>::value();
    return value;
}
