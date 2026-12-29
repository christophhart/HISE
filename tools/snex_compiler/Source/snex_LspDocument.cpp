#include "snex_LspDocument.h"

namespace snex::cli
{
SourcePositions::SourcePositions(const juce::String& source) : text(source)
{
	auto p = text.getCharPointer();
	int lineStart = 0;
	while (!p.isEmpty())
	{
		const auto c = p.getAndAdvance();
		if (c > 0xffff)
			supplementary.push_back(length);
		++length;
		if (c == '\r' || c == '\n')
		{
			lines.emplace_back(lineStart, length - 1);
			if (c == '\r' && *p == '\n')
			{
				++p;
				++length;
			}
			lineStart = length;
		}
	}
	lines.emplace_back(lineStart, length);
}

int SourcePositions::toIndex(int line, int utf16Column) const
{
	if (line < 0 || line >= static_cast<int>(lines.size()) || utf16Column < 0)
		return -1;
	const int start = lines[line].getStart();
	const int end = lines[line].getEnd();
	auto column = utf16Column;
	for (auto it = std::lower_bound(supplementary.begin(), supplementary.end(), start);
	     it != supplementary.end() && *it < end && *it - start < column; ++it)
	{
		if (--column == *it - start)
			return -1;
	}
	return column <= end - start ? start + column : -1;
}

std::pair<int, int> SourcePositions::toPosition(int index) const
{
	if (index < 0 || index > length)
		return { -1, -1 };
	const auto row = std::upper_bound(lines.begin(), lines.end(), index,
		[](int offset, juce::Range<int> range) { return offset < range.getStart(); }) - 1;
	index = juce::jmin(index, row->getEnd());
	const auto first = std::lower_bound(supplementary.begin(), supplementary.end(), row->getStart());
	const auto last = std::lower_bound(first, supplementary.end(), index);
	const auto column = index - row->getStart() + static_cast<int>(last - first);
	return { static_cast<int>(row - lines.begin()), column };
}

juce::Range<int> SourcePositions::tokenRange(const hise::UriLocation& location) const
{
	int index = location.charIndex;
	if (index < 0 || index > length)
	{
		if (location.line < 1 || location.line > static_cast<int>(lines.size()))
			return {};
		const int line = location.line - 1;
		const int column = location.col > 0 ? location.col - 1 : 0;
		index = lines[line].getStart() + juce::jmin(column, lines[line].getLength());
	}

	auto p = text.getCharPointer() + index;
	if (p.isEmpty() || *p == '\r' || *p == '\n')
		return { index, index };
	auto isWord = [](juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit(c) || c == '_'; };
	if (!isWord(*p))
		return { index, index + 1 };
	int start = index, end = index;
	auto q = p;
	while (start > 0 && isWord(*(q - 1)))
	{
		--q;
		--start;
	}
	while (isWord(*p))
	{
		++p;
		++end;
	}
	return { start, end };
}

static Diagnostics::Source makeDocumentSource(const std::string& uri, const std::string& text, int channels)
{
	hise::UriLocation base;
	base.processorId = "snex_compiler";
	base.uri = juce::String::fromUTF8(uri.data(), static_cast<int>(uri.size()));
	return { juce::String::fromUTF8(text.data(), static_cast<int>(text.size())), base, channels };
}

LspDocument::LspDocument(const std::string& uri_, int version_, const std::string& text, int channels) :
	uri(uri_), version(version_), source(makeDocumentSource(uri, text, channels)), positions(source.code)
{}

Diagnostics::Report::Ptr LspDocument::analyse()
{
	if (report == nullptr)
	{
		report = Diagnostics::createReport(source);
		if (report->rootScope != nullptr)
		{
			// Use only the CLI's embedded signatures. Never evaluate fixture JS to discover extra callables.
			ExportedMetadataProvider metadata(source.numChannels);
			if (metadata.getLastCompileResult().wasOk())
				Diagnostics::checkRealtimeSafety(report, metadata.callables);
		}
	}
	return report;
}

void LspDocument::flushDiagnostics()
{
	if (due != Clock::time_point::max())
		due = validateAt = Clock::now();
}

bool LspDocument::prepareDiagnostics()
{
	analyse();
	if (report->rootScope == nullptr || source.code.trim().isEmpty())
		return true;

	// The strict frontend stops at the first error. Don't duplicate a more useful parser diagnostic.
	for (const auto& issue : report->errors)
		if (issue.errorType == hise::UriError::Error)
			return true;

	// Leave the previous diagnostics visible until we have the combined result for this version.
	if (Clock::now() < validateAt)
	{
		due = validateAt;
		return false;
	}

	if (!validation.has_value())
	{
		ExportedMetadataProvider metadata(source.numChannels);
		validation = jit::Compiler::validateSyntax(source.code, source.baseLocation, source.numChannels,
		                                          metadata.callables);
	}
	return true;
}

LspDocument::Json LspDocument::lspRange(juce::Range<int> range) const
{
	auto position = [this](int index)
	{
		const auto [line, column] = positions.toPosition(index);
		return Json { { "line", line }, { "character", column } };
	};

	return { { "start", position(range.getStart()) }, { "end", position(range.getEnd()) } };
}

LspDocument::Json LspDocument::diagnostics(bool clear) const
{
	Json items = Json::array();
	if (!clear && report != nullptr)
	{
		auto issues = report->errors;
		issues.addArray(report->documentationWarnings);
		if (validation.has_value() && validation->failed())
			issues.add(*validation);
		juce::StringArray seen;
		for (const auto& issue : issues)
		{
			int severity;
			switch (issue.errorType)
			{
			case hise::UriError::Error:   severity = 1; break;
			case hise::UriError::Warning: severity = 2; break;
			case hise::UriError::Info:    severity = 3; break;
			case hise::UriError::Hint:    severity = 4; break;
			default: continue;
			}
			const auto range = issue.highlightLength > 0
				? juce::Range<int>::withStartAndLength(issue.charIndex, issue.highlightLength)
				: positions.tokenRange(issue);
			Json item = { { "range", lspRange(range) }, { "severity", severity }, { "source", "snex" },
			              { "message", issue.errorMessage.toStdString() } };
			juce::String key;
			key << issue.charIndex << ":" << severity << ":" << issue.errorMessage;
			for (auto it = issue.callstack.rbegin(); it != issue.callstack.rend(); ++it)
			{
				key << ":" << it->second.charIndex;
				Json location = { { "uri", uri }, { "range", lspRange(positions.tokenRange(it->second)) } };
				item["relatedInformation"].push_back({ { "location", location }, { "message", it->first.toStdString() } });
			}
			if (seen.addIfNotAlreadyThere(key)) items.push_back(std::move(item));
		}
	}
	return { { "jsonrpc", "2.0" }, { "method", "textDocument/publishDiagnostics" },
	         { "params", { { "uri", uri }, { "version", version }, { "diagnostics", std::move(items) } } } };
}
}
