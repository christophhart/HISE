namespace hise
{
namespace mcp
{
using namespace juce;

Context::Context(const WaitableEvent& stop, int timeout, std::function<bool()> cancelled) :
	shutdown(stop), deadline(Clock::now() + std::chrono::milliseconds(timeout)), isCancelled(std::move(cancelled))
{}

bool Context::shouldStop() const
{
	return shutdown.wait(0) || Clock::now() >= deadline || (isCancelled && isCancelled());
}

bool Context::wait(int milliseconds) const
{
	const auto end = Clock::now() + std::chrono::milliseconds(milliseconds);
	while (!shouldStop())
	{
		const auto remaining = std::min(end, deadline) - Clock::now();
		if (remaining <= Clock::duration::zero())
			return shouldStop();

		auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(remaining).count();
		shutdown.wait(jlimit(1, 20, (int)ms));
	}
	return true;
}

Server::Server(int timeoutMs, Resources documents) :
	timeout(jmax(1, timeoutMs)), resources(std::move(documents)) {}
void Server::shutdown() { stopping.signal(); }

static var rpcObject(std::initializer_list<std::pair<Identifier, var>> fields)
{
	var result(new DynamicObject());
	for (const auto& field : fields)
		result.getDynamicObject()->setProperty(field.first, field.second);
	return result;
}

Server::Reply Server::handleRequest(const String& json, CheckEnvelope check, std::function<bool()> cancelled,
                                    CallControl* control)
{
	if (control != nullptr)
		control->dispatched = false;
	Context context(stopping, timeout, std::move(cancelled));
	var request, id;
	bool modern = false;
	auto error = [&](int code, const String& message, var data = {}) -> Reply
	{
		auto details = rpcObject({ { "code", code }, { "message", message } });
		if (!data.isVoid())
			details.getDynamicObject()->setProperty("data", data);
		return { rpcObject({ { "jsonrpc", "2.0" }, { "id", id }, { "error", details } }), modern };
	};

	if (parseWireJson(json, request).failed())
		return error(-32700, "Parse error");

	if (!request.isObject() || !request["jsonrpc"].isString() || request["jsonrpc"].toString() != "2.0"
	    || !request["method"].isString() || request.hasProperty("result") || request.hasProperty("error"))
		return error(-32600, "Invalid request");

	const bool notification = !request.hasProperty("id");
	const auto method = request["method"].toString();
	if (!notification)
	{
		const auto& value = request["id"];
		if (!(value.isString() || value.isInt() || value.isInt64()))
			return error(-32600, "Invalid request id");
		id = value;
	}
	else if (!method.startsWith("notifications/"))
		return error(-32600, "Missing request id");

	const auto& params = request["params"];
	if (request.hasProperty("params") && !params.isObject())
		return error(-32602, "Expected params object");

	const auto& meta = params["_meta"];
	const auto& revision = meta["io.modelcontextprotocol/protocolVersion"];
	modern = meta.hasProperty("io.modelcontextprotocol/protocolVersion");
	if (check && !check(request, modern))
		return error(-32020, "Header mismatch");

	const String latest = "2026-07-28";
	const var supported(Array<var>{ latest });
	if (modern && (!revision.isString() || revision.toString() != latest))
		return error(-32022, "Unsupported protocol version",
		             rpcObject({ { "requested", revision }, { "supported", supported } }));

	if (modern && !meta["io.modelcontextprotocol/clientCapabilities"].isObject())
		return error(-32602, "Missing client capabilities");

	// Never cancel by bare request ID across stateless callers. The transport supplies a per-call token.
	if (notification)
		return { {}, modern };

	if (context.shouldStop())
		return error(-32603, "Server stopping or deadline exceeded");

	const auto info = rpcObject({ { "name", "HISE" }, { "version", "1.0" } });
	auto capabilities = rpcObject({ { "tools", rpcObject({}) } });
	if (!resources.empty())
		capabilities.getDynamicObject()->setProperty("resources", rpcObject({}));
	var result;
	if (modern && method == "server/discover")
		result = rpcObject({ { "supportedVersions", supported }, { "capabilities", capabilities } });
	else if (!modern && method == "initialize")
	{
		if (!params["protocolVersion"].isString() || !params["capabilities"].isObject()
		    || !params["clientInfo"]["name"].isString() || !params["clientInfo"]["version"].isString())
			return error(-32602, "Invalid initialization parameters");

		const auto version = params["protocolVersion"].toString() == "2025-06-18" ? "2025-06-18" : "2025-11-25";
		result = rpcObject({ { "protocolVersion", version }, { "capabilities", capabilities }, { "serverInfo", info } });
	}
	else if (!modern && method == "ping")
		result = rpcObject({});
	else if (!resources.empty() && method == "resources/list")
	{
		Array<var> entries;
		for (const auto& doc : resources)
			entries.add(rpcObject({ { "uri", doc.uri }, { "name", doc.name },
			                        { "description", doc.description }, { "mimeType", doc.mimeType } }));
		result = rpcObject({ { "resources", entries } });
	}
	else if (!resources.empty() && method == "resources/templates/list")
		result = rpcObject({ { "resourceTemplates", Array<var>() } });
	else if (!resources.empty() && method == "resources/read")
	{
		const auto uri = params["uri"].toString();
		if (!params["uri"].isString() || uri.isEmpty())
			return error(-32602, "Expected a resource URI");
		for (const auto& doc : resources)
		{
			if (doc.uri != uri)
				continue;
			auto item = rpcObject({ { "uri", uri }, { "mimeType", doc.mimeType }, { "text", doc.text } });
			result = rpcObject({ { "contents", Array<var> { item } } });
			break;
		}
		if (result.isVoid())
			return error(-32002, "Resource not found", rpcObject({ { "uri", uri } }));
	}
	else if (method == "tools/list")
	{
		auto items = tools.list();
		if (directory != nullptr)
			items.getArray()->addArray(*directory->list().getArray());
		result = rpcObject({ { "tools", items } });
	}
	else if (method == "tools/call")
	{
		const auto name = params["name"].toString();
		auto& registry = directory != nullptr && directory->contains(name) ? *directory : tools;
		if (!params["name"].isString() || !registry.contains(name))
			return error(-32602, "Unknown tool: " + name);
		const var arguments = params.hasProperty("arguments") ? params["arguments"] : rpcObject({});
		if (capture && &registry == &tools)
			capture(context, arguments);
		result = registry.call(name, arguments, context, control);
	}
	else
		return error(-32601, "Method not found");

	if (modern)
	{
		if (method == "tools/list" || method == "server/discover" || method.startsWith("resources/"))
		{
			result.getDynamicObject()->setProperty("cacheScope", "private");
			result.getDynamicObject()->setProperty("ttlMs", 0);
		}
		result.getDynamicObject()->setProperty("resultType", "complete");
		result.getDynamicObject()->setProperty("_meta", rpcObject({ { "io.modelcontextprotocol/serverInfo", info } }));
	}
	return { rpcObject({ { "jsonrpc", "2.0" }, { "id", id }, { "result", result } }), modern };
}
}
}
