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
namespace mir_runtime
{
using namespace juce;
using namespace hise;

class PortableMirArtifactTests : public jit::FilterableUnitTest
{
public:
	PortableMirArtifactTests() : FilterableUnitTest("portable_mir_artifact", "snex_portable") {}

	void runTest() override
	{
		/** Setup: A sample payload with every metadata category populated.
		 *  Scenario: Round trip and mutate the encoded artifact.
		 *  Expected: Exact metadata and payload survive; corrupt, oversized, and truncated files fail.
		 */
		PortableMirArtifact::Metadata m;
		MemoryBlock raw, encoded;
		auto makeFixture = [&]()
		{
			m = {};
			encoded.reset();
			m.sourceHash = PortableMirArtifact::hashSource("int test(int x) { return x; }");
			m.optimizations = {"ConstantFolding", "NoDebugCalls"};
			m.includedLibraries = {"math", "core"};
			m.nodes.push_back({"core::gain<1>"});
			m.nativeImports.add("core_gain_1__reset_v");
			m.functions.push_back({"test", "i64(i64)", "int(int)", "test_ii"});
			m.numChannels = 2;
			raw = MemoryBlock("AST codec bytes", 15);
			return PortableMirArtifact::write(m, raw, encoded);
		};

		if (shouldRunTest("SNOB header and zstd round trip"))
		{
		expectEquals(PortableMirArtifact::hashSource("abc"),
		             String("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
		auto result = makeFixture();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;

		PortableMirArtifact::Metadata decoded;
		MemoryBlock restored;
		auto read = PortableMirArtifact::read(encoded, decoded, restored);

		expect(read.wasOk(), read.getErrorMessage());
		if (read.failed())
			return;
		expect(restored == raw);
		expectEquals((int)decoded.formatVersion, (int)PortableMirArtifact::FormatVersion);
		expectEquals(decoded.sourceHash, m.sourceHash);
		expectEquals<int64>(decoded.numChannels, 2);
		expectEquals(decoded.optimizations.joinIntoString(","), m.optimizations.joinIntoString(","));
		expectEquals(decoded.includedLibraries.joinIntoString(","), m.includedLibraries.joinIntoString(","));
		if constexpr (PortableMirArtifact::FormatVersion == 7)
		{
			expectEquals(decoded.nodes[0].id, m.nodes[0].id);
			expectEquals(decoded.nativeImports[0], m.nativeImports[0]);
			expectEquals(decoded.functions[0].mirSignature, m.functions[0].mirSignature);
		}
		else
		{
			expect(decoded.nodes.empty() && decoded.nativeImports.isEmpty());
			expect(decoded.functions[0].mirSignature.isEmpty() && decoded.functions[0].mirName.isEmpty());
		}
		expectEquals(decoded.functions[0].abiSignature, m.functions[0].abiSignature);
		}

		/** Setup: A parameter with non-default range, display and grouping metadata.
		 *  Scenario: Round trip through the SNOB container, then introduce an ambiguous parameter ID.
		 *  Expected: All fields survive unchanged and duplicate IDs cannot be exported.
		 */
		if (shouldRunTest("SNOB parameter metadata"))
		{
			if (!makeFixture().wasOk())
			{
				expect(false, "Cannot create SNOB fixture");
				return;
			}

			scriptnode::parameter::pod p;
			p.ok = p.setId("Drive");
			p.index = 0;
			p.setPageGroup("Effects", "Distortion");
			p.min = -24.0f;
			p.max = 12.0f;
			p.defaultValue = -3.0f;
			p.skew = 0.75f;
			p.interval = 0.25f;
			p.inverted = true;
			p.textConverter = scriptnode::parameter::pod::Decibel;
			m.parameters.push_back(p);
			expect(PortableMirArtifact::write(m, raw, encoded).wasOk());
			PortableMirArtifact::Metadata decoded;
			MemoryBlock payload;
			expect(PortableMirArtifact::read(encoded, decoded, payload).wasOk());
			expectEquals((int)decoded.parameters.size(), 1);
			if (decoded.parameters.empty())
				return;

			const auto& restored = decoded.parameters.front();
			expectEquals(restored.getId(), p.getId());
			expectEquals(restored.index, p.index);
			expectEquals(String(restored.pageName), String(p.pageName));
			expectEquals(String(restored.subGroupName), String(p.subGroupName));
			expect(restored.min == p.min && restored.max == p.max && restored.defaultValue == p.defaultValue);
			expect(restored.skew == p.skew && restored.interval == p.interval && restored.inverted);
			expect(restored.textConverter == p.textConverter);
			p.index = 1;
			m.parameters.push_back(p);
			expect(PortableMirArtifact::write(m, raw, encoded).failed());
		}

		/** Setup: A finite stream and streams reporting stale, unknown, or oversized lengths.
		 *  Scenario: Snapshot the artifact without trusting a prior filesystem size check.
		 *  Expected: Bounded reads succeed; growing/oversized inputs fail without replacing output.
		 */
		if (shouldRunTest("Bounded artifact input snapshots"))
		{
		auto result = makeFixture();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		MemoryInputStream input(encoded, false);
		MemoryBlock snapshot;

		expect(PortableMirArtifact::readStream(input, snapshot).wasOk());
		expect(snapshot == encoded);

		struct ReportedLengthStream : MemoryInputStream
		{
			ReportedLengthStream(const MemoryBlock& bytes, int64 length)
			    : MemoryInputStream(bytes, false), reported(length)
			{
			}

			int64 getTotalLength() override
			{
				return reported;
			}

			int64 reported;
		};

		ReportedLengthStream growing(encoded, (int64)encoded.getSize() - 1);

		expect(PortableMirArtifact::readStream(growing, snapshot).failed());
		expect(snapshot == encoded);
		ReportedLengthStream oversized(
		    encoded, (int64)(53 + PortableMirArtifact::maxMetadataBytes + PortableMirArtifact::maxCompressedBytes));
		expect(PortableMirArtifact::readStream(oversized, snapshot).failed());
		ReportedLengthStream unknown(encoded, -1);

		expect(PortableMirArtifact::readStream(unknown, snapshot).failed());
		expect(snapshot == encoded);
		}

		if (shouldRunTest("SNOB bounds and integrity checks"))
		{
		auto result = makeFixture();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		PortableMirArtifact::Metadata decoded;
		MemoryBlock restored;
		result = PortableMirArtifact::read(encoded, decoded, restored);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		MemoryBlock oldFormat(encoded);

		static_cast<uint8*>(oldFormat.getData())[4] = 4; // previous metadata layout
		expect(PortableMirArtifact::read(oldFormat, decoded, restored).failed());
		auto unsupported = m;
		unsupported.formatVersion = 4;
		MemoryBlock rejected;
		expect(PortableMirArtifact::write(unsupported, raw, rejected).failed());
		MemoryBlock truncated(encoded.getData(), encoded.getSize() - 1);

		expect(PortableMirArtifact::read(truncated, decoded, restored).failed());
		expect(restored == raw, "A failed read must not replace the previous AST bytes");

		MemoryBlock damaged(encoded);

		static_cast<uint8*>(damaged.getData())[damaged.getSize() - 1] ^= 0x01;
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<uint8*>(damaged.getData())[8] = 0xff; // metadata length
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<uint8*>(damaged.getData())[16] = 0xff; // uncompressed size
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<uint8*>(damaged.getData())[4] = 3; // unsupported artifact version
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());
		}
	}
};

} // namespace mir_runtime
} // namespace snex
