template <int NV> using Stage = container::chain<parameter::empty,
	wrap::frame<2, math::tanh<NV>>, wrap::event<math::tanh<NV>>, wrap::fix_block<8, math::tanh<NV>>>;

Stage<1> stage;

int test(ProcessData<2>& data, PrepareSpecs& ps)
{
	stage.prepare(ps);
	stage.get<0>().setParameter<0>(1.0);
	stage.get<1>().setParameter<0>(1.0);
	stage.get<2>().setParameter<0>(1.0);
	stage.process(data);
	return ps.blockSize;
}
