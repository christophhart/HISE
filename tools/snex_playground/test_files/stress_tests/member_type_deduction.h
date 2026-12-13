/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/member_type_deduction"
END_TEST_DATA
*/

/** Setup: A class template with a member template that takes a fixed-size float span.
 *  Scenario: Deduce three distinct channel counts on the same instance.
 *  Expected: Each invocation uses the span's size and the enclosing class value.
 */
template <int Base>
struct TypedCalls
{
	template <int Channels> int measure(span<float, Channels>& frame)
	{
		return Base + Channels + (int)frame[0];
	}
};

TypedCalls<2> calls;
span<float, 1> mono = { 4.0f };
span<float, 2> stereo = { 5.0f, 0.0f };
span<float, 4> quad = { 6.0f };

int main(int input)
{
	return calls.measure(mono) != 7 || calls.measure(stereo) != 9 || calls.measure(quad) != 12;
}
