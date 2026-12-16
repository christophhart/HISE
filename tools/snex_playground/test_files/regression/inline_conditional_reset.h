/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 1
  output: 7
  error: ""
  filename: "regression/inline_conditional_reset"
END_TEST_DATA
*/

// With --O:Inlining the implicit return from reset must not skip the following work.
struct Child
{
	int value = 42;
	void reset() { value = 0; }
};

Child child;

void render(int restart)
{
	if (restart)
		child.reset();

	child.value += 7;
}

int test(int input)
{
	render(input);
	return child.value;
}
