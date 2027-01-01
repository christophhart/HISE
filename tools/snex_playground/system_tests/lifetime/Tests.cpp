namespace lifetime
{
namespace value_copy
{
#include "value_copy.h"
}

namespace local_construction
{
#include "local_construction.h"
}

namespace sibling_instances
{
#include "sibling_instances.h"
}

void run(SystemTests& suite)
{
	suite.check("lifetime/value_copy", value_copy::test, { 0, 4, -2 }, { 235, 239, 233 }, {});
	suite.check("lifetime/local_construction", local_construction::test, { 0, 1, -2 }, { 18, 21, 12 }, {});
	suite.check("lifetime/sibling_instances", sibling_instances::test, { 2, -1, 3, -2 }, { 301, 300, 600, 598 },
	            { {}, true });
	sibling_instances::first = sibling_instances::Accumulator();
	sibling_instances::second = sibling_instances::Accumulator();
}
}
