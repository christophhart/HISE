/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/library_elif_after_taken_branch"
END_TEST_DATA
*/

/** Setup: The first preprocessor branch includes the core library.
 *  Scenario: A true #elif tries to include an unknown library.
 *  Expected: The #elif is inactive because the first branch was taken.
 */
#if 1
#include <core>
#elif 1
#include <unknown>
#endif

core::peak peak;

int test(int input)
{
	return input;
}
