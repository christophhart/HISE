using Mono = container::chain<parameter::empty, wrap::fix<1, math::tanh<1>>, math::tanh<1>>;
wrap::event<wrap::fix_block<8, Mono>> mono;

int test(ProcessData<1>& data, PrepareSpecs& ps)
{
	mono.prepare(ps);
	mono.getObject().get<0>().setParameter<0>(1.0);
	mono.getObject().get<1>().setParameter<0>(1.0);
	mono.process(data);
	return ps.blockSize;
}
