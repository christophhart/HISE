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
		const auto& params = body.at("params");
		const Json::json_pointer itemPath("/capabilities/textDocument/completion/completionItem");
		if (params.contains(itemPath))
		{
			const auto& item = params.at(itemPath);
			completionSession.snippets = item.contains("snippetSupport") && item.at("snippetSupport") == true;
			if (item.contains("documentationFormat") && item.at("documentationFormat").is_array())
			{
				for (const auto& format : item.at("documentationFormat"))
				{
					if (format == "markdown" || format == "plaintext")
					{
						completionSession.markdown = format == "markdown";
						break;
					}
				}
			}
		}
		const Json::json_pointer hover("/capabilities/textDocument/hover/contentFormat");
		if (params.contains(hover) && params.at(hover).is_array())
		{
			for (const auto& format : params.at(hover))
			{
				if (format == "plaintext") break;
				if (format == "markdown")
				{
					markdownHover = true;
					break;
				}
			}
		}
		const Json::json_pointer hierarchy("/capabilities/textDocument/documentSymbol/hierarchicalDocumentSymbolSupport");
		hierarchicalSymbols = params.contains(hierarchy) && params.at(hierarchy) == true;
		state = State::running;
		Json sync = { { "openClose", true }, { "change", 1 }, { "save", { { "includeText", false } } } };
		Json capabilities = { { "positionEncoding", "utf-16" }, { "textDocumentSync", std::move(sync) } };
		capabilities["hoverProvider"] = true;
		capabilities["definitionProvider"] = true;
		capabilities["referencesProvider"] = true;
		capabilities["documentSymbolProvider"] = true;
		capabilities["completionProvider"] = { { "triggerCharacters", { ".", ":", "$", ">", "@", "<" } } };
		return result(id, { { "capabilities", std::move(capabilities) },
		                    { "serverInfo", { { "name", "snex_compiler" } } } });
	}

	if (method == "shutdown")
	{
		documents.clear();
		state = State::shutdown;
		return result(id, nullptr);
	}

	if (method == "textDocument/completion" || method == "textDocument/hover"
		|| method == "textDocument/definition" || method == "textDocument/documentSymbol"
		|| method == "textDocument/references")
	{
		if (!body.contains("params"))
			return error(id, -32602, "Missing document parameters");
		return documentRequest(id, method, body.at("params"));
	}

	return error(id, -32601, "Method not found");
}

LanguageServer::Json LanguageServer::documentRequest(const Json& id, const Json& method, const Json& params)
{
	const Json::json_pointer uri("/textDocument/uri");
	const Json::json_pointer line("/position/line"), column("/position/character");
	auto validCoordinate = [&](const Json::json_pointer& key)
	{
		return params.contains(key) && params.at(key).is_number_integer()
			&& params.at(key) >= 0 && params.at(key) <= INT32_MAX;
	};
	const bool outline = method == "textDocument/documentSymbol";
	if (!params.contains(uri) || !params.at(uri).is_string()
		|| (!outline && (!validCoordinate(line) || !validCoordinate(column))))
		return error(id, -32602, "Invalid document or position");

	auto found = documents.find(params.at(uri).get_ref<const std::string&>());
	if (found == documents.end())
		return result(id, nullptr);
	auto& doc = *found->second;
	if (outline)
		return result(id, doc.symbols(hierarchicalSymbols));
	const auto row = params.at(line).get<int>();
	const auto index = doc.positions.toIndex(row, params.at(column).get<int>());
	if (index < 0)
		return error(id, -32602, "Invalid UTF-16 position");

	if (method == "textDocument/references")
	{
		const Json::json_pointer include("/context/includeDeclaration");
		return result(id, doc.references(index, params.contains(include) && params.at(include) == true));
	}
	if (method != "textDocument/completion")
		return result(id, doc.navigate(row, index, completionSession, method == "textDocument/definition", markdownHover));

	const Json::json_pointer trigger("/context/triggerCharacter");
	const bool colon = params.contains(trigger) && params.at(trigger) == ":";
	return result(id, doc.complete(row, index, completionSession, colon));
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
		found->second->flushDiagnostics();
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
			if (!doc->prepareDiagnostics())
				continue;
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
