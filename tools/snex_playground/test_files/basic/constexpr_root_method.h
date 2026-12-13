/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 5
  error: ""
  filename: "basic/constexpr_root_method"
END_TEST_DATA
*/

static constexpr int getFive()
{
    return 5;
}

int main(int input)
{
    static const int value = getFive();
    return value;
}
