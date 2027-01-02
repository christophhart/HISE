#include <thread>
#include "WireText.h"

namespace hise
{
namespace mcp
{
using namespace juce;

struct HttpTransport::Impl
{
	using Request = httplib::Request;
	using Response = httplib::Response;
	using Route = httplib::Server::HandlerResponse;

	explicit Impl(Server& owner) : endpoint(owner)
	{
		http.new_task_queue = [] { return new httplib::ThreadPool(6, 6); };
		http.set_payload_max_length(256 * 1024);
		http.set_keep_alive_max_count(1);
		http.set_read_timeout(2);
		http.set_write_timeout(2);
		http.set_pre_routing_handler([this](const Request& req, Response& res)
		{
			if (req.get_header_value_count("Host") != 1 || req.get_header_value("Host") != host
			    || (req.has_header("Origin") && (req.get_header_value_count("Origin") != 1
			        || req.get_header_value("Origin") != "http://" + host)))
				res.status = 403;
			else if (!discovery.empty() && req.path == "/hise/instance" && req.method == "GET")
			{
				res.set_header("Cache-Control", "no-store");
				res.set_content(discovery, "application/json");
			}
			else if (req.path != "/mcp")
				res.status = 404;
			else if (req.method != "POST")
			{
				res.set_header("Allow", "POST");
				res.status = 405;
			}
			else if (req.get_header_value_count("Content-Type") != 1
			         || !String(req.get_header_value("Content-Type")).upToFirstOccurrenceOf(";", false, false)
			                    .trim().equalsIgnoreCase("application/json"))
				res.status = 415;
			else
				return Route::Unhandled;
			return Route::Handled;
		});
		http.Post("/mcp", [this](const Request& req, Response& res) { post(req, res); });
	}

	static bool matchesHeaders(const Request& req, const var& message, bool modern)
	{
		const auto method = message["method"].toString();
		const auto version = req.get_header_value("MCP-Protocol-Version");
		if (req.get_header_value_count("MCP-Protocol-Version") > 1)
			return false;

		if (!modern)
			return !req.has_header("Mcp-Method") && !req.has_header("Mcp-Name")
			       && (!req.has_header("MCP-Protocol-Version") || version == "2025-11-25" || version == "2025-06-18");

		const auto revision = message["params"]["_meta"]["io.modelcontextprotocol/protocolVersion"].toString();
		if (version.empty() || version != revision.toStdString() || req.get_header_value_count("Mcp-Method") != 1
		    || req.get_header_value("Mcp-Method") != method.toStdString())
			return false;

		if (method != "tools/call" && method != "resources/read" && method != "prompts/get")
			return !req.has_header("Mcp-Name");

		const auto key = method == "resources/read" ? "uri" : "name";
		auto name = req.get_header_value("Mcp-Name");
		if (name.compare(0, 9, "=?base64?") == 0)
		{
			MemoryOutputStream decoded;
			if (name.size() < 11 || name.substr(name.size() - 2) != "?="
			    || !Base64::convertFromBase64(decoded, String(name.substr(9, name.size() - 11))))
				return false;
			name.assign(static_cast<const char*>(decoded.getData()), decoded.getDataSize());
		}
		return req.get_header_value_count("Mcp-Name") == 1 && name == message["params"][key].toString().toStdString();
	}

	void post(const Request& req, Response& res)
	{
		const auto text = decodeWireText(req.body);
		auto check = [&](const var& message, bool modern) { return matchesHeaders(req, message, modern); };
		const auto reply = endpoint.handleRequest(text, check, req.is_connection_closed);
		if (reply.body.isVoid())
		{
			res.status = 202;
			return;
		}

		const int code = reply.body["error"]["code"];
		res.status = 200;
		if (code == -32700 || code == -32600 || code == -32020 || code == -32022)
			res.status = 400;
		else if (reply.modern && code == -32601)
			res.status = 404;
		res.set_content(JSON::toString(reply.body, true, 17).toStdString(), "application/json");
	}

	Server& endpoint;
	httplib::Server http;
	std::string host, discovery;
	std::thread listener;
};

HttpTransport::HttpTransport(Server& server) : impl(new Impl(server)) {}
HttpTransport::~HttpTransport() { stop(); }

String HttpTransport::discover(int port)
{
	httplib::Client client("127.0.0.1", port);
	client.set_connection_timeout(0, 250000);
	client.set_read_timeout(0, 300000);
	client.set_max_timeout(600);
	std::string body;
	auto result = client.Get("/hise/instance", [&](const char* data, size_t size)
	{
		if (size > 4096 - body.size())
			return false;
		body.append(data, size);
		return true;
	});
	if (!result)
		return {};
	const auto text = decodeWireText(body);
	return result->status == 200 && text.isNotEmpty() ? text : String("invalid endpoint");
}

int HttpTransport::start(int port, const String& discovery)
{
	if (!impl->host.empty() || port < 0 || port > 65535)
		return -1;
	impl->discovery = discovery.toStdString();
	// Never use httplib's default SO_REUSEPORT: binding this listener elects the owner.
	impl->http.set_socket_options([](socket_t socket)
	{
		const int enabled = 1;
#if JUCE_WINDOWS
		setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&enabled), sizeof(enabled));
#else
		setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
#endif
	});
	if (port == 0)
		port = impl->http.bind_to_any_port("127.0.0.1");
	else if (!impl->http.bind_to_port("127.0.0.1", port))
		return -1;
	if (port <= 0)
		return -1;

	impl->host = "127.0.0.1:" + std::to_string(port);
	impl->listener = std::thread([this] { impl->http.listen_after_bind(); });
	impl->http.wait_until_ready();
	return impl->http.is_running() ? port : -1;
}

void HttpTransport::stop()
{
	if (impl->listener.joinable())
	{
		impl->endpoint.shutdown();
		impl->http.stop();
		impl->listener.join();
	}
}
}
}
