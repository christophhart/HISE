namespace scriptnode::docs
{
Result describeEnvelope(metadata::Node& node)
{
	return Builder(node, "envelope.ahdsr")
		.summary("Multiplies the audio signal by an attack, hold, decay, sustain and release envelope.")
		.parameter("Gate", "Opens or releases the envelope. Note events can also drive this input.")
		.output("CV", "Envelope level sent after processing a block or frame.")
		.output("Gate", "Reports envelope activity, including the release tail. Connect to `@life.KillVoice`.")
		.callback("prepare", "Updates envelope timing for the sample rate.")
		.callback("reset", "Returns the envelope to idle. In mono mode also clears both outputs.")
		.warning("Place the envelope in the audio graph, not in an offline control chain.")
		.related({ "envelope.voice_manager" })
		.finish();
}
}
