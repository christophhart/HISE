#pragma once
#include "JavadocResource.h"

namespace hise::javadoc
{
/** Prose only. Apply layers from least to most specific; never create a structural field. */
struct Binding
{
	String description, details, returns;
	bool internal = false;
	StringArray tags, links;
	Array<Documentation::Member> members;
	Array<Documentation::Admonition> notes;
	Array<Documentation::Example> examples;

	static String paragraphs(const String& first, const String& second)
	{
		if (first.isEmpty()) return second;
		return second.isEmpty() ? first : first + "\n\n" + second;
	}

	/** Legacy metadata has one code slot. Preserve every snippet in authoring order. */
	String exampleCode() const
	{
		StringArray snippets;
		for (const auto& snippet : examples) snippets.add(snippet.code);
		return snippets.joinIntoString("\n\n");
	}

	String member(const String& kind, const String& id) const
	{
		for (const auto& m : members)
			if (m.kind == kind && m.id == id) return paragraphs(m.description, m.details);
		return {};
	}

	void setMember(const String& kind, const String& id, const String& text, const String& extra = {})
	{
		if (text.isEmpty() && extra.isEmpty()) return;
		for (auto& m : members)
		{
			if (m.kind != kind || m.id != id) continue;
			if (text.isNotEmpty()) m.description = text;
			if (extra.isNotEmpty()) m.details = extra;
			return;
		}
		members.add({ kind, id, text, extra });
	}

	void merge(const Binding& next)
	{
		if (next.description.isNotEmpty()) description = next.description;
		if (next.details.isNotEmpty()) details = next.details;
		if (next.returns.isNotEmpty()) returns = next.returns;
		internal |= next.internal;
		for (const auto& m : next.members) setMember(m.kind, m.id, m.description, m.details);
		for (auto tag : next.tags) tags.addIfNotAlreadyThere(tag);
		for (auto link : next.links) links.addIfNotAlreadyThere(link);
		notes.addArray(next.notes);
		examples.addArray(next.examples);
	}

	void apply(const Documentation* doc)
	{
		if (!doc) return;
		Binding next;
		next.description = doc->getDescription();
		next.details = doc->getDetails();
		next.returns = doc->getReturns();
		next.internal = doc->isInternal();
		next.members = doc->getMembers();
		next.notes = doc->getAdmonitions();
		next.examples = doc->getExamples();
		next.tags = doc->getTags();
		next.links = doc->getSeeAlso();
		merge(next);
	}

	Result apply(const String& comment)
	{
		auto report = JavadocParser::parse(comment.trim());
		if (!report.findings.isEmpty()) return Result::fail(report.findings[0].warning.errorMessage);
		ValueTree tree;
		if (auto r = createSchema().writeValueTree(tree, report.data); r.failed()) return r;
		Documentation doc(tree);
		apply(&doc);
		return Result::ok();
	}
};
}
