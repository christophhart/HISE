/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "ramp/sdouble_milliseconds"
END_TEST_DATA
*/

/** Setup: An sdouble ramp at 1000 Hz with a four-millisecond fade.
 *  Scenario: Advance the ramp sample by sample, then reset a new target.
 *  Expected: Four steps reach the target, and reset jumps to the new target.
 */
int main(int input)
{
	sdouble ramp;
	ramp.prepare(1000.0, 4.0);
	ramp.set(1.0);

	if (!ramp.isActive() || ramp.get() != 0.0)
		return 1;

	if (ramp.advance() != 0.0 || ramp.get() != 0.25)
		return 2;

	if (ramp.advance() != 0.25 || ramp.advance() != 0.5 || ramp.advance() != 0.75)
		return 3;

	if (ramp.isActive() || ramp.get() != 1.0 || ramp.advance() != 1.0)
		return 4;

	ramp.set(0.0);
	ramp.reset();

	return ramp.isActive() || ramp.get() != 0.0;
}
