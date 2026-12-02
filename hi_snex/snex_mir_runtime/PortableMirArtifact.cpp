#include "PortableMirArtifact.h"
#include "../../JUCE/modules/juce_cryptography/juce_cryptography.h"
#include "../../hi_zstd/zstd/zstd.h"

namespace snex::mir_runtime
{
namespace
{
using namespace juce;

constexpr uint8_t magic[] = { 'S', 'N', 'O', 'B' };
constexpr uint16_t formatVersion = 1;
constexpr size_t prefixSize = 4 + 2 + 2 + 4 + 4 + 4 + 32;
constexpr size_t maxStringBytes = 4096;
constexpr size_t maxListEntries = 4096;

struct Reader
{
	Reader(const void* bytes, size_t numBytes) : data(static_cast<const uint8_t*>(bytes)), size(numBytes) {}

	bool read(void* destination, size_t numBytes)
	{
		if (numBytes > size - offset)
			return false;
		if (numBytes != 0)
			std::memcpy(destination, data + offset, numBytes);
		offset += numBytes;
		return true;
	}

	bool readU16(uint16_t& value)
	{
		uint8_t b[2];
		if (!read(b, sizeof(b))) return false;
		value = uint16_t(b[0]) | (uint16_t(b[1]) << 8);
		return true;
	}

	bool readU32(uint32_t& value)
	{
		uint8_t b[4];
		if (!read(b, sizeof(b))) return false;
		value = uint32_t(b[0]) | (uint32_t(b[1]) << 8)
			| (uint32_t(b[2]) << 16) | (uint32_t(b[3]) << 24);
		return true;
	}

	bool readString(String& value)
	{
		uint16_t length = 0;
		if (!readU16(length) || length > maxStringBytes || length > size - offset)
			return false;
		const auto* bytes = data + offset;
		for (size_t i = 0; i < length; ++i)
			if (bytes[i] < 32 || bytes[i] > 126)
				return false;
		value = String::fromUTF8(reinterpret_cast<const char*>(bytes), (int)length);
		offset += length;
		return true;
	}

