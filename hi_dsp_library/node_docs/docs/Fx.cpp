namespace scriptnode::docs
{
Result describeFx(metadata::Node& node)
{
	return Builder(node, "fx.reverb").finish();
}
}
