/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 4
  output: 4
  error: ""
  filename: "regression/inlined_reference_assignment"
END_TEST_DATA
*/
// The inlined getter must return a writable reference.
struct Box
{
	int value = 0;
	int& get() { return value; }
};

Box box;

int test(int input)
{
	box.get() = input;
	return box.value;
}
