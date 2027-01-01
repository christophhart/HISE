#pragma once

#include "snex_ProtocolTransport.h"
#include "snex_LspDocument.h"
#include <map>
#include <condition_variable>
#include <deque>
#include <thread>

namespace snex::cli
{
/** The input thread handles framing and cancellation. Only the worker mutates LSP session state. */
class LanguageServer
{
public:
	int run();

private:
	using Json = nlohmann::json;
	enum class State { initial, running, shutdown };
	struct Message
	{
		Json body;
		size_t bytes;
		bool cancelled = false;
	};

	static bool validId(const Json& id);
	static bool isNotification(const Json& body, const char* method);
	static Json error(const Json& id, int code, const char* message);
	static Json result(const Json& id, Json value);
	Json dispatch(const Json& body);
	Json documentNotification(const Json& body);
	Json documentRequest(const Json& id, const Json& method, const Json& params);
	bool hierarchicalSymbols = false;
	bool markdownHover = false;
	LspDocument* nextAnalysis() const;
	bool send(const Json& response);
	void cancel(const Json& params);
	void processMessages();

	ProtocolTransport transport;
	State state = State::initial;
	LspDocument::CompletionSession completionSession;
	bool inProject(const std::string& uri) const;
	void refreshLibraries();
	juce::File projectRoot;
	jit::SourceLibraries::Provider::Ptr libraries;
	std::map<std::string, std::unique_ptr<LspDocument>> documents;
	std::mutex queueLock;
	std::condition_variable changed;
	std::deque<Message> pending;
	size_t queuedBytes = 0;
	bool finished = false;
	bool writeFailed = false;
};
}
