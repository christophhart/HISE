#if USE_BACKEND || HISE_USE_CUSTOM_CHANNEL_LAYOUTS
namespace hise
{
using namespace juce;

String ChannelConfiguration::Layout::channelName(int index) const
{
	using Set = AudioChannelSet;
	if (!isPositiveAndBelow(index, speakers.size()))
		return {};

	if (speakers.getAmbisonicOrder() >= 0)
		return "ACN" + String(index);

	const auto type = speakers.getTypeOfChannel(index);
	switch (type)
	{
		case Set::LFE:               return "LFE";
		case Set::leftSurroundSide:
		case Set::leftSurround:      return "Ls";
		case Set::rightSurroundSide:
		case Set::rightSurround:     return "Rs";
		case Set::leftSurroundRear:  return "Lrs";
		case Set::rightSurroundRear: return "Rrs";
		case Set::wideLeft:          return "Lw";
		case Set::wideRight:         return "Rw";
		case Set::topFrontLeft:      return "Ltf";
		case Set::topFrontRight:     return "Rtf";
		case Set::topSideLeft:       return "Ltm";
		case Set::topSideRight:      return "Rtm";
		case Set::topRearLeft:       return "Ltr";
		case Set::topRearRight:      return "Rtr";
		default: return Set::getAbbreviatedChannelTypeName(type);
	}
}

var ChannelConfiguration::Layout::toObject() const
{
	Array<var> channels;
	for (int i = 0; i < speakers.size(); ++i)
		channels.add(channelName(i));

	auto* object = new DynamicObject();
	object->setProperty("Layout", name);
	object->setProperty("Channels", var(channels));
	return var(object);
}

String ChannelConfiguration::Pair::description() const
{
	return input.speakers.isDisabled() || input.name == output.name ? output.name : input.name + "->" + output.name;
}

Result ChannelConfiguration::parse(const String& text, bool isEffect, int capacity, Array<Pair>& pairs)
{
	using Set = AudioChannelSet;
	static const Layout catalogue[] = {
		{ "1.0", Set::mono() }, { "2.0", Set::stereo() },
		{ "3.0", Set::createLCR() }, { "LCRS", Set::createLCRS() }, { "4.0", Set::quadraphonic() },
		{ "5.0", Set::create5point0() }, { "5.1", Set::create5point1() },
		{ "6.0", Set::create6point0() }, { "6.1", Set::create6point1() },
		{ "7.0", Set::create7point0() }, { "7.1", Set::create7point1() },
		{ "7.0SDDS", Set::create7point0SDDS() }, { "7.1SDDS", Set::create7point1SDDS() },
		{ "5.0.2", Set::create5point0point2() }, { "5.1.2", Set::create5point1point2() },
		{ "5.0.4", Set::create5point0point4() }, { "5.1.4", Set::create5point1point4() },
		{ "7.0.2", Set::create7point0point2() }, { "7.1.2", Set::create7point1point2() },
		{ "7.0.4", Set::create7point0point4() }, { "7.1.4", Set::create7point1point4() },
		{ "7.0.6", Set::create7point0point6() }, { "7.1.6", Set::create7point1point6() },
		{ "9.0.4", Set::create9point0point4() }, { "9.1.4", Set::create9point1point4() },
		{ "9.0.6", Set::create9point0point6() }, { "9.1.6", Set::create9point1point6() },
		{ "ACN1", Set::ambisonic(1) }, { "ACN2", Set::ambisonic(2) }, { "ACN3", Set::ambisonic(3) }
	};

	auto find = [](String name) -> Layout
	{
		name = name.trim();
		if (name.equalsIgnoreCase("Stereo")) name = "2.0";
		if (name.equalsIgnoreCase("Mono")) name = "1.0";
		for (const auto& layout : catalogue)
			if (name.equalsIgnoreCase(layout.name))
				return layout;
		return {};
	};

	pairs.clear();
	Array<Pair> parsed;
	StringArray names;
	for (auto token : StringArray::fromTokens(text, ",", ""))
	{
		token = token.trim();
		const bool asymmetric = token.contains("->");
		if (asymmetric && !isEffect)
			return Result::fail("Only FX plugins can specify input->output pairs: " + token);

		Pair pair;
		pair.output = find(asymmetric ? token.fromFirstOccurrenceOf("->", false, false) : token);
		if (isEffect)
			pair.input = asymmetric ? find(token.upToFirstOccurrenceOf("->", false, false)) : pair.output;

		if (pair.output.speakers.isDisabled() || (isEffect && pair.input.speakers.isDisabled()))
			return Result::fail("Unknown channel configuration: " + token);

		const auto width = jmax(pair.input.speakers.size(), pair.output.speakers.size());
		if (width > capacity)
			return Result::fail(token + " requires at least " + String(width) + " master channels.");

		if (names.contains(pair.description()))
			return Result::fail("Duplicate channel configuration: " + token);
		names.add(pair.description());
		parsed.add(pair);
	}

	if (parsed.isEmpty())
		return Result::fail("Set SupportedChannelLayouts in Project Settings.");

	pairs.swapWith(parsed);
	return Result::ok();
}

int ChannelConfiguration::findPair(const Array<Pair>& pairs, const AudioChannelSet* input,
                                   const AudioChannelSet& output)
{
	for (int i = 0; i < pairs.size(); ++i)
	{
		const auto& pair = pairs.getReference(i);
		if (output == pair.output.speakers &&
			(input != nullptr ? *input == pair.input.speakers : pair.input.speakers.isDisabled()))
			return i;
	}
	return -1;
}

#if USE_BACKEND
Result ChannelConfiguration::getProjectLayouts(MainController* mc, Array<Pair>& pairs)
{
	auto& settings = dynamic_cast<GlobalSettingManager*>(mc)->getSettingsObject();
	const auto text = settings.getSetting(HiseSettings::Project::SupportedChannelLayouts).toString();
	const auto fx = settings.getSetting(HiseSettings::Project::ProjectType).toString() == "FX plugin";
	return parse(text, fx, NUM_MAX_CHANNELS, pairs);
}
#else
const Array<ChannelConfiguration::Pair>& ChannelConfiguration::getPluginLayouts()
{
	static const auto pairs = []()
	{
		Array<Pair> result;
		const auto status = parse(getExportedLayouts(), FRONTEND_IS_PLUGIN, HISE_NUM_PLUGIN_CHANNELS, result);
		jassert(status.wasOk());
		ignoreUnused(status);
		return result;
	}();
	return pairs;
}
#endif

ChannelConfiguration::Pair ChannelConfiguration::current(MainController* mc, int index) const
{
#if USE_BACKEND
	Array<Pair> pairs;
	getProjectLayouts(mc, pairs);
#else
	ignoreUnused(mc);
	const auto& pairs = getPluginLayouts();
#endif
	if (index < 0)
		index = selected.load();
	return pairs[isPositiveAndBelow(index, pairs.size()) ? index : 0];
}

void ChannelConfiguration::flushDeferred(MainController* mc)
{
	if (deferred.exchange(false))
		dispatch(mc);
}

void ChannelConfiguration::select(MainController* mc, int index)
{
	if (selected.exchange(index) == index)
		return;

	if (!watching.load())
	{
		delivered.store(index);
		return;
	}

	using Thread = MainController::KillStateHandler::TargetThread;
	if (mc->isInitialised())
	{
		// The audio thread cannot queue jobs, and the sample loader executes them inline.
		const auto thread = mc->getKillStateHandler().getCurrentThread();
		if (thread == Thread::AudioThread || thread == Thread::SampleLoadingThread)
		{
			deferred.store(true);
			return;
		}
	}
	dispatch(mc);
}

void ChannelConfiguration::dispatch(MainController* mc)
{
	if (!changes.hasListeners())
	{
		delivered.store(selected.load());
		return;
	}

	// The scripting queue needs a JavascriptProcessor, not the master synth chain.
	auto* script = JavascriptMidiProcessor::getFirstInterfaceScriptProcessor(mc);
	Processor* target = script;
	if (target == nullptr)
	{
		Processor::Iterator<JavascriptProcessor> it(mc->getMainSynthChain());
		target = dynamic_cast<Processor*>(it.getNextProcessor());
	}
	if (target == nullptr)
	{
		delivered.store(selected.load());
		return;
	}

	auto notify = [](Processor* p)
	{
		auto& state = p->getMainController()->channelConfiguration;
		const int index = state.selected.load();
		if (index != state.delivered.load())
		{
			state.changes.sendMessage(sendNotificationSync, index);
			state.delivered.store(index);
		}
		return SafeFunctionCall::OK;
	};
	mc->getKillStateHandler().killVoicesAndCall(target, notify,
		MainController::KillStateHandler::TargetThread::ScriptingThread);
}
}
#endif
