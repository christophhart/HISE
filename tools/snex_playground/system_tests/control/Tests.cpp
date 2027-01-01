namespace control
{
namespace early_return
{
#include "early_return.h"
}

namespace short_circuit
{
#include "short_circuit.h"
}

namespace nested_exits
{
#include "nested_exits.h"
}

namespace branch_state
{
#include "branch_state.h"
}

void run(SystemTests& suite)
{
	suite.check("control/early_return", early_return::test, { 0, 1, 4, 8, 9 }, { 22, 24, 77, 89, -11 },
	            { {}, false, true });
	suite.check("control/short_circuit", short_circuit::test, { -1, 0, 1 }, { 4, 5, 8 }, {});
	// Row 1 contributes 12, 13, 14 and row 3 contributes 31, 32, 34.
	suite.check("control/nested_exits", nested_exits::test, { 0, 1, 2, 4 }, { 0, 31, 75, 136 },
	            { {}, false, true });
	suite.check("control/branch_state", branch_state::test, { 1, 0, 2, -1, 0, 3 }, { 7, 7, 16, -1, 3, 9 },
	            { { "mir-o3" }, true });
	branch_state::state = 3;
}
}
