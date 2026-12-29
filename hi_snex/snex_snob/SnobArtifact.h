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

#pragma once

namespace snex
{
namespace snob
{
using namespace juce;
using namespace hise;

/** Reads and writes the binary .snob file containing a saved SNEX program.

    A file contains information about its source and required native functions, plus
    a compressed program description. This class handles the file format, size limits
    and integrity checksum. It does not interpret or execute the program itself.
*/
struct Artifact
{
	// Bump this when the SNOB header or metadata layout changes. Native calling
	// convention changes require a separate abiVersion bump.
	static constexpr uint16_t FormatVersion = 10;
	static constexpr uint32_t LanguageVersion = 1;
	static constexpr uint32_t LibraryVersion = 1;

	/** Describes a generated function and, where available, its native invocation ABI.
	    id is the source-level name used by Runtime::findFunction(); overloaded
	    root functions require lookup by id and abiSignature. mirSignature records MIR register
	    types for internal validation. abiSignature describes the actual native call shape,
	    including typed pointers; it is empty for generated helpers and unsupported ABIs.
	    mirName identifies the full generated function, including its overload suffix.
	*/
	struct ExportedFunction
	{
		Types::SnexCallableObjectBase::FunctionCollection::CallbackSlot processingSlot() const;

		String id;
		String mirSignature;
		String abiSignature;
		String mirName;

		var toJSON() const;
	};

	struct CallbackRequirement
	{
		String id;
		String signature;
		bool isDebugCall = false;

		var toJSON() const;
	};

	struct Metadata
	{
		/** Derived from typed exports without loading or running the program. */
		Types::SnexCallableObjectBase::FunctionCollection::ProcessingChannels getProcessingChannels() const;

		var preprocessors { new DynamicObject() };
		String sourceHash;
		StringArray optimizations;
		StringArray includedLibraries;
		StringArray runtimePreprocessors;
		bool wrappedTemplateNode = false;
		StringArray projectDependencies;
		std::vector<ExportedFunction> functions;
		std::vector<CallbackRequirement> callbacks;
		/** File-format version read from the file header. */
		uint16_t formatVersion = FormatVersion;
		uint32_t numChannels = 0;
		uint32_t abiVersion = 1;
		scriptnode::StaticNodeProperties nodeProperties;
		/** Stored as a length-prefixed scriptnode parameter::encoder block. */
		std::vector<scriptnode::parameter::pod> parameters;
		StringArray parameterUnits; // Empty or in parameter index order; independent of display formatting.
		std::map<String, StringArray> parameterEnums; // Empty key = global scope; includes helper node types.

		var toJSON() const;
	};

	/** Packages an encoded program description and its metadata as a complete .snob file.

	    Format 9 payloads contain the UTF-8 bytes of prepared SNEX source. This method
	    compresses those bytes and adds a checksum so accidental changes can be detected
	    when the file is read. It does not check the program's instructions or generate code.

	    output is replaced only on success. A checksum detects damaged files; it does not
	    establish who created a file or make its program safe to execute.
	    @see read, Exporter::write
	*/
	static Result write(const Metadata& metadata, const MemoryBlock& payload, MemoryBlock& output);

	/** Reads a complete .snob file and extracts its metadata and uncompressed program bytes.

	    Checks the file version, declared lengths, checksum and compressed-data format.
	    metadata and payload are unchanged if any of these checks fail.

	    payload must still be decoded and checked before use. This method does not parse
	    the program description, look up native functions or execute code.
	    @see Runtime::load
	*/
	static Result read(const MemoryBlock& input, Metadata& metadata, MemoryBlock& payload);
	/** Verify the container and metadata without decompressing or compiling the program. */
	static Result readMetadata(const MemoryBlock& input, Metadata& metadata);

	/** Inspects build definitions without checking the checksum or reading the payload. Returns void
	    on malformed input. A finite stream starts at the SNOB header and advances through the object
	    on success. Use read() to validate the selected artifact before loading it.
	*/
	static var getPreprocessors(const MemoryBlock& input);
	static var getPreprocessors(InputStream& input);
	static bool matchesPreprocessor(const MemoryBlock& input, const Identifier& id, const var& value);
	static bool matchesPreprocessor(InputStream& input, const Identifier& id, const var& value);

	/** Copies the remaining bytes of a stream into memory, subject to the file-size limit.

	    The stream must report a finite total length. It is read from its current position,
	    which may advance even if the operation fails. artifact is replaced only on success.

	    This only captures the bytes; use read() to check whether they form a valid .snob file.
	*/
	static Result readStream(InputStream& stream, MemoryBlock& artifact);
	/** Header identity for invalidating metadata caches. Not a substitute for validating the bytes. */
	static String cacheIdentity(InputStream& stream);

	/** Returns a SHA-256 checksum of the source's UTF-8 bytes as a hexadecimal string.
	    Whitespace and line endings are significant. This can detect whether a saved program
	    was produced from the same source text; it is not a publisher signature.
	*/
	static String hashSource(const String& source);

	static constexpr size_t maxSourceBytes = 4 * 1024 * 1024;
	static constexpr size_t maxMetadataBytes = 1024 * 1024;
	static constexpr size_t maxCompressedBytes = 64 * 1024 * 1024;

private:
	static Result readInternal(const MemoryBlock& input, Metadata& metadata, MemoryBlock* payload);
	struct Helpers;
};

} // namespace snob
} // namespace snex
