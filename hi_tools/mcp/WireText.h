#pragma once

namespace hise
{
namespace mcp
{
/** Empty text takes the JSON parse-error path. Both callers bound the byte count before decoding. */
inline juce::String decodeWireText(const std::string& bytes)
{
	using namespace juce;
	if (bytes.find('\0') != std::string::npos || !CharPointer_UTF8::isValidString(bytes.data(), (int)bytes.size()))
		return {};

	// JUCE checks continuation bytes but also accepts overlong sequences and surrogate code points.
	for (CharPointer_UTF8 cursor(bytes.c_str()); !cursor.isEmpty();)
	{
		const auto start = cursor.getAddress();
		const auto scalar = cursor.getAndAdvance();
		if ((scalar >= 0xd800 && scalar <= 0xdfff) || scalar > 0x10ffff
		    || (size_t)(cursor.getAddress() - start) != CharPointer_UTF8::getBytesRequiredFor(scalar))
			return {};
	}
	return String::fromUTF8(bytes.data(), (int)bytes.size());
}
}
}
