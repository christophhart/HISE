#pragma once

#if USE_BACKEND || HISE_USE_CUSTOM_CHANNEL_LAYOUTS
namespace hise
{
using namespace juce;

/** A project declares exact main bus pairs, not independent input and output lists. */
struct ChannelConfiguration final
{
	struct Layout
	{
		String name = "Disabled";
		AudioChannelSet speakers;

		String channelName(int index) const;
		var toObject() const;
	};

	struct Pair
	{
		Layout input, output;
		String description() const;
		Array<var> arguments() const { return { input.toObject(), output.toObject() }; }
	};

	static Result parse(const String& text, bool isEffect, int capacity, Array<Pair>& pairs);
	static int findPair(const Array<Pair>& pairs, const AudioChannelSet* input, const AudioChannelSet& output);
#if USE_BACKEND
	static Result getProjectLayouts(MainController* mc, Array<Pair>& pairs);
	int getPreviewIndex() const noexcept { return selected.load(); }
#else
	static const char* getExportedLayouts(); // Generated alongside createPluginFilter().
	static const Array<Pair>& getPluginLayouts();
#endif

	Pair current(MainController* mc, int index = -1) const;
	void select(MainController* mc, int index);
	bool isPending() const noexcept { return selected.load() != delivered.load(); }
	void watch() noexcept { watching.store(true); }
	void flushDeferred(MainController* mc);
	LambdaBroadcaster<int> changes;

private:
	void dispatch(MainController* mc);
	std::atomic<bool> watching { false };
	std::atomic<int> selected { 0 }, delivered { 0 };
	std::atomic<bool> deferred { false };
};
}
#endif