	const uint8_t* data;
	size_t size;
	size_t offset = 0;
};

bool writeString(MemoryOutputStream& out, const String& value)
{
	const auto length = value.getNumBytesAsUTF8();
	if (length > maxStringBytes)
		return false;
	const auto* bytes = reinterpret_cast<const uint8_t*>(value.toRawUTF8());
	for (size_t i = 0; i < length; ++i)
		if (bytes[i] < 32 || bytes[i] > 126)
			return false;
	out.writeShort((short)length);
	out.write(bytes, length);
	return true;
}

bool writeList(MemoryOutputStream& out, const StringArray& list)
{
	if ((size_t)list.size() > maxListEntries)
		return false;
	out.writeShort((short)list.size());
	for (const auto& entry : list)
		if (!writeString(out, entry))
			return false;
	return true;
}

bool readList(Reader& reader, StringArray& list)
{
	uint16_t count = 0;
	if (!reader.readU16(count) || count > maxListEntries)
		return false;
	for (uint16_t i = 0; i < count; ++i)
	{
		String value;
		if (!reader.readString(value))
			return false;
		list.add(value);
	}
	return true;
}

bool validHash(const String& hash)
{
	if (hash.length() != 64)
		return false;
	for (auto c : hash)
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
			return false;
	return true;
}

Result encodeMetadata(const PortableMirArtifact::Metadata& m, MemoryBlock& encoded)
{
	if (!validHash(m.sourceHash) || m.numChannels == 0 || m.pointerSize == 0)
		return Result::fail("Invalid source hash, channel capacity, or pointer size");
	if (m.callables.size() > maxListEntries || m.nodes.size() > maxListEntries
		|| m.functions.size() > maxListEntries || m.rootDataLayout.getSize() > PortableMirArtifact::maxMetadataBytes)
		return Result::fail("Artifact metadata exceeds its size limit");

	MemoryOutputStream out;
	out.writeInt((int)m.numChannels);
	out.writeInt((int)m.abiVersion);
	out.writeInt((int)m.mirBinaryVersion);
	out.writeInt((int)m.pointerSize);
	if (!writeString(out, m.sourceHash)
		|| !writeList(out, m.optimizations)
		|| !writeList(out, m.includedLibraries))
		return Result::fail("Invalid optimization or library metadata");

	out.writeShort((short)m.callables.size());
	for (const auto& c : m.callables)
		if (!writeString(out, c.id) || !writeString(out, c.signature))
			return Result::fail("Invalid runtime callable metadata");

	out.writeShort((short)m.nodes.size());
	for (const auto& n : m.nodes)
	{
		if (!writeString(out, n.id) || n.size == 0 || n.alignment == 0)
			return Result::fail("Invalid native node metadata");
		out.writeInt((int)n.size);
		out.writeInt((int)n.alignment);
	}

	if (!writeList(out, m.nativeImports))
		return Result::fail("Invalid native import metadata");

	out.writeShort((short)m.functions.size());
	for (const auto& f : m.functions)
		if (!writeString(out, f.id) || !writeString(out, f.signature) || !writeString(out, f.mirName))
			return Result::fail("Invalid exported function metadata");

	out.writeInt((int)m.rootDataLayout.getSize());
	out.write(m.rootDataLayout.getData(), m.rootDataLayout.getSize());
	if (out.getDataSize() > PortableMirArtifact::maxMetadataBytes)
		return Result::fail("Artifact metadata exceeds its size limit");
	encoded = out.getMemoryBlock();
	return Result::ok();
}

bool decodeMetadata(const void* data, size_t size, PortableMirArtifact::Metadata& m)
{
	Reader r(data, size);
	if (!r.readU32(m.numChannels) || !r.readU32(m.abiVersion)
		|| !r.readU32(m.mirBinaryVersion) || !r.readU32(m.pointerSize)
		|| !r.readString(m.sourceHash) || !validHash(m.sourceHash)
		|| !readList(r, m.optimizations) || !readList(r, m.includedLibraries))
		return false;

	uint16_t count = 0;
	if (!r.readU16(count) || count > maxListEntries) return false;
	for (uint16_t i = 0; i < count; ++i)
	{
		PortableMirArtifact::CallableRequirement c;
		if (!r.readString(c.id) || !r.readString(c.signature)) return false;
		m.callables.push_back(std::move(c));
	}

	if (!r.readU16(count) || count > maxListEntries) return false;
	for (uint16_t i = 0; i < count; ++i)
	{
		PortableMirArtifact::NodeRequirement n;
		if (!r.readString(n.id) || !r.readU32(n.size) || !r.readU32(n.alignment)
			|| n.size == 0 || n.alignment == 0) return false;
		m.nodes.push_back(std::move(n));
	}

	if (!readList(r, m.nativeImports) || !r.readU16(count) || count > maxListEntries)
		return false;
	for (uint16_t i = 0; i < count; ++i)
	{
		PortableMirArtifact::ExportedFunction f;
		if (!r.readString(f.id) || !r.readString(f.signature) || !r.readString(f.mirName)) return false;
		m.functions.push_back(std::move(f));
	}

	uint32_t layoutSize = 0;
	if (!r.readU32(layoutSize) || layoutSize > size - r.offset)
		return false;
	m.rootDataLayout.append(r.data + r.offset, layoutSize);
	r.offset += layoutSize;
	return r.offset == size && m.numChannels != 0 && m.pointerSize != 0;
}
} // namespace

juce::String PortableMirArtifact::hashSource(const juce::String& source)
{
	return juce::SHA256(source.toRawUTF8(), source.getNumBytesAsUTF8()).toHexString();
}

juce::Result PortableMirArtifact::write(const Metadata& metadata, const juce::MemoryBlock& mir,
	juce::MemoryBlock& output)
{
	using namespace juce;
	if (mir.getSize() == 0 || mir.getSize() > maxMirBytes)
		return Result::fail("Invalid MIR binary length");

	MemoryBlock encoded;
	if (auto result = encodeMetadata(metadata, encoded); result.failed())
		return result;

	const auto capacity = ZSTD_compressBound(mir.getSize());
	MemoryBlock compressed(capacity, false);
	const auto bytesWritten = ZSTD_compress(compressed.getData(), capacity, mir.getData(), mir.getSize(), 3);
	if (ZSTD_isError(bytesWritten) || bytesWritten > maxCompressedBytes)
		return Result::fail("Cannot compress MIR binary");
	compressed.setSize(bytesWritten);

	MemoryOutputStream out;
	out.write(magic, sizeof(magic));
	out.writeShort((short)formatVersion);
	out.writeShort(0);
	out.writeInt((int)encoded.getSize());
	out.writeInt((int)compressed.getSize());
	out.writeInt((int)mir.getSize());

	MemoryOutputStream checkedBytes;
	checkedBytes.write(encoded.getData(), encoded.getSize());
	checkedBytes.write(compressed.getData(), compressed.getSize());
	const auto hash = SHA256(checkedBytes.getData(), checkedBytes.getDataSize()).getRawData();
	out.write(hash.getData(), hash.getSize());
	out.write(checkedBytes.getData(), checkedBytes.getDataSize());
	output = out.getMemoryBlock();
	return Result::ok();
}

juce::Result PortableMirArtifact::read(const juce::MemoryBlock& input, Metadata& metadata,
	juce::MemoryBlock& mir)
{
	using namespace juce;
	if (input.getSize() < prefixSize)
		return Result::fail("Truncated SNOB header");

	Reader reader(input.getData(), input.getSize());
	uint8_t foundMagic[4], storedHash[32];
	uint16_t version = 0, reserved = 0;
	uint32_t metadataSize = 0, compressedSize = 0, mirSize = 0;
	if (!reader.read(foundMagic, sizeof(foundMagic)) || std::memcmp(foundMagic, magic, sizeof(magic)) != 0
		|| !reader.readU16(version) || !reader.readU16(reserved)
		|| !reader.readU32(metadataSize) || !reader.readU32(compressedSize) || !reader.readU32(mirSize)
		|| !reader.read(storedHash, sizeof(storedHash)))
		return Result::fail("Invalid SNOB header");
	if (version != formatVersion || reserved != 0)
		return Result::fail("Unsupported SNOB version or header flags");
	if (metadataSize > maxMetadataBytes || compressedSize == 0 || compressedSize > maxCompressedBytes
		|| mirSize == 0 || mirSize > maxMirBytes
		|| (size_t)metadataSize + compressedSize != input.getSize() - prefixSize)
		return Result::fail("Invalid SNOB payload lengths");

	const auto* bytes = static_cast<const uint8_t*>(input.getData()) + prefixSize;
	const auto actualHash = SHA256(bytes, (size_t)metadataSize + compressedSize).getRawData();
	if (std::memcmp(storedHash, actualHash.getData(), sizeof(storedHash)) != 0)
		return Result::fail("SNOB checksum mismatch");

	Metadata decoded;
	if (!decodeMetadata(bytes, metadataSize, decoded))
		return Result::fail("Invalid SNOB metadata");

	const auto* compressed = bytes + metadataSize;
	const auto frameSize = ZSTD_getFrameContentSize(compressed, compressedSize);
	if (frameSize != mirSize)
		return Result::fail("SNOB zstd frame size mismatch");

	MemoryBlock decodedMir(mirSize, false);
	const auto decompressed = ZSTD_decompress(decodedMir.getData(), mirSize, compressed, compressedSize);
	if (ZSTD_isError(decompressed) || decompressed != mirSize)
		return Result::fail("Cannot decompress SNOB MIR binary");

	metadata = std::move(decoded);
	mir = std::move(decodedMir);
	return Result::ok();
}

} // namespace snex::mir_runtime
