namespace scriptnode::docs
{
Result describeFx(metadata::Node& node)
{
	// Width stays undocumented until FXNodes.cpp::setWidth (currently writes damping) is reviewed.
	return Builder(node, "fx.reverb")
		.summary("Applies the JUCE reverb without mixing in the dry signal.")
		.parameter("Damping", "High-frequency absorption in the reverb tail.")
		.parameter("Size", "Room size controlling the length of the reverb tail.")
		.callback("handleHiseEvent", "This reverb ignores incoming events.")
		.callback("process", "Applies reverb in place without mixing in the dry signal.")
		.callback("processFrame", "Applies reverb to one frame without mixing in the dry signal.")
		.finish();
}
}
