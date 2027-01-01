#pragma once

#include <chrono>
#include <optional>
#include <vector>
#include "../../../hi_tools/hi_neural/RTNeural/modules/json/json.hpp"

namespace snex::cli
{
/** Index a JUCE string without normalising CRLF or splitting UTF-16 surrogate pairs. */
class SourcePositions
{
public:
	explicit SourcePositions(const juce::String& source);
	int toIndex(int line, int utf16Column) const;
	std::pair<int, int> toPosition(int index) const;
	juce::Range<int> tokenRange(const hise::UriLocation& location) const;
	juce::Range<int> lineRange(int line) const { return lines.at(line); }
	nlohmann::json lspRange(juce::Range<int> range) const;

private:
	juce::String text;
	int length = 0;
	std::vector<juce::Range<int>> lines;
	std::vector<int> supplementary;
};

/** A new object per document version, reopen or saved project snapshot.
    Only the serialized analysis worker owns these snapshots and their reports. */
class LspDocument
{
public:
	using Clock = std::chrono::steady_clock;
	using Json = nlohmann::json;

	struct CompletionSession
	{
		bool snippets = false;
		bool markdown = false;
		mcl::TokenCollection::List builtins;
		debug::GraphCompletion graphCompletion;
		juce::String definitionPath, definitionOwner;
	};

	LspDocument(const std::string& uri, int version, const juce::String& text,
	            const jit::SourceLibraries::Provider::Ptr& libraries, const juce::String& libraryOwner);
	/** Completion and navigation use only this recoverable report, never the strict validator. */
	Diagnostics::Report::Ptr analyse();
	bool prepareDiagnostics();
	void flushDiagnostics();
	Json diagnostics(bool clear) const;
	Json complete(int line, int index, CompletionSession& session, bool colonTrigger);

	Json references(int index, bool includeDeclaration);
	Json navigate(int line, int index, CompletionSession& session, bool definition, bool markdown);
	Json symbols(bool hierarchical);

	const std::string uri;
	const int version;
	const Diagnostics::Source source;
	const SourcePositions positions;
	Clock::time_point due = Clock::now() + std::chrono::milliseconds(200);

private:
	Clock::time_point validateAt = due + std::chrono::milliseconds(300);
	Diagnostics::Report::Ptr report;
	std::optional<hise::UriError> validation;
	mcl::TokenCollection::Ptr completionTokens;
	mcl::TokenCollection::List matchesAt(int line, int index, CompletionSession& session,
	                                    mcl::CompletionContext& context, bool exact, bool colonTrigger);
	Json lspRange(juce::Range<int> range) const { return positions.lspRange(range); }
	bool isCurrentFile(const hise::UriLocation& location) const;
	Json libraryLocation(const hise::UriLocation& location, CompletionSession* session = nullptr,
	                     const juce::String& owner = {}) const;
};
}
