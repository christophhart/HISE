/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 1
  output: 11
  error: ""
  filename: "regression/missing_return_destructor"
END_TEST_DATA
*/
int destructorCount = 0;

struct ScopedValue
{
	ScopedValue()
	{
		destructorCount += 1;
	}

	~ScopedValue()
	{
		destructorCount += 10;
	}
};

void execute(int input)
{
	ScopedValue value;

	if (input == 0)
		return;
	else if (input == 1)
	{
		if (input == 2)
			return;
	}
}

int test(int input)
{
	execute(input);
	return destructorCount;
}
