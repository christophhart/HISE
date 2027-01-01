namespace storage
{
namespace qualified_roots
{
#include "qualified_roots.h"
}

namespace constructor_order
{
#include "constructor_order.h"
}

void run(SystemTests& suite)
{
	suite.check("storage/constructor_order", constructor_order::test, { 0, 1, -2 }, { 2456, 2457, 2454 },
	            { {}, true });
	suite.check("storage/qualified_roots", qualified_roots::test, { 1, 2, -1 }, { 833, 1053, 943 },
	            { { "interpreter", "shared" }, true });
	qualified_roots::Outer::Inner::total = 2;
	qualified_roots::Outer::Inner::counter = qualified_roots::Counter();
}
}
