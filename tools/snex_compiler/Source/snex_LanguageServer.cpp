#include "snex_LanguageServer.h"

namespace snex::cli
{
bool LanguageServer::validId(const Json& id)
{
	return id.is_string() || id.is_number_integer();
}

bool LanguageServer::isNotification(const Json& body, const char* method)
{
	return body.contains("jsonrpc") && body.at("jsonrpc") == "2.0" && !body.contains("id")
		&& body.contains("method") && body.at("method") == method;
}

LanguageServer::Json LanguageServer::error(const Json& id, int code, const char* message)
{
	return { { "jsonrpc", "2.0" }, { "id", id }, { "error", { { "code", code }, { "message", message } } } };
}

LanguageServer::Json LanguageServer::result(const Json& id, Json value)
{
	return { { "jsonrpc", "2.0" }, { "id", id }, { "result", std::move(value) } };
}

LanguageServer::Json LanguageServer::dispatch(const Json& body)
{
	if (body.is_discarded())
		return error(nullptr, -32700, "Parse error");

	if (!body.contains("jsonrpc") || body.at("jsonrpc") != "2.0")
		return error(nullptr, -32600, "Invalid Request");

	// Never answer a response, even if its request is no longer outstanding.
	if (!body.contains("method") && body.contains("id") && (body.contains("result") || body.contains("error")))
		return nullptr;
	if (!body.contains("method") || !body.at("method").is_string())
		return error(nullptr, -32600, "Invalid Request");

	const auto& method = body.at("method");
	if (!body.contains("id"))
		return state == State::running ? documentNotification(body) : Json(nullptr);

	const auto& id = body.at("id");
	if (!validId(id))
		return error(nullptr, -32600, "Invalid Request");
	if (state == State::initial && method != "initialize")
		return error(id, -32002, "Server not initialized");
	if (state == State::shutdown)
		return error(id, -32600, "Server has shut down");

	if (method == "initialize")
	{
		if (state != State::initial)
			return error(id, -32600, "Already initialized");
		if (!body.contains("params") || !body.at("params").is_object())
			return error(id, -32602, "Invalid initialize parameters");
		state = State::running;
		Json sync = { { "openClose", true }, { "change", 1 }, { "save", { { "includeText", false } } } };
		Json capabilities = { { "positionEncoding", "utf-16" }, { "textDocumentSync", std::move(sync) } };
		return result(id, { { "capabilities", std::move(capabilities) },
		                    { "serverInfo", { { "name", "snex_compiler" } } } });
	}

	if (method == "shutdown")
	{
		documents.clear();
		state = State::shutdown;
		return result(id, nullptr);
	}

	return error(id, -32601, "Method not found");
}

LanguageServer::Json LanguageServer::documentNotification(const Json& body)
{
	if (!body.contains("params") || !body.at("params").contains("textDocument"))
		return nullptr;
	const auto& params = body.at("params");
	const auto& document = params.at("textDocument");
	const auto& method = body.at("method");
	if (!document.contains("uri") || !document.at("uri").is_string())
		return nullptr;
	const auto& uri = document.at("uri").get_ref<const std::string&>();
	if (uri.empty() || uri.find('\0') != std::string::npos)
		return nullptr;
	const auto found = documents.find(uri);
	if (found == documents.end() && method != "textDocument/didOpen")
		return nullptr;

	if (method == "textDocument/didClose")
	{
		auto clear = found->second->diagnostics(true);
		documents.erase(found);
		return clear;
	}
	if (method == "textDocument/didSave")
	{
		// Full sync: the open snapshot wins over disk. Flush a pending analysis, not a cached report.
		if (found->second->due != LspDocument::Clock::time_point::max())
			found->second->due = LspDocument::Clock::now();
		return nullptr;
	}
	if (method != "textDocument/didOpen" && method != "textDocument/didChange")
		return nullptr;
	if (!document.contains("version") || !document.at("version").is_number_integer())
		return nullptr;
	const auto& number = document.at("version");
	if (number < INT32_MIN || number > INT32_MAX)
		return nullptr;
	const auto version = number.get<int>();
	const Json* content = &document;
	if (method == "textDocument/didChange")
	{
		if (version <= found->second->version || !params.contains("contentChanges"))
			return nullptr;
		const auto& changes = params.at("contentChanges");
		if (!changes.is_array() || changes.empty())
			return nullptr;
		for (const auto& change : changes)
			if (change.contains("range") || !change.contains("text") || !change.at("text").is_string())
				return nullptr;
		content = &changes.back();
	}
	if (!content->contains("text") || !content->at("text").is_string())
		return nullptr;
	const auto& text = content->at("text").get_ref<const std::string&>();
	if (text.find('\0') == std::string::npos)
		documents[uri] = std::make_unique<LspDocument>(uri, version, text);
	return nullptr;
}

LspDocument* LanguageServer::nextAnalysis() const
{
	LspDocument* next = nullptr;
	for (const auto& entry : documents)
	{
		auto* doc = entry.second.get();
		if (doc->due != LspDocument::Clock::time_point::max() && (next == nullptr || doc->due < next->due))
			next = doc;
	}
	return next;
}

bool LanguageServer::send(const Json& response)
{
	if (response.is_null() || transport.write(response.dump()))
		return true;
	const std::lock_guard<std::mutex> guard(queueLock);
	writeFailed = true;
	changed.notify_one();
	return false;
}

void LanguageServer::cancel(const Json& params)
{
	if (!params.contains("id") || !validId(params.at("id")))
		return;

	const std::lock_guard<std::mutex> lock(queueLock);
	for (auto& item : pending)
	{
		const auto& body = item.body;
		if (body.contains("id") && body.at("id") == params.at("id") && body.contains("method")
			&& body.at("method") != "initialize" && body.at("method") != "shutdown")
		{
			item.cancelled = true;
			return;
		}
	}
}

void LanguageServer::processMessages()
{
	for (;;)
	{
		std::unique_lock<std::mutex> lock(queueLock);
		if (pending.empty())
		{
			if (finished)
				return;
			auto* doc = nextAnalysis();
			if (doc == nullptr)
			{
				changed.wait(lock);
				continue;
			}
			if (doc->due > LspDocument::Clock::now())
			{
				changed.wait_until(lock, doc->due);
				continue;
			}

			lock.unlock();
			doc->analyse();
			auto publication = doc->diagnostics(false);
			lock.lock();
			// Commit only after draining all frames received during analysis. A change or close
			// replaces the snapshot; unrelated messages leave its report cached for publication.
			if (finished || !pending.empty())
				continue;
			doc->due = LspDocument::Clock::time_point::max();
			lock.unlock();
			if (!send(publication))
				return;
			continue;
		}

		// The reader only appends to the deque. Leave the active request visible to cancellation.
		const auto& item = pending.front();
		const bool skip = item.cancelled;
		lock.unlock();
		auto response = skip ? Json(nullptr) : dispatch(item.body);
		lock.lock();
		if (item.cancelled)
			response = error(item.body.at("id"), -32800, "Request cancelled");
		queuedBytes -= item.bytes;
		pending.pop_front();
		lock.unlock();
		changed.notify_one();

		if (!send(response))
			return;
	}
}

int LanguageServer::run()
{
	if (!transport.isOpen())
		return 1;

	std::thread worker(&LanguageServer::processMessages, this);
	std::string payload;
	bool receivedExit = false;
	for (;;)
	{
		const auto status = transport.read(payload);
		if (status != ProtocolTransport::ReadResult::message)
		{
			if (status == ProtocolTransport::ReadResult::invalid)
				std::fputs("Invalid or truncated protocol frame\n", stderr);
			break;
		}

		auto body = Json::parse(payload, nullptr, false);
		if (isNotification(body, "exit"))
		{
			receivedExit = true;
			break;
		}
		if (isNotification(body, "$/cancelRequest"))
		{
			if (body.contains("params"))
				cancel(body.at("params"));
			continue;
		}

		std::unique_lock<std::mutex> lock(queueLock);
		changed.wait(lock, [this] { return writeFailed || (pending.size() < 128 && queuedBytes < 16 * 1024 * 1024); });
		if (writeFailed)
			break;
		queuedBytes += payload.size();
		pending.push_back({ std::move(body), payload.size() });
		lock.unlock();
		changed.notify_one();
	}

	{
		const std::lock_guard<std::mutex> lock(queueLock);
		finished = true;
	}
	changed.notify_one();
	worker.join();
	return receivedExit && state == State::shutdown && !writeFailed ? 0 : 1;
}
}
