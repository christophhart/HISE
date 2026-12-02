namespace snex::mir_runtime
{

class PortableMirArtifactTests : public juce::UnitTest
{
public:
	PortableMirArtifactTests() : UnitTest("Portable MIR artifact codec", "snex") {}

	void runTest() override
	{
		/** Setup: A sample payload with every metadata category populated.
		 *  Scenario: Round trip and mutate the encoded artifact.
		 *  Expected: Exact metadata and payload survive; corrupt, oversized, and truncated files fail.
		 */
		beginTest("SNOB header and zstd round trip");
		expectEquals(PortableMirArtifact::hashSource("abc"),
			juce::String("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
		PortableMirArtifact::Metadata m;
		m.sourceHash = PortableMirArtifact::hashSource("int test(int x) { return x; }");
		m.optimizations = { "ConstantFolding", "NoDebugCalls" };
		m.includedLibraries = { "math", "core" };
		m.callables.push_back({ "Host::next", "double(int)" });
		m.nodes.push_back({ "core::gain<1>", 64, 16 });
		m.nativeImports.add("core_gain_1__reset_v");
		m.functions.push_back({ "test", "int(int)", "test_ii" });
		m.rootDataLayout.append("layout", 6);
		m.numChannels = 2;

		juce::MemoryBlock raw("binary MIR bytes", 16), encoded;
		const auto result = PortableMirArtifact::write(m, raw, encoded);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;

		PortableMirArtifact::Metadata decoded;
		juce::MemoryBlock restored;
		auto read = PortableMirArtifact::read(encoded, decoded, restored);
		expect(read.wasOk(), read.getErrorMessage());
		if (read.failed()) return;
		expect(restored == raw);
		expectEquals(decoded.sourceHash, m.sourceHash);
		expectEquals<juce::int64>(decoded.numChannels, 2);
		expectEquals(decoded.optimizations.joinIntoString(","), m.optimizations.joinIntoString(","));
		expectEquals(decoded.includedLibraries.joinIntoString(","), m.includedLibraries.joinIntoString(","));
		expectEquals(decoded.callables[0].id, m.callables[0].id);
		expectEquals(decoded.callables[0].signature, m.callables[0].signature);
		expectEquals(decoded.nodes[0].id, m.nodes[0].id);
		expectEquals<juce::int64>(decoded.nodes[0].size, m.nodes[0].size);
		expectEquals(decoded.nativeImports[0], m.nativeImports[0]);
		expectEquals(decoded.functions[0].signature, m.functions[0].signature);
		expect(decoded.rootDataLayout == m.rootDataLayout);

		beginTest("SNOB bounds and integrity checks");
		juce::MemoryBlock truncated(encoded.getData(), encoded.getSize() - 1);
		expect(PortableMirArtifact::read(truncated, decoded, restored).failed());
		expect(restored == raw, "A failed read must not replace the previous MIR bytes");

		juce::MemoryBlock damaged(encoded);
		static_cast<juce::uint8*>(damaged.getData())[damaged.getSize() - 1] ^= 0x01;
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<juce::uint8*>(damaged.getData())[8] = 0xff; // metadata length
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<juce::uint8*>(damaged.getData())[16] = 0xff; // uncompressed size
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());

		damaged = encoded;
		static_cast<juce::uint8*>(damaged.getData())[4] = 2; // unsupported artifact version
		expect(PortableMirArtifact::read(damaged, decoded, restored).failed());
	}
};

static PortableMirArtifactTests portableMirArtifactTests;

} // namespace snex::mir_runtime
