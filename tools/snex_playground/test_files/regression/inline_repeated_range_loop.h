/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 1
  output: 12
  compile_flags: Inlining LoopOptimisation
  error: ""
  filename: "regression/inline_repeated_range_loop"
END_TEST_DATA
*/
// Reproduce with --backend:JIT --O:Inlining,LoopOptimisation. Inlining alone passes.
struct Foo
{
	void processFrame(span<float, 2>& frame)
	{
		for (auto& s : frame)
			s *= 2.0f;
	}
};

Foo a;
Foo b;

int main(int x)
{
	span<float, 2> data = { 1.0f, 2.0f };
	a.processFrame(data);
	b.processFrame(data);
	return (int)(data[0] + data[1]);
}
