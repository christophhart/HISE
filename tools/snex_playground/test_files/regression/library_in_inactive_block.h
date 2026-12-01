/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/library_in_inactive_block"
END_TEST_DATA
*/

/** Setup: The core library is not included.
 *  Scenario: Refer to a core node only inside an inactive preprocessor block.
 *  Expected: The inactive reference does not require the library.
 */
#if 0
core::peak peak;
#endif

int test(int input)
{
	return input;
}
