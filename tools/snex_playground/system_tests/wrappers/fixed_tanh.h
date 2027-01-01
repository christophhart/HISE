wrap::fix_block<8, math::tanh<1>> node;

int test(ProcessData<2>& data, PrepareSpecs& ps)
{
	node.prepare(ps);
	node.getObject().setValue(1.0);
	node.process(data);
	return ps.blockSize;
}
