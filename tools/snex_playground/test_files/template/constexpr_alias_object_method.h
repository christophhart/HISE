/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 1
  error: ""
  filename: "template/constexpr_alias_object_method"
END_TEST_DATA
*/

template <int N> struct C
{
    static constexpr int value()
    {
        return N > 1;
    }
};

using InstanceType = C<12>;

InstanceType obj;

int main(int input)
{
    return obj.value();
}
