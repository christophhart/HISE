#pragma once

namespace hise
{
namespace javadoc
{
struct Keys
{
	static constexpr auto root = "Documentation";
	static constexpr auto description = "description";
	static constexpr auto details = "details";
	static constexpr auto members = "members";
	static constexpr auto member = "Member";
	static constexpr auto kind = "kind";
	static constexpr auto id = "id";
	static constexpr auto returns = "returns";
	static constexpr auto apiVisibility = "apiVisibility";
	static constexpr auto admonitions = "admonitions";
	static constexpr auto admonition = "Admonition";
	static constexpr auto title = "title";
	static constexpr auto body = "body";
	static constexpr auto examples = "examples";
	static constexpr auto example = "Example";
	static constexpr auto language = "language";
	static constexpr auto code = "code";
	static constexpr auto see = "see";
	static constexpr auto tags = "tags";
};

/** A fresh schema per caller. Project the parser's data, not its source locations. */
ValidatedJSON createSchema();

/** Read-only view of a validated Documentation tree. Member IDs are exact, not display aliases. */
class Documentation
{
public:
	struct Member { String kind, id, description, details; };
	struct Admonition { String kind, title, body; };
	struct Example { String code, language; };

	explicit Documentation(const ValueTree& projected) : tree(projected) { jassert(tree.hasType(Keys::root)); }
	String getDescription() const { return tree[Keys::description].toString(); }
	String getDetails() const { return tree[Keys::details].toString(); }
	String getReturns() const { return tree[Keys::returns].toString(); }
	bool isInternal() const { return tree[Keys::apiVisibility].toString() == "internal"; }
	StringArray getTags() const;
	StringArray getSeeAlso() const;
	Array<Member> getMembers() const;
	bool findMember(const String& kind, const String& id, Member& result) const;
	Array<Admonition> getAdmonitions() const;
	Array<Example> getExamples() const;

private:
	ValueTree tree;
};
}

/** Parses one comment without binding names, validating the schema or applying consumer policy. */
struct JavadocParser
{
	/** Half-open original source range. */
	struct Span { UriLocation start, end; };
	struct Annotation
	{
		String tag, name;
		Span tagSpan, nameSpan;
	};
	struct Finding { UriError warning; Span span; };
	struct Report
	{
		var data;
		Array<Annotation> annotations;
		Array<Finding> findings;
	};

	/** Map a zero-based JUCE character boundary in the unstripped comment to original source.
	    Without a mapper, positions are relative to the comment, with one-based lines and columns.
	*/
	using LocationMap = std::function<UriLocation(int)>;
	static Report parse(const String& comment, const LocationMap& original = {});
};
}
