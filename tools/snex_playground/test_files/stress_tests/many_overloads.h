/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/many_overloads"
END_TEST_DATA
*/

/** Setup: Twelve overloads of the same name with distinct argument counts.
 *  Scenario: Resolve and call the first, sixth, and twelfth overload.
 *  Expected: The selected overloads return their argument counts.
 */
int countArgs(int a)
{
	return 1;
}

int countArgs(int a, int b)
{
	return 2;
}

int countArgs(int a, int b, int c)
{
	return 3;
}

int countArgs(int a, int b, int c, int d)
{
	return 4;
}

int countArgs(int a, int b, int c, int d, int e)
{
	return 5;
}

int countArgs(int a, int b, int c, int d, int e, int f)
{
	return 6;
}

int countArgs(int a, int b, int c, int d, int e, int f, int g)
{
	return 7;
}

int countArgs(int a, int b, int c, int d, int e, int f, int g, int h)
{
	return 8;
}

int countArgs(int a, int b, int c, int d, int e, int f, int g, int h, int i)
{
	return 9;
}

int countArgs(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j)
{
	return 10;
}

int countArgs(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j, int k)
{
	return 11;
}

int countArgs(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j, int k, int l)
{
	return 12;
}

int main(int input)
{
	return countArgs(1) != 1 || countArgs(1, 2, 3, 4, 5, 6) != 6 ||
		countArgs(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12) != 12;
}
