namespace scriptnode::docs
{
Result describeControl(metadata::Node& node)
{
	return Builder(node, "control.xfader")
		.related({ "control.blend", "control.branch_cable" })
		.finish();
}
}
