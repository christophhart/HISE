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

class ArtifactTests : public jit::FilterableUnitTest
{
public:
	ArtifactTests() : FilterableUnitTest("snob_artifact", "snex_snob") {}

	void runTest() override
	{
		/** Setup: A sample payload with every metadata category populated.
		 *  Scenario: Round trip and mutate the encoded artifact.
		 *  Expected: Exact metadata and payload survive; corrupt, oversized, and truncated files fail.
		 */
		Artifact::Metadata m;
		MemoryBlock raw, encoded;
		auto makeFixture = [&]()
		{
			m = {};
			encoded.reset();
			const String source = "int test(int x) { return x; }";
			m.sourceHash = Artifact::hashSource(source);
			m.optimizations = {"ConstantFolding", "NoDebugCalls"};
			m.includedLibraries = {"math", "core"};
			m.functions.push_back({"test", "i64(i64)", "int(int)", "test_ii"});
			m.numChannels = 2;
			raw = MemoryBlock(source.toRawUTF8(), source.getNumBytesAsUTF8());
			return Artifact::write(m, raw, encoded);
		};

		if (shouldRunTest("SNOB header and zstd round trip"))
		{
		expectEquals(Artifact::hashSource("abc"),
		             String("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
		auto result = makeFixture();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;

		Artifact::Metadata decoded;
		MemoryBlock restored;
		auto read = Artifact::read(encoded, decoded, restored);

		expect(read.wasOk(), read.getErrorMessage());
		if (read.failed())
			return;
		expect(restored == raw);
		expectEquals((int)decoded.formatVersion, (int)Artifact::FormatVersion);
		expectEquals(decoded.sourceHash, m.sourceHash);
		expectEquals<int64>(decoded.numChannels, 2);
		expectEquals(decoded.optimizations.joinIntoString(","), m.optimizations.joinIntoString(","));
		expectEquals(decoded.includedLibraries.joinIntoString(","), m.includedLibraries.joinIntoString(","));
		expect(decoded.functions[0].mirSignature.isEmpty() && decoded.functions[0].mirName.isEmpty());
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
			m.parameterUnits.add("gain");
			m.parameterEnums["GainNode"].add("Level");
			m.parameterEnums[""].add("Main");
			m.parameters.push_back(p);
			expect(Artifact::write(m, raw, encoded).wasOk());
			Artifact::Metadata decoded;
			MemoryBlock payload;
			expect(Artifact::read(encoded, decoded, payload).wasOk());
			expectEquals((int)decoded.parameters.size(), 1);
			if (decoded.parameters.empty())
				return;

			expect(decoded.parameterUnits == m.parameterUnits);
			expect(decoded.parameterEnums == m.parameterEnums);
			const auto enums = decoded.toJSON()["parameterEnums"];
			expect(enums["GainNode"][0].toString() == "Level" && enums["global"][0].toString() == "Main");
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
			expect(Artifact::write(m, raw, encoded).failed());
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

		expect(Artifact::readStream(input, snapshot).wasOk());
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

		expect(Artifact::readStream(growing, snapshot).failed());
		expect(snapshot == encoded);
		ReportedLengthStream oversized(
		    encoded, (int64)(53 + Artifact::maxMetadataBytes + Artifact::maxCompressedBytes));
		expect(Artifact::readStream(oversized, snapshot).failed());
		ReportedLengthStream unknown(encoded, -1);

		expect(Artifact::readStream(unknown, snapshot).failed());
		expect(snapshot == encoded);
		}

		if (shouldRunTest("SNOB bounds and integrity checks"))
		{
		auto result = makeFixture();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		Artifact::Metadata decoded;
		MemoryBlock restored;
		result = Artifact::read(encoded, decoded, restored);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		MemoryBlock oldFormat(encoded);

		MemoryBlock rejected;
		for (auto version : { 7, 8 })
		{
			static_cast<uint8*>(oldFormat.getData())[4] = (uint8)version;
			expect(Artifact::read(oldFormat, decoded, restored).failed());
			auto unsupported = m;
			unsupported.formatVersion = (uint16)version;
			expect(Artifact::write(unsupported, raw, rejected).failed());
		}
		MemoryBlock truncated(encoded.getData(), encoded.getSize() - 1);

		expect(Artifact::read(truncated, decoded, restored).failed());
		expect(restored == raw, "A failed read must not replace the previous source bytes");

		MemoryBlock damaged(encoded);

		static_cast<uint8*>(damaged.getData())[damaged.getSize() - 1] ^= 0x01;
		expect(Artifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<uint8*>(damaged.getData())[8] = 0xff; // metadata length
		expect(Artifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<uint8*>(damaged.getData())[16] = 0xff; // uncompressed size
		expect(Artifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<uint8*>(damaged.getData())[4] = 3; // unsupported artifact version
		expect(Artifact::read(damaged, decoded, restored).failed());
		}
	}
};

} // namespace snob
} // namespace snex
