namespace templates
{
namespace paired_lines
{
#include "paired_lines.h"
}

namespace nested_forward
{
#include "nested_forward.h"
}

namespace nested_reverse
{
#include "nested_reverse.h"
}

void run(SystemTests& suite)
{
	// Changing the first specialization must not change 100 * (10 + x) + 91 + x.
	suite.check("templates/nested_forward", nested_forward::test, { 0, 3, -1 }, { 1091, 1394, 990 }, {});
	suite.check("templates/nested_reverse", nested_reverse::test, { 0, 3, -1 }, { 1091, 1394, 990 }, {});
	suite.check("templates/paired_lines", paired_lines::test, { 100, 1, 0 }, { 3753, 90, 53 }, { { "mir-o3" } });
}
}
