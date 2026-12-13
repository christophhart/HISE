/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 1
  error: ""
  filename: "basic/constexpr_class_method"
END_TEST_DATA
*/

struct C
{
    static constexpr int value()
    {
        return 1;
    }
};

int main(int input)
{
    return C::value();
}
