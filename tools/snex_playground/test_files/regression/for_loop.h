/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 4
  output: 2
  error: ""
  filename: "regression/for_loop"
END_TEST_DATA
*/
int test(int input)
{
	int value = 0;

	for(int i = 0; i < input; i++)
	{
		if(i == 1)
			continue;

		if(i == 3)
			break;

		value++;
	}
	
	return value;
}
