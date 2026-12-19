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
namespace mir_runtime
{
using namespace juce;
using namespace hise;

/** Reads and writes the binary .snob file containing a saved SNEX program.

    A file contains information about its source and required native functions, plus
    a compressed program description. This class handles the file format, size limits
    and integrity checksum. It does not interpret or execute the program itself.
*/
struct PortableMirArtifact
{
	// Bump this when the SNOB header or metadata layout changes. Native calling
	// convention changes require a separate abiVersion bump.
#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_INCLUDE_SNEX_PREPROCESSOR
	static constexpr uint16_t FormatVersion = 8;
#else
	static constexpr uint16_t FormatVersion = 7; // Standalone AST-only runner pending retirement.
#endif
	static constexpr uint32_t LanguageVersion = 1;
	static constexpr uint32_t LibraryVersion = 1;

	/** Identifies a native C++ node type required by the program, eg. "core::gain<1>".
	    The loading application supplies its size, alignment and constructors from its
	    own registry; those C++ layout details are not copied from the producing process.
	*/
	struct NodeRequirement
	{
		String id;
	};

	/** Describes a generated function and, where available, its native invocation ABI.
	    id is the source-level name used by PortableMirRuntime::findFunction(); overloaded
	    root functions require lookup by id and abiSignature. mirSignature records MIR register
	    types for internal validation. abiSignature describes the actual native call shape,
	    including typed pointers; it is empty for generated helpers and unsupported ABIs.
	    mirName identifies the full generated function, including its overload suffix.
	*/
	struct ExportedFunction
	{
		String id;
		String mirSignature;
		String abiSignature;
		String mirName;

		var toJSON() const;
	};

	/** Information stored alongside the program description.

	    sourceHash identifies the exact source text. optimizations and includedLibraries
	    record the producer's settings. nodes and nativeImports name code that the loading
	    application must supply; functions describes the generated entry points.

	    numChannels is the channel configuration the program was compiled for, not the
	    number of channels in a particular audio block. Format 8 stores the public ABI,
	    language and library versions, not producer pointer widths or MIR labels.
	*/
	struct CallbackRequirement
	{
		String signatureKey;
		String id;
		String signature;
		String receiverLabel;
		String functionLabel;
		bool isDebugCall = false;

		var toJSON() const;
	};

	struct Metadata
	{
		var preprocessors { new DynamicObject() };
		String sourceHash;
		StringArray optimizations;
		StringArray includedLibraries;
		StringArray runtimePreprocessors;
		StringArray nativeImports;
		std::vector<NodeRequirement> nodes;
		std::vector<ExportedFunction> functions;
		std::vector<CallbackRequirement> callbacks;
		/** File-format version read from the file header. */
		uint16_t formatVersion = FormatVersion;
		uint32_t numChannels = 0;
		uint32_t abiVersion = 1;
		uint32_t mirBinaryVersion = 0;
		uint32_t pointerSize = sizeof(void*);
		scriptnode::StaticNodeProperties nodeProperties;
		/** Stored as a length-prefixed scriptnode parameter::encoder block. */
		std::vector<scriptnode::parameter::pod> parameters;

		var toJSON() const;
	};

	/** Packages an encoded program description and its metadata as a complete .snob file.

	    Format 8 payloads contain the UTF-8 bytes of prepared SNEX source. This method
	    compresses those bytes and adds a checksum so accidental changes can be detected
	    when the file is read. It does not check the program's instructions or generate code.

	    output is replaced only on success. A checksum detects damaged files; it does not
	    establish who created a file or make its program safe to execute.
	    @see read, PortableMirExporter::write
	*/
	static Result write(const Metadata& metadata, const MemoryBlock& payload, MemoryBlock& output);

	/** Reads a complete .snob file and extracts its metadata and uncompressed program bytes.

	    Checks the file version, declared lengths, checksum and compressed-data format.
	    metadata and payload are unchanged if any of these checks fail.

	    payload must still be decoded and checked before use. This method does not parse
	    the program description, look up native functions or execute code.
	    @see PortableMirRuntime::load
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

	/** Returns a SHA-256 checksum of the source's UTF-8 bytes as a hexadecimal string.
	    Whitespace and line endings are significant. This can detect whether a saved program
	    was produced from the same source text; it is not a publisher signature.
	*/
	static String hashSource(const String& source);

	static constexpr size_t maxMetadataBytes = 1024 * 1024;
	static constexpr size_t maxCompressedBytes = 64 * 1024 * 1024;

private:
	static Result readInternal(const MemoryBlock& input, Metadata& metadata, MemoryBlock* payload);
	struct Helpers;
};

} // namespace mir_runtime
} // namespace snex
