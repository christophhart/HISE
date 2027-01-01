namespace iteration
{
namespace repeated_frame
{
#include "repeated_frame.h"
}

namespace nested_widths
{
#include "nested_widths.h"
}

void run(SystemTests& suite)
{
	// Columns gain (3, 5, 7) * x. The final rows contribute 4 + 5.
	suite.check("iteration/nested_widths", nested_widths::test, { 0, 1, -1 }, { 132, 489, -225 },
	            { {}, false, true });
	suite.check("iteration/repeated_frame", repeated_frame::test, { 1, 0, -3 }, { 12, 8, -4 },
	            { { "mir-inline-loop" }, false, true });
}
}
