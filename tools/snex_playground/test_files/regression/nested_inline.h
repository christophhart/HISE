/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 4
  output: 4
  error: ""
  filename: "regression/nested_inline"
END_TEST_DATA
*/

struct Box
{
    int value = 0;
    void set(int v) { value = v; }
    void relay(int v) { set(v); }
};
Box box;
int test(int input)
{
    box.relay(input);
    return box.value;
}
