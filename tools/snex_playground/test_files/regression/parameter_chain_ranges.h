/*
BEGIN_TEST_DATA
  f: main
  ret: double
  args: double
  input: 0.75
  output: 1194.0
  error: ""
  filename: "regression/parameter_chain_ranges"
END_TEST_DATA
*/

#include <parameter>

DECLARE_PARAMETER_RANGE(Amount_0Range, -24.0, 24.0);
DECLARE_PARAMETER_RANGE(Amount_1Range, -24.0, 0.0);

struct Target
{
	double value = 0.0;
	template <int P> void setParameter(double v) { value = v; }
};

Target pre;
Target post;
using Amount_0 = parameter::from0To1<Target, 0, Amount_0Range>;
using Amount_1 = parameter::from0To1<Target, 0, Amount_1Range>;
using Amount = parameter::chain<ranges::Identity, Amount_0, Amount_1>;
Amount amount;

double main(double x)
{
	amount.connect<0>(pre);
	amount.connect<1>(post);
	amount.call(x);
	return pre.value * 100.0 + post.value;
}
