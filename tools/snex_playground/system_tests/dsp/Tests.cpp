namespace dsp
{
namespace impulse_tail
{
#include "impulse_tail.h"
}

namespace paired_history
{
#include "paired_history.h"
}

namespace stereo_ring
{
#include "stereo_ring.h"
}

namespace parameter_step
{
#include "parameter_step.h"
}

void run(SystemTests& suite)
{
	// Encode both taps as x[n-2] - 4*x[n-3], including overlapping returns.
	suite.check("dsp/stereo_ring", stereo_ring::test, { 1.0f, 2.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f },
	            { 0.0f, 0.0f, 1.0f, -2.0f, -8.0f, -1.0f, 4.0f }, { { "interpreter" } });
	stereo_ring::left = stereo_ring::Ring<2>();
	stereo_ring::right = stereo_ring::Ring<3>();

	// Hold the input at one across the coefficient change, then bypass the smoothing.
	suite.check("dsp/parameter_step", parameter_step::test, { 1.0f, 1.0f, 1.0f, 0.0f, -1.0f, 0.0f },
	            { 0.5f, 0.75f, 0.8125f, 0.609375f, -1.0f, 0.0f }, {});
	parameter_step::filter = parameter_step::OnePole();
	parameter_step::sampleNumber = 0;

	// H + 2H^2, H = z^-1 + 0.5 z^-2. Superpose a negative impulse at sample 3.
	suite.check("dsp/paired_history", paired_history::test, { 1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f },
	            { 0.0f, 1.0f, 2.5f, 2.0f, -0.5f, -2.5f, -2.0f }, {});
	paired_history::left = paired_history::Channel();
	paired_history::right = paired_history::Channel();
	// Unit impulse: y[n] = 2^(-n-1). End with nonzero state to expose leakage.
	suite.check("dsp/impulse_tail", impulse_tail::test, { 1.0f, 0.0f, 0.0f, 0.0f },
	            { 0.5f, 0.25f, 0.125f, 0.0625f }, {}, 1.0e-6);
	impulse_tail::filter = impulse_tail::Filter();
}
}
