/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/library_scope_defined_include"
END_TEST_DATA
*/

/** Setup: The compiler scope defines NUM_POLYPHONIC_VOICES as a nonzero value.
 *  Scenario: Include the core library only when that scope definition is enabled.
 *  Expected: Library selection and compilation take the same active branch.
 */
#if NUM_POLYPHONIC_VOICES
#include <core>
#endif

core::peak peak;

int test(int input)
{
	return input;
}
