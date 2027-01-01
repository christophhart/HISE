wrap::frame<2, core::peak> frames;
wrap::event<core::peak> events;
wrap::fix_block<8, core::peak> blocks;

int test(ProcessData<2>& data, PrepareSpecs& ps)
{
	frames.prepare(ps);
	events.prepare(ps);
	blocks.prepare(ps);
	frames.process(data);
	events.process(data);
	blocks.process(data);
	double a = 0.0;
	double b = 0.0;
	double c = 0.0;
	frames.getObject().handleModulation(a);
	events.getObject().handleModulation(b);
	blocks.getObject().handleModulation(c);
	return (int)(a * 32.0) * 10000 + (int)(b * 32.0) * 100 + (int)(c * 32.0);
}
