"""M0 CLI smoke tests. Uses the unchanged full playground only for v1 export."""

import hashlib
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

PLAYGROUND = Path(__file__).resolve().parents[1] / "snex_playground"
sys.path.insert(0, str(PLAYGROUND))
from buildandtest import portable_executable

DIRECTORY = Path(__file__).resolve().parent
if sys.platform == "darwin":
    RUNNER = DIRECTORY / "Builds/MacOSX/build/Debug/snex_minimal_runner"
else:
    RUNNER = DIRECTORY / "Builds/VisualStudio2026/x64/Debug/ConsoleApp/snex_minimal_runner.exe"


def without_native_nodes(artifact):
    """Remove trusted host-node requirements, retaining actual MIR imports.

    This is a valid v1 envelope with a recomputed checksum, so rejection must
    come from missing native imports rather than framing or integrity checks.
    """
    metadata_size = struct.unpack_from("<I", artifact, 8)[0]
    metadata = artifact[52:52 + metadata_size]
    offset = 16

    def read_count():
        nonlocal offset
        count = struct.unpack_from("<H", metadata, offset)[0]
        offset += 2
        return count

    def skip_string():
        nonlocal offset
        size = read_count()
        offset += size

    skip_string()  # Source hash.
    for _ in range(2):  # Optimizations and libraries.
        for _ in range(read_count()):
            skip_string()
    for _ in range(read_count()):  # Callables.
        skip_string()
        skip_string()
    start = offset
    count = read_count()
    assert count > 0, "Native smoke artifact must contain a node requirement"
    for _ in range(count):
        skip_string()
        offset += 8
    metadata = metadata[:start] + b"\0\0" + metadata[offset:]
    payload = metadata + artifact[52 + metadata_size:]
    prefix = bytearray(artifact[:20])
    struct.pack_into("<I", prefix, 8, len(metadata))
    return bytes(prefix) + hashlib.sha256(payload).digest() + payload


class MinimalRunnerTests(unittest.TestCase):
    lowering = False
    @classmethod
    def setUpClass(cls):
        cls.exporter = portable_executable(None)
        if cls.exporter is None or not cls.exporter.is_file() or not RUNNER.is_file():
            raise RuntimeError("Build the full playground and minimal runner before testing")

    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="smoke with-spaces-", dir=DIRECTORY)
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)

    def export(self, source):
        self.source = self.root / "source with spaces.snex"
        self.source.write_text(source, encoding="ascii")
        target = self.root / "artifact with spaces.snob"
        result = subprocess.run(
            [str(self.exporter), "--compile", f"--input:{self.source}",
             f"--output:{target}", f"--lowering-output:{target.with_suffix('.m1')}", "--O:NoDebugCalls"],
            cwd=self.root, capture_output=True, text=True, timeout=120,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertTrue(target.is_file())
        return target

    def replay(self, target, *options, status=0, message=None):
        lowering = [f"--lowering-input:{target.with_suffix('.m1')}"] if self.lowering else []
        result = subprocess.run(
            [str(RUNNER), "--run", f"--file:{target}", *options, *lowering],
            cwd=self.root, capture_output=True, text=True, timeout=120,
        )
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, status, output)
        self.assertNotIn("JUCE Assertion failure", output)
        self.assertNotIn("Leaked objects detected", output)
        if message:
            self.assertIn(message, output)
        return output

    def test_paths_negative_argument_and_source_hash(self):
        target = self.export("int test(int x) { return x; }")
        self.replay(target, "--args:-12", f"--source:{self.source}", message="Result: -12")
        self.source.write_text("changed", encoding="ascii")
        self.replay(target, "--args:-12", f"--source:{self.source}", status=1, message="source hash mismatch")

    def test_zero_arguments_and_explicit_entry(self):
        target = self.export("int test() { return 12; } int main(int x) { return test() + x; }")
        self.replay(target, message="Result: 12")
        self.replay(target, "--entry:main", "--args:3", message="Result: 15")
        self.replay(target, "--entry:missing", status=1, message="Cannot find SNOB entry")

    def test_mixed_scalar_dispatch(self):
        target = self.export("double test(int x, float y, double z) { return (double)x + (double)y + z; }")
        self.replay(target, "--args:-2,1.5f,4.0", message="Result: 3.5")
        self.replay(target, "--args:2,1.5f", status=2, message="argument count")
        self.replay(target, "--args:2,1.5,4.0", status=2, message="argument type")
        self.replay(target, "--args:2bad,1.5f,4.0", status=2, message="argument type")

    def test_void_entry(self):
        target = self.export("void test(int x) {}")
        self.replay(target, "--args:1", message="test() executed OK")

    def test_channel_contract(self):
        target = self.export("int test() { return 7; }")
        self.replay(target, "--channels:2", message="Result: 7")
        self.replay(target, "--channels:1", status=1, message="channel capacity mismatch")
        self.replay(target, "--channels:bad", status=2, message="Invalid channel capacity")

    def test_corruption_and_truncation(self):
        target = self.export("int test() { return 7; }")
        original = target.read_bytes()
        corrupted = bytearray(original)
        corrupted[-1] ^= 1
        target.write_bytes(corrupted)
        self.replay(target, status=1, message="checksum mismatch")
        target.write_bytes(original[:12])
        self.replay(target, status=1, message="Truncated SNOB header")
        target.write_bytes(original[:-1])
        self.replay(target, status=1, message="Invalid SNOB payload lengths")

    def test_native_node_and_missing_import(self):
        target = self.export(
            "#include <core>\ncore::peak peak; float test(float x) { peak.reset(); return x; }"
        )
        self.replay(target, "--args:-1.5f", message="Result: -1.5")
        target.write_bytes(without_native_nodes(target.read_bytes()))
        self.replay(target, "--args:-1.5f", status=1, message="Missing SNOB native import")

    def test_cli_errors(self):
        target = self.export("int test() { return 7; }")
        self.replay(target, "--unknown:value", status=2, message="Unknown option")
        self.replay(target, "--entry:test", "--entry:main", status=2, message="repeated option")
        self.replay(self.root / "missing.snob", status=2, message="Cannot read artifact")


class SharedLoweringRunnerTests(MinimalRunnerTests):
    """Run the same behavioral and rejection checks through shared Pass 2 + scanner."""
    lowering = True


if __name__ == "__main__":
    unittest.main()
