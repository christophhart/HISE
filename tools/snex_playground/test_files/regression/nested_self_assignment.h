/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 1
  output: 7
  error: ""
  filename: "regression/nested_self_assignment"
END_TEST_DATA
*/
// Enable BinaryOpOptimisation. The left operand is a product, not just state.
int state = 3;

int main(int x)
{
	state = state * 2 + x;
	return state;
}
