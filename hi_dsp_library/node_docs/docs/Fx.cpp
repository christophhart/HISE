namespace scriptnode::docs
{
// Width stays undocumented until FXNodes.cpp::setWidth (currently writes damping) is reviewed.
/** @node fx.reverb
 *  Applies the JUCE reverb without mixing in the dry signal.
 *  @param Damping: High-frequency absorption in the reverb tail.
 *  @param Size: Room size controlling the length of the reverb tail.
 *  @callback handleHiseEvent: This reverb ignores incoming events.
 *  @callback process: Applies reverb in place without mixing in the dry signal.
 *  @callback processFrame: Applies reverb to one frame without mixing in the dry signal.
 */
Result describeFx(metadata::Node& node)
{
	return Builder(node, "fx.reverb").finish();
}
}
