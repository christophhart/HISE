struct Trace
{
	SNEX_NODE(Trace);
	int count = 0;
	int last = 0;

	void prepare(PrepareSpecs ps)
	{
		count = 0;
		last = ps.blockSize;
	}

	void handleHiseEvent(HiseEvent& e)
	{
		count += 1;
		last = e.getTimeStamp();
	}

	void process(ProcessData<2>& data)
	{
		int code = count * 1000 + last * 32 + data.getNumSamples();
		for (auto& ch : data)
		{
			for (auto& s : data.toChannelData(ch))
				s += (float)code;
		}
	}
};

wrap::fix_block<8, wrap::event<Trace>> fixedOuter;
wrap::event<wrap::fix_block<8, Trace>> eventOuter;

int test(ProcessData<2>& data, PrepareSpecs& ps)
{
	fixedOuter.prepare(ps);
	eventOuter.prepare(ps);
	fixedOuter.process(data);
	eventOuter.process(data);
	return ps.blockSize;
}
