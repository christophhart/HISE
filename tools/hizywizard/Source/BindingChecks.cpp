// Included by Main.cpp.
/** Setup: Shared method, overload and explicit documentation for one registration.
 *  Scenario: Merge scalar fields, exact member keys and ordered collections.
 *  Expected: Missing fields inherit, later writes win and only links and tags deduplicate.
 */
static Result runBinding()
{
	javadoc::Binding help;
	if (auto r = help.apply("/** Shared.\n * @param Gate: Input.\n * @details Inherited.\n"
	                        " * @output Gate: Signal.\n * @tags a, b\n * @see Other\n"
	                        " * @hint First.\n * @example `one()`\n */"); r.failed()) return r;
	if (auto r = help.apply("/** Exact.\n * @param Gate: Override.\n * @tags b, c\n * @see Other\n"
	                        " * @warning Second.\n * @example `two()`\n */"); r.failed()) return r;
	if (help.description != "Exact." || help.member("param", "Gate") != "Override.\n\nInherited."
	    || help.member("output", "Gate") != "Signal." || help.member("param", "gate").isNotEmpty()
	    || help.tags.joinIntoString(",") != "a,b,c" || help.links.size() != 1
	    || help.notes.size() != 2 || help.notes[0].body != "First." || help.notes[1].body != "Second."
	    || help.examples.size() != 2 || help.examples[0].code != "one()" || help.examples[1].code != "two()")
		return Result::fail("Incorrect merge order or member identity");
	if (help.apply("/** @bogus Incorrect. */").wasOk()) return Result::fail("Invalid annotation accepted");
	using Resource = javadoc::Resource;
	const auto key = Resource::signatureKey("A.f( const span<float, 2> & , unsigned int )");
	if (key != "A.f(const span<float,2>&,unsigned int)"
	    || key == Resource::signatureKey("A.f(const span<float,2>,unsigned int)")
	    || key == Resource::signatureKey("A.f(const span<float,2>&,unsignedint)"))
		return Result::fail("Overload key lost qualifiers or meaningful whitespace");
	return Result::ok();
}
