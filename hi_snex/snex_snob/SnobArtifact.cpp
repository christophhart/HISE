/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex
{
namespace snob
{
using namespace juce;
using namespace hise;

struct Artifact::Helpers
{
	// Generated offline by tools/snex_compiler/train_snob_dictionary.py from public fixtures.
	static constexpr uint8_t dictionary[] = {
#include "SnobDictionary.inc"
	};

	static unsigned dictionaryId()
	{
		return ZSTD_getDictID_fromDict(dictionary, sizeof(dictionary));
	}

	static size_t compress(MemoryBlock& compressed, const MemoryBlock& payload)
	{
		std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> context(ZSTD_createCCtx(), ZSTD_freeCCtx);
		if (!context)
			return 0;
		return ZSTD_compress_usingDict(context.get(), compressed.getData(), compressed.getSize(),
		                               payload.getData(), payload.getSize(), dictionary, sizeof(dictionary), 3);
	}

	static size_t decompress(MemoryBlock& payload, const void* compressed, size_t size)
	{
		// The digested dictionary is immutable. Decoder state must be private to each concurrent load.
		static const std::unique_ptr<ZSTD_DDict, decltype(&ZSTD_freeDDict)> shared(
		    ZSTD_createDDict(dictionary, sizeof(dictionary)), ZSTD_freeDDict);
		std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context(ZSTD_createDCtx(), ZSTD_freeDCtx);
		if (!context || !shared)
			return 0;
		return ZSTD_decompress_usingDDict(context.get(), payload.getData(), payload.getSize(),
		                                  compressed, size, shared.get());
	}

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
			if (!read(b, sizeof(b)))
				return false;
			value = uint16_t(b[0]) | (uint16_t(b[1]) << 8);
			return true;
		}

		bool readU32(uint32_t& value)
		{
			uint8_t b[4];
			if (!read(b, sizeof(b)))
				return false;
			value = uint32_t(b[0]) | (uint32_t(b[1]) << 8) | (uint32_t(b[2]) << 16) | (uint32_t(b[3]) << 24);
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

	static bool writeString(MemoryOutputStream& out, const String& value)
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

	static bool writeList(MemoryOutputStream& out, const StringArray& list)
	{
		if ((size_t)list.size() > maxListEntries)
			return false;
		out.writeShort((short)list.size());
		for (const auto& entry : list)
			if (!writeString(out, entry))
				return false;
		return true;
	}

	static bool readList(Reader& reader, StringArray& list)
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

	static bool validHash(const String& hash)
	{
		if (hash.length() != 64)
			return false;
		for (auto c : hash)
			if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
				return false;
		return true;
	}

	static bool validDefinitions(const var& definitions)
	{
		auto* object = definitions.getDynamicObject();
		if (object == nullptr || (size_t)object->getProperties().size() > maxListEntries)
			return false;

		for (const auto& item : object->getProperties())
		{
			const auto& v = item.value;
			if (!(v.isInt() || v.isInt64() || (v.isDouble() && std::isfinite((double)v))))
				return false;
			const auto& name = item.name.toString();
			if (name.isEmpty() || name.length() > (int)maxStringBytes || CharacterFunctions::isDigit(name[0]) ||
			    !name.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"))
				return false;
		}
		return true;
	}

	// The JUCE object marker dispatches to arbitrary registered stream creators. Check the flat numeric
	// wire format first, including each scalar tag, before passing the bounded record to readFromStream.
	static var readDefinitions(InputStream& input, size_t limit)
	{
		if (limit < 8)
			return {};

		uint8_t prefix[5] = {};
		if (input.read(prefix, 1) != 1 || prefix[0] == 0 || prefix[0] > 4 ||
		    input.read(prefix + 1, prefix[0]) != prefix[0])
			return {};

		const int prefixBytes = 1 + prefix[0];
		MemoryInputStream lengthStream(prefix, prefixBytes, false);
		// In this JUCE fork the compressed object length excludes the outer var tag.
		const int length = lengthStream.readCompressedInt();
		if (length < 5 || (size_t)length + prefixBytes + 1 > limit)
			return {};

		MemoryBlock record((size_t)length + prefixBytes + 1);
		auto* bytes = static_cast<uint8_t*>(record.getData());
		std::memcpy(bytes, prefix, prefixBytes);
		if (input.read(bytes + prefixBytes, length + 1) != length + 1)
			return {};

		// Markers from juce_Variant.cpp in the JUCE fork used by the SNOB preprocessor block.
		enum : uint8_t { intTag = 1, doubleTag = 4, int64Tag = 6, objectTag = 10 };
		Reader r(bytes + prefixBytes, length + 1);
		uint8_t tags[2];
		uint32_t count = 0;
		if (!r.read(tags, 2) || tags[0] != objectTag || tags[1] != DynamicObject::getStreamMarker() ||
		    !r.readU32(count) || count > maxListEntries)
			return {};

		for (uint32_t i = 0; i < count; ++i)
		{
			const auto start = r.offset;
			while (r.offset < r.size && r.data[r.offset] != 0)
			{
				if (r.data[r.offset] > 127 || r.offset - start >= maxStringBytes)
					return {};
				++r.offset;
			}
			if (r.offset == start || r.offset == r.size)
				return {};
			++r.offset;

			// Numeric vars use a one-byte compressed length, then int, double or int64.
			uint8_t scalar[3];
			if (!r.read(scalar, 3) || scalar[0] != 1 ||
			    !((scalar[1] == 5 && scalar[2] == intTag) ||
			      (scalar[1] == 9 && (scalar[2] == doubleTag || scalar[2] == int64Tag))))
				return {};
			const size_t width = scalar[1] - 1;
			if (width > r.size - r.offset)
				return {};
			r.offset += width;
		}
		if (r.offset != r.size)
			return {};

		ObjectWithJSONConverter::registerStreamCreatorStatic<DynamicObject>();
		MemoryInputStream stream(record, false);
		auto definitions = var::readFromStream(stream);
		if (!stream.isExhausted() || !validDefinitions(definitions) ||
		    (uint32_t)definitions.getDynamicObject()->getProperties().size() != count)
			return {};
		return definitions;
	}

	static bool validParameters(const std::vector<scriptnode::parameter::pod>& parameters)
	{
		if (parameters.size() > maxListEntries)
			return false;

		std::set<String> ids;
		int index = 0;
		for (const auto& p : parameters)
		{
			if (p.index != index++ || p.getId().isEmpty() || !ids.insert(p.getId()).second ||
			    p.textConverter >= scriptnode::parameter::pod::numTextValueConverters ||
			    !std::isfinite(p.min) || !std::isfinite(p.max) || !std::isfinite(p.defaultValue) ||
			    !std::isfinite(p.skew) || !std::isfinite(p.interval) || p.skew <= 0 || p.interval < 0)
				return false;
		}
		return true;
	}

	static bool validEnum(const String& owner, const StringArray& names)
	{
		if (names.isEmpty() || (owner.isNotEmpty() && !Identifier::isValidIdentifier(owner))) return false;
		std::set<String> seen;
		for (const auto& name : names)
			if (!Identifier::isValidIdentifier(name) || name == "NumParameters" || !seen.insert(name).second)
				return false;
		return true;
	}

	static Result encodeMetadata(const Artifact::Metadata& m, MemoryBlock& encoded)
	{
		if (!validHash(m.sourceHash) || m.numChannels == 0)
			return Result::fail("Invalid source hash, or channel capacity");
		if (m.functions.size() > maxListEntries ||
		    m.callbacks.size() > maxListEntries)
			return Result::fail("Artifact metadata exceeds its size limit");

		MemoryOutputStream out;

		if (!validDefinitions(m.preprocessors))
			return Result::fail("Invalid SNOB preprocessor definitions");
		m.preprocessors.writeToStream(out);
		m.nodeProperties.write(out);
		if (!validParameters(m.parameters))
			return Result::fail("Invalid SNOB parameter definitions");

		if (m.parameters.empty())
			out.writeInt(0);
		else
		{
			auto block = scriptnode::parameter::encoder(m.parameters).writeItems();
			out.writeInt((int)block.getSize());
			out.write(block.getData(), block.getSize());
		}
		out.writeInt((int)m.numChannels);
		out.writeInt((int)m.abiVersion);
		out.writeInt(LanguageVersion);
		out.writeInt(LibraryVersion);
		if (!writeList(out, m.runtimePreprocessors))
			return Result::fail("Invalid runtime definition list");
		if (!writeString(out, m.sourceHash) || !writeList(out, m.optimizations) || !writeList(out, m.includedLibraries))
			return Result::fail("Invalid optimization or library metadata");

		out.writeShort((short)m.functions.size());
		for (const auto& f : m.functions)
			if (!writeString(out, f.id) || !writeString(out, f.abiSignature))
				return Result::fail("Invalid exported function metadata");

		out.writeShort((short)m.callbacks.size());
		for (const auto& callback : m.callbacks)
		{
			out.writeBool(callback.isDebugCall);
			if (!writeString(out, callback.id) || !writeString(out, callback.signature))
				return Result::fail("Invalid callback metadata");
		}

		out.writeBool(m.wrappedTemplateNode);
		if (!writeList(out, m.projectDependencies)) return Result::fail("Invalid project dependencies");

		// Always write both counts, including for parameterless programs.
		if ((!m.parameterUnits.isEmpty() && m.parameterUnits.size() != (int)m.parameters.size()) ||
		    !writeList(out, m.parameterUnits)) return Result::fail("Invalid SNOB parameter units");
		if (m.parameterEnums.size() > maxListEntries) return Result::fail("Too many parameter scopes");
		out.writeShort((short)m.parameterEnums.size());
		for (const auto& entry : m.parameterEnums)
			if (!validEnum(entry.first, entry.second) || !writeString(out, entry.first) || !writeList(out, entry.second))
				return Result::fail("Invalid parameter enum");
		if (out.getDataSize() > Artifact::maxMetadataBytes)
			return Result::fail("Artifact metadata exceeds its size limit");
		encoded = out.getMemoryBlock();
		return Result::ok();
	}

	static bool decodeMetadata(const void* data_, size_t size_, Artifact::Metadata& m)
	{
		MemoryInputStream mis(data_, size_, false);
		
		m.preprocessors = readDefinitions(mis, size_);
		if (m.preprocessors.isVoid() || !m.nodeProperties.read(mis))
			return false;

		const auto length = mis.readInt();
		if (length < 0 || length > mis.getNumBytesRemaining())
			return false;

		if (length > 0)
		{
			MemoryBlock block;
			mis.readIntoMemoryBlock(block, length);
			scriptnode::parameter::encoder decoder(block);
			// The C++ encoder skips padding and unknown bytes. Require a complete canonical record here.
			if (decoder.isEmpty() || decoder.writeItems() != block)
				return false;

			m.parameters.assign(decoder.begin(), decoder.end());
			if (!validParameters(m.parameters))
				return false;
		}

		auto data = (uint8*)mis.getData() + mis.getPosition();
		const auto size = (size_t)mis.getNumBytesRemaining();

		Reader r(data, size);
		if (!r.readU32(m.numChannels) || !r.readU32(m.abiVersion))
			return false;
		uint32_t language, library;
		if (!r.readU32(language) || language != LanguageVersion || !r.readU32(library) ||
		    library != LibraryVersion || !readList(r, m.runtimePreprocessors))
			return false;
		std::set<String> seen;
		for (const auto& id : m.runtimePreprocessors)
			if (!id.startsWith("RUNTIME_") || !Identifier::isValidIdentifier(id) || !seen.insert(id).second)
				return false;
		if (!r.readString(m.sourceHash) || !validHash(m.sourceHash) ||
		    !readList(r, m.optimizations) || !readList(r, m.includedLibraries))
			return false;

		uint16_t count = 0;
		if (!r.readU16(count) || count > maxListEntries)
			return false;

		for (uint16_t i = 0; i < count; ++i)
		{
			Artifact::ExportedFunction f;
			if (!r.readString(f.id) || !r.readString(f.abiSignature))
				return false;
			m.functions.push_back(std::move(f));
		}

		if (!r.readU16(count) || count > maxListEntries)
			return false;
		for (uint16_t i = 0; i < count; ++i)
		{
			Artifact::CallbackRequirement callback;
			uint8_t debug = 0;
			if (!r.read(&debug, 1) || debug > 1)
				return false;
			callback.isDebugCall = debug != 0;
			if (!r.readString(callback.id) || !r.readString(callback.signature))
				return false;
			m.callbacks.push_back(std::move(callback));
		}

		uint8_t wrapped = 0;
		if (!r.read(&wrapped, 1) || wrapped > 1 || !readList(r, m.projectDependencies)) return false;
		m.wrappedTemplateNode = wrapped != 0;
		seen.clear();
		for (const auto& id : m.projectDependencies)
			if (id.isEmpty() || id.endsWithIgnoreCase("_poly") || CharacterFunctions::isDigit(id[0]) ||
			    !id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") ||
			    !seen.insert(id).second) return false;
		if (!readList(r, m.parameterUnits) ||
		    (!m.parameterUnits.isEmpty() && m.parameterUnits.size() != (int)m.parameters.size())) return false;
		if (!r.readU16(count) || count > maxListEntries) return false;
		for (uint16_t i = 0; i < count; ++i)
		{
			String owner;
			StringArray names;
			if (!r.readString(owner) || !readList(r, names) || !validEnum(owner, names)) return false;
			if (!m.parameterEnums.emplace(owner, std::move(names)).second) return false;
		}
		return r.offset == size && m.numChannels != 0;
	}

	// File header, in little-endian order: magic[4], version/reserved uint16s,
	// metadata/compressed/uncompressed uint32 lengths, then a 32-byte SHA-256 digest.
	// The digest covers metadata plus compressed bytes; both are checked before the
	// payload is decoded. Source artifacts carry no target-specific MIR labels or native layouts.
	static constexpr uint8_t magic[] = {'S', 'N', 'O', 'B'};
	static constexpr size_t prefixSize = 4 + 2 + 2 + 4 + 4 + 4 + 32;
	static constexpr size_t maxStringBytes = 4096;
	static constexpr size_t maxListEntries = 4096;

	struct Header
	{
		uint32_t metadataSize = 0, compressedSize = 0, payloadSize = 0;
		uint8_t storedHash[32];

		Result read(InputStream& stream)
		{
			uint8_t prefix[prefixSize];
			if (stream.read(prefix, (int)prefixSize) != (int)prefixSize)
				return Result::fail("Truncated SNOB header");
			Reader reader(prefix, prefixSize);
			uint8_t foundMagic[4];
			uint16_t version = 0, reserved = 0;
			if (!reader.read(foundMagic, 4) || std::memcmp(foundMagic, magic, 4) != 0 ||
			    !reader.readU16(version) || !reader.readU16(reserved) || !reader.readU32(metadataSize) ||
			    !reader.readU32(compressedSize) || !reader.readU32(payloadSize) || !reader.read(storedHash, 32))
				return Result::fail("Invalid SNOB header");
			if (version != FormatVersion || reserved != 0)
				return Result::fail("Unsupported SNOB version or header flags");
			if (metadataSize > maxMetadataBytes || compressedSize == 0 || compressedSize > maxCompressedBytes ||
			    payloadSize == 0 || payloadSize > maxSourceBytes ||
			    (int64)metadataSize + compressedSize != stream.getNumBytesRemaining())
				return Result::fail("Invalid SNOB payload lengths");
			return Result::ok();
		}
	};
};

String Artifact::cacheIdentity(InputStream& stream)
{
	Helpers::Header header;
	if (header.read(stream).failed()) return {};
	return String::toHexString(header.storedHash, sizeof(header.storedHash), 0) + ":" +
	       String(LanguageVersion) + ":" + String(LibraryVersion) + ":" + String((int64)Helpers::dictionaryId());
}

Result Artifact::readStream(InputStream& stream, MemoryBlock& artifact)
{
	const auto length = stream.getTotalLength();
	const auto position = stream.getPosition();
	if (length < 0 || position < 0 || position > length)
		return Result::fail("SNOB input must have a finite, valid length");
	const auto remaining = length - position;
	const auto maximum = (int64)(Helpers::prefixSize + maxMetadataBytes + maxCompressedBytes);
	if (remaining > maximum)
		return Result::fail("SNOB file exceeds its finite size limit");
	MemoryBlock snapshot((size_t)remaining, false);
	size_t offset = 0;

	while (offset < snapshot.getSize())
	{
		auto count = stream.read((uint8*)snapshot.getData() + offset, (int)(snapshot.getSize() - offset));
		if (count <= 0)
			break;
		offset += (size_t)count;
	}

	uint8 extra = 0;
	if (stream.read(&extra, 1) > 0)
		return Result::fail("SNOB file grew or exceeded its bounded snapshot length");
	snapshot.setSize(offset);
	artifact = std::move(snapshot);
	return Result::ok();
}

String Artifact::hashSource(const String& source)
{
	return SHA256(source.toRawUTF8(), source.getNumBytesAsUTF8()).toHexString();
}

Result Artifact::write(const Metadata& metadata, const MemoryBlock& payload, MemoryBlock& output)
{
	if (metadata.formatVersion != FormatVersion)
		return Result::fail("Unsupported SNOB version");

	if (payload.getSize() == 0 || payload.getSize() > maxSourceBytes)
		return Result::fail("SNOB payload size limit");

	MemoryBlock encoded;
	if (auto result = Helpers::encodeMetadata(metadata, encoded); result.failed())
		return result;

	const auto capacity = ZSTD_compressBound(payload.getSize());
	MemoryBlock compressed(capacity, false);
	const auto bytesWritten = Helpers::compress(compressed, payload);
	if (bytesWritten == 0 || ZSTD_isError(bytesWritten) || bytesWritten > maxCompressedBytes)
		return Result::fail("Cannot compress SNOB payload");
	compressed.setSize(bytesWritten);

	MemoryOutputStream out;

	out.write(Helpers::magic, sizeof(Helpers::magic));
	out.writeShort((short)FormatVersion);
	out.writeShort(0);
	out.writeInt((int)encoded.getSize());
	out.writeInt((int)compressed.getSize());
	out.writeInt((int)payload.getSize());

	MemoryOutputStream checkedBytes;

	checkedBytes.write(encoded.getData(), encoded.getSize());
	checkedBytes.write(compressed.getData(), compressed.getSize());
	const auto hash = SHA256(checkedBytes.getData(), checkedBytes.getDataSize()).getRawData();

	out.write(hash.getData(), hash.getSize());
	out.write(checkedBytes.getData(), checkedBytes.getDataSize());
	output = out.getMemoryBlock();
	return Result::ok();
}

Result Artifact::read(const MemoryBlock& input, Metadata& metadata, MemoryBlock& payload)
{
	return readInternal(input, metadata, &payload);
}

Result Artifact::readMetadata(const MemoryBlock& input, Metadata& metadata)
{
	return readInternal(input, metadata, nullptr);
}

Result Artifact::readInternal(const MemoryBlock& input, Metadata& metadata, MemoryBlock* payload)
{
	MemoryInputStream stream(input, false);
	Helpers::Header header;
	if (auto result = header.read(stream); result.failed())
		return result;
	const auto& [metadataSize, compressedSize, payloadSize, storedHash] = header;

	const auto* bytes = static_cast<const uint8_t*>(input.getData()) + Helpers::prefixSize;
	const auto actualHash = SHA256(bytes, (size_t)metadataSize + compressedSize).getRawData();
	if (std::memcmp(storedHash, actualHash.getData(), sizeof(storedHash)) != 0)
		return Result::fail("SNOB checksum mismatch");

	Metadata decoded;
	if (!Helpers::decodeMetadata(bytes, metadataSize, decoded))
		return Result::fail("Invalid SNOB metadata");

	const auto* compressed = bytes + metadataSize;
	if (ZSTD_getDictID_fromFrame(compressed, compressedSize) != Helpers::dictionaryId())
		return Result::fail("SNOB zstd dictionary mismatch");
	const auto frameSize = ZSTD_getFrameContentSize(compressed, compressedSize);
	if (frameSize != payloadSize)
		return Result::fail("SNOB zstd frame size mismatch");

	if (payload != nullptr)
	{
		if (ZSTD_findFrameCompressedSize(compressed, compressedSize) != compressedSize)
			return Result::fail("Invalid SNOB zstd frame length");
		MemoryBlock decodedPayload(payloadSize, false);
		const auto decompressed = Helpers::decompress(decodedPayload, compressed, compressedSize);
		if (ZSTD_isError(decompressed) || decompressed != payloadSize)
			return Result::fail("Cannot decompress SNOB payload");
		const auto* text = static_cast<const char*>(decodedPayload.getData());
		if (std::memchr(text, 0, payloadSize) || !CharPointer_UTF8::isValidString(text, (int)payloadSize))
			return Result::fail("Invalid UTF-8 SNOB source");
		*payload = std::move(decodedPayload);
	}

	decoded.formatVersion = FormatVersion;
	metadata = std::move(decoded);
	return Result::ok();
}

var Artifact::getPreprocessors(InputStream& input)
{
	Helpers::Header header;
	if (header.read(input).failed())
		return {};
	return Helpers::readDefinitions(input, header.metadataSize);
}

var Artifact::getPreprocessors(const MemoryBlock& input)
{
	MemoryInputStream stream(input, false);
	return getPreprocessors(stream);
}

bool Artifact::matchesPreprocessor(InputStream& input, const Identifier& id, const var& value)
{
	if (!(value.isInt() || value.isInt64() || value.isDouble()))
		return false;
	const auto definitions = getPreprocessors(input);
	return definitions.hasProperty(id) && definitions[id] == value;
}

bool Artifact::matchesPreprocessor(const MemoryBlock& input, const Identifier& id, const var& value)
{
	MemoryInputStream stream(input, false);
	return matchesPreprocessor(stream, id, value);
}

auto Artifact::ExportedFunction::processingSlot() const
	-> Types::SnexCallableObjectBase::FunctionCollection::CallbackSlot
{
	using Slot = Types::SnexCallableObjectBase::FunctionCollection::CallbackSlot;
	if (id == "process")
	{
		if (abiSignature == "void(ProcessData<1>*)") return Slot::process1;
		if (abiSignature == "void(ProcessData<2>*)") return Slot::process2;
		if (abiSignature == "void(ProcessDataDyn*)") return Slot::processDyn;
	}
	else if (id == "processFrame")
	{
		if (abiSignature == "void(span<float, 1>*)") return Slot::processFrame1;
		if (abiSignature == "void(span<float, 2>*)") return Slot::processFrame2;
		if (abiSignature == "void(dyn<float>*)") return Slot::processFrameDyn;
	}
	return Slot::unknown;
}

auto Artifact::Metadata::getProcessingChannels() const
	-> Types::SnexCallableObjectBase::FunctionCollection::ProcessingChannels
{
	Types::SnexCallableObjectBase::FunctionCollection::ProcessingChannels channels;
	for (const auto& f : functions)
		channels.add(f.processingSlot());
	return channels;
}

var Artifact::Metadata::toJSON() const
{
	auto auto2var = [](const auto& x) -> var
		{
			Array<var> list;
			for (const auto& item : x) list.add(item.toJSON());
			return var(list);
		};

	auto sa2var = [](const StringArray& sa) -> var
		{
			Array<var> items;
			for (const auto& s : sa) items.add(s);
			return var(items);
		};

	DynamicObject::Ptr obj = new DynamicObject();

	obj->setProperty("preprocessors", preprocessors);
	obj->setProperty("hash", sourceHash);
	obj->setProperty("numChannels", numChannels);
	obj->setProperty("abiVersion", abiVersion);
	obj->setProperty("formatVersion", formatVersion);
	obj->setProperty("wrappedTemplateNode", wrappedTemplateNode);
	obj->setProperty("projectDependencies", var(projectDependencies));
	obj->setProperty("languageVersion", LanguageVersion);
	obj->setProperty("libraryVersion", LibraryVersion);
	obj->setProperty("dictionaryId", (int64)Helpers::dictionaryId());
	obj->setProperty("runtimePreprocessors", sa2var(runtimePreprocessors));
	obj->setProperty("optimizations", sa2var(optimizations));
	obj->setProperty("includedLibraries", sa2var(includedLibraries));

	obj->setProperty("callbacks", auto2var(callbacks));

	const auto channels = getProcessingChannels();
	obj->setProperty("blockChannelMask", (int)channels.block);
	obj->setProperty("frameChannelMask", (int)channels.frame);
	obj->setProperty("functions", auto2var(functions));
	obj->setProperty("nodeProperties", nodeProperties.toJSON());
	Array<var> parameterIds;
	for (const auto& p : parameters)
		parameterIds.add(p.getId());
	obj->setProperty("parameterIds", var(parameterIds));
	obj->setProperty("parameterUnits", sa2var(parameterUnits));
	DynamicObject::Ptr enums = new DynamicObject();
	for (const auto& entry : parameterEnums)
	{
		// Qualify a struct literally named global if the root also owns parameters.
		auto key = entry.first.isEmpty() ? String("global") : entry.first;
		if (entry.first == "global" && parameterEnums.count(String())) key = "::global";
		enums->setProperty(Identifier(key), sa2var(entry.second));
	}
	obj->setProperty("parameterEnums", var(enums.get()));

	return var(obj.get());
}

var Artifact::CallbackRequirement::toJSON() const
{
	DynamicObject::Ptr obj = new DynamicObject();
	obj->setProperty("id", id);
	obj->setProperty("signature", signature);
	return var(obj.get());
}

var Artifact::ExportedFunction::toJSON() const
{
	DynamicObject::Ptr obj = new DynamicObject();
	obj->setProperty("id", id);
	obj->setProperty("signature", abiSignature);
	return var(obj.get());
}

} // namespace snob
} // namespace snex
