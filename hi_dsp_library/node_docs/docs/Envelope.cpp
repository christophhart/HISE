namespace scriptnode::docs
{
Result describeEnvelope(metadata::Node& node)
{
	return Builder(node, "envelope.ahdsr")
		.related({ "envelope.voice_manager" })
		.finish();
}
}
