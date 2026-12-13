/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 2
  error: ""
  filename: "template/constexpr_static_methods"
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
    C<12> obj;
    return obj.value() + C<12>::value();
}
