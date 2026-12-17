#pragma once

#include <cstdio>
#include <mutex>
#include <string>

namespace snex::cli
{
/** Byte framing only. Call once at process startup, before writing any CLI output. */
class ProtocolTransport
{
public:
	enum class ReadResult { message, eof, invalid };

	ProtocolTransport();
	~ProtocolTransport();
	bool isOpen() const { return output != nullptr; }
	ReadResult read(std::string& payload);
	bool write(const std::string& payload);

private:
	static constexpr size_t maxHeaderBytes = 8192;
	static constexpr size_t maxPayloadBytes = 16 * 1024 * 1024;
	std::FILE* output = nullptr;
	std::mutex outputLock;
};
}
