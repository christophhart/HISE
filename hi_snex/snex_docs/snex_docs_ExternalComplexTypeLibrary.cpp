namespace snex::docs::PolyData
{
inline auto prepare()
{
	return Method("prepare")
		.withDescription("Connects the array to the host voice index.")
		.withArgument("PrepareSpecs", "specs", "Node preparation settings.");
}

inline auto size()
{
	return Method("size")
		.withDescription("Counts voices in the current iteration context.")
		.withReturnType("int", "One during single-voice processing, otherwise the voice count.");
}

inline auto get()
{
	return Method("get")
		.withDescription("Accesses the current voice.")
		.withReturnType("ElementType&", "Reference to its stored data.");
}

inline auto getVoiceIndexForData()
{
	return Method("getVoiceIndexForData")
		.withDescription("Locates an element in the voice array.")
		.withReturnType("int", "Zero-based voice index.")
		.withArgument("const ElementType&", "data", "Reference to a stored voice element.");
}

inline auto create()
{
	return Class("PolyData")
		.withDescription("Use `PolyData` for state that changes independently per voice, such as gain. "
			"Call `prepare()` with the node's `PrepareSpecs` before using `get()` to access the active voice.")
		.withTypeTemplateParameter("ElementType", "The type stored independently for each voice.")
		.withIntTemplateParameter("NumVoices", "Forward the node's `NV` template parameter.")
		.withExample(R"cpp(
template <int NV> struct myClass
{
	PolyData<float, NV> gainValues;
};
)cpp")
		.withMethod(prepare())
		.withMethod(size())
		.withMethod(get())
		.withMethod(getVoiceIndexForData());
}
} // namespace snex::docs::PolyData

namespace snex::docs::ModValue
{
inline auto getChangedValue()
{
	return Method("getChangedValue")
		.withDescription("Reads the pending modulation value and clears the change flag.")
		.withReturnType("int", "1 if a change was pending, otherwise 0.")
		.withArgument("double&", "value", "Receives the stored value. Unchanged if no change was pending.")
		.withExample(R"cpp(
ModValue mod;

int handleModulation(double& value)
{
	return mod.getChangedValue(value);
}
)cpp");
}

inline auto getModValue()
{
	return Method("getModValue")
		.withDescription("Reads the modulation value without clearing the change flag.")
		.withReturnType("double", "The current modulation value.");
}

inline auto setModValue()
{
	return Method("setModValue")
		.withDescription("Sets the change flag even if the value stays the same.")
		.withArgument("double", "newValue", "The modulation value to store.");
}

inline auto setModValueIfChanged()
{
	return Method("setModValueIfChanged")
		.withDescription("Updates the value and sets the change flag only if the stored float would change.")
		.withArgument("double", "newValue", "The modulation value to compare and store.");
}

inline auto create()
{
	return Class("ModValue")
		.withDescription("Stores a modulation value between processing and `handleModulation()`. "
			"Use `setModValueIfChanged()` to avoid sending the same value twice, then consume the update "
			"with `getChangedValue()` in the callback.")
		.withMember("int", "changed", "Set when an update is pending. `getChangedValue()` clears this flag.")
		.withMember("float", "modValue", "Stored value. Use `setModValue()` to also set the change flag.")
		.withMethod(getChangedValue())
		.withMethod(getModValue())
		.withMethod(setModValue())
		.withMethod(setModValueIfChanged());
}
} // namespace snex::docs::ModValue
