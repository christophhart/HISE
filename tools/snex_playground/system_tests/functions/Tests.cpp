namespace functions
{
namespace reference_dispatch
{
#include "reference_dispatch.h"
}

namespace alias_loop
{
#include "alias_loop.h"
}

namespace conditional_alias
{
#include "conditional_alias.h"
}

namespace floating_refs
{
#include "floating_refs.h"
}

void run(SystemTests& suite)
{
	suite.check("functions/conditional_alias", conditional_alias::test, { 0, 1, 4, -1 }, { 100, -104, 102, -108 }, {});
	suite.check("functions/floating_refs", floating_refs::test, { 0.0f, 1.0f, -2.0f }, { 4.5f, 8.5f, -3.5f }, {});
	// Each element becomes 2 * (value + 1) + 1 before accumulation: 5, 7, 9.
	suite.check("functions/alias_loop", alias_loop::test, { 0, 2, -3 }, { 217, 237, 187 },
	            { { "mir-o0" }, false, true });
	suite.check("functions/reference_dispatch", reference_dispatch::test, { 1, -5, 0 }, { 12, -6, 9 }, {});
}
}
