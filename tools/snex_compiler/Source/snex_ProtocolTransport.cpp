#include "snex_ProtocolTransport.h"

#include <charconv>
#include <string_view>
#if JUCE_WINDOWS
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace snex::cli
{
ProtocolTransport::ProtocolTransport()
{
	// Keep the original pipe private. Even incidental printf / std::cout logging must go to stderr.
#if JUCE_WINDOWS
	if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0)
		return;
	const int fd = _dup(_fileno(stdout));
	if (fd < 0)
		return;
	if (_dup2(_fileno(stderr), _fileno(stdout)) == 0)
		output = _fdopen(fd, "wb");
	if (output == nullptr)
		_close(fd);
#else
	const int fd = dup(STDOUT_FILENO);
	if (fd < 0)
		return;
	if (dup2(STDERR_FILENO, STDOUT_FILENO) >= 0)
		output = fdopen(fd, "wb");
	if (output == nullptr)
		close(fd);
#endif
}

ProtocolTransport::~ProtocolTransport()
{
	if (output != nullptr)
		std::fclose(output);
}

ProtocolTransport::ReadResult ProtocolTransport::read(std::string& payload)
{
	std::string line;
	size_t length = 0;
	bool foundLength = false;
	for (size_t i = 0; i < maxHeaderBytes; ++i)
	{
		const auto c = std::fgetc(stdin);
		if (c == EOF)
			return i == 0 && std::feof(stdin) ? ReadResult::eof : ReadResult::invalid;
		if (c != '\n')
		{
			if ((c < 32 && c != '\r' && c != '\t') || c > 126 || (!line.empty() && line.back() == '\r'))
				return ReadResult::invalid;
			line.push_back(static_cast<char>(c));
			continue;
		}

		if (line.empty() || line.back() != '\r')
			return ReadResult::invalid;
		line.pop_back();
		if (line.empty())
		{
			if (!foundLength)
				return ReadResult::invalid;
			payload.resize(length);
			if (std::fread(payload.data(), 1, length, stdin) != length)
				return ReadResult::invalid;
			return ReadResult::message;
		}

		const auto colon = line.find(':');
		if (colon == std::string::npos || colon == 0)
			return ReadResult::invalid;
		if (juce::String(line.substr(0, colon)).equalsIgnoreCase("Content-Length"))
		{
			if (foundLength)
				return ReadResult::invalid;
			std::string_view value(line);
			value.remove_prefix(colon + 1);
			while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
				value.remove_prefix(1);
			while (!value.empty() && (value.back() == ' ' || value.back() == '\t'))
				value.remove_suffix(1);
			const auto end = value.data() + value.size();
			const auto parsed = std::from_chars(value.data(), end, length);
			if (parsed.ec != std::errc() || parsed.ptr != end || length > maxPayloadBytes)
				return ReadResult::invalid;
			foundLength = true;
		}
		line.clear();
	}
	return ReadResult::invalid;
}

bool ProtocolTransport::write(const std::string& payload)
{
	const std::lock_guard<std::mutex> lock(outputLock);
	return std::fprintf(output, "Content-Length: %zu\r\n\r\n", payload.size()) > 0
		&& std::fwrite(payload.data(), 1, payload.size(), output) == payload.size()
		&& std::fflush(output) == 0;
}
}
