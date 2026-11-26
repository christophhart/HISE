/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 132
  error: ""
  filename: "regression/nested_constructor_padding"
END_TEST_DATA
*/
/** Setup: A constructed child follows an int and requires eight-byte alignment.
 *  Scenario: The parent runs its generated constructor for the child.
 *  Expected: The child is constructed at its padded member offset.
 */
struct Child
{
	double value = 1.0;
	Child() { value = 3.0; }
};

struct Holder
{
	int before = 1;
	Child child;
	int after = 2;
};

int test(int input)
{
	Holder holder;
	return holder.before * 100 + (int)holder.child.value * 10 + holder.after;
}
