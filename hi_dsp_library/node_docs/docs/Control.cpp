namespace scriptnode::docs
{
Result describeControl(metadata::Node& node)
{
	return Builder(node, "control.xfader")
		.summary("Distributes fade coefficients across multiple outputs based on a single crossfade position "
		         "and a selectable fade curve.")
		.parameter("Value", "Crossfade position.")
		.property("NumParameters", "Number of output slots.")
		.property("Mode", "Fade curve")
		.warning("Harmonics mode can produce values above 1.0 for higher output indices.")
		.related({ "control.blend", "control.branch_cable" })
		.finish();
}
}
