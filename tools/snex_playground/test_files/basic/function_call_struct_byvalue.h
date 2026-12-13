/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 12
  error: ""
  filename: "basic/function_call_struct_byvalue"
END_TEST_DATA
*/

struct X
{
	int value = 12;
};

X object;

void resetCopy(X copy)
{
	copy.value = 0;
}

int main(int input)
{
	resetCopy(object);
	return object.value;
}
