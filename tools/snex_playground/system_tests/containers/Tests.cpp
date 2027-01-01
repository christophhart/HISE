namespace containers
{
using Types::dyn;

namespace nested_span
{
#include "nested_span.h"
}

namespace rebind_view
{
#include "rebind_view.h"
}

namespace wrapped_pair
{
#include "wrapped_pair.h"
}

void run(SystemTests& suite)
{
	suite.check("containers/nested_span", nested_span::test, { 0, 1, -2 }, { 205, 309, -3 }, {});
	suite.check("containers/rebind_view", rebind_view::test, { 0, 2, -1 }, { 23, 41, 14 }, {});
	suite.check("containers/wrapped_pair", wrapped_pair::test, { -1, 0, 3, 4, 13 }, { 37, 14, 17, 24, 25 }, {});
}
}
