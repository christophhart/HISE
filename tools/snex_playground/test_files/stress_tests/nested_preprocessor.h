/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 42
  error: ""
  filename: "stress_tests/nested_preprocessor"
END_TEST_DATA
*/

/** Setup: Twelve nested preprocessor conditions with an inactive inner branch.
 *  Scenario: Expand the nested conditions and compile only the active expression.
 *  Expected: The compiled function returns 42.
 */
#if 1
#if 1
#if 1
#if 1
#if 1
#if 1
#if 1
#if 1
#if 1
#if 1
#if 1
#if 1
#if 0
int main(int input)
{
	return missingName;
}
#else
int main(int input)
{
	return 42;
}
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
