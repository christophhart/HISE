/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 78
  error: ""
  filename: "stress_tests/function_call_chain"
END_TEST_DATA
*/

/** Setup: Twelve functions defined in call order, from leaf to root.
 *  Scenario: Each function adds its distinct level value and calls the next function.
 *  Expected: The full call chain returns 1 + ... + 12 = 78.
 */
int level12(int x)
{
	return x + 12;
}

int level11(int x)
{
	return level12(x + 11);
}

int level10(int x)
{
	return level11(x + 10);
}

int level9(int x)
{
	return level10(x + 9);
}

int level8(int x)
{
	return level9(x + 8);
}

int level7(int x)
{
	return level8(x + 7);
}

int level6(int x)
{
	return level7(x + 6);
}

int level5(int x)
{
	return level6(x + 5);
}

int level4(int x)
{
	return level5(x + 4);
}

int level3(int x)
{
	return level4(x + 3);
}

int level2(int x)
{
	return level3(x + 2);
}

int level1(int x)
{
	return level2(x + 1);
}

int main(int input)
{
	return level1(input);
}
