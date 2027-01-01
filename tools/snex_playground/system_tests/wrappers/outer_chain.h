using Pair = container::chain<parameter::empty, wrap::fix<2, core::peak>, math::tanh<1>>;
wrap::event<Pair> byEvent;
wrap::fix_block<8, Pair> bySize;

int test(ProcessData<2>& data, PrepareSpecs& ps)
{
	byEvent.prepare(ps);
	bySize.prepare(ps);
	byEvent.getObject().get<1>().setParameter<0>(1.0);
	bySize.getObject().get<1>().setParameter<0>(1.0);
	byEvent.process(data);
	bySize.process(data);
	double peak = 0.0;
	byEvent.getObject().get<0>().handleModulation(peak);
	double fixedPeak = 0.0;
	bySize.getObject().get<0>().handleModulation(fixedPeak);
	// For 1..8 units tanh(x / 32) * 32 rounds back to x.
	return (int)(peak * 32.0) * 100 + (int)(fixedPeak * 32.0 + 0.5);
}
