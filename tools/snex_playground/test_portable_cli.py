"""Portable CLI regressions. Build the playground before running this file."""

import subprocess
import tempfile
import unittest
from pathlib import Path

from buildandtest import portable_executable


class PortableCliTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.executable = portable_executable(None)
        if cls.executable is None or not cls.executable.is_file():
            raise unittest.SkipTest("Build the playground first")

    def compile_and_run(self, source, arguments, entry=None):
        # Spaces and hyphens exercise JUCE's reconstructed command-line quoting
        # and the UUID-suffixed temporary filenames used by portable export.
        with tempfile.TemporaryDirectory(prefix="snex portable-cli-") as directory:
            root = Path(directory)
            input_file = root / "source with spaces.snex"
            artifact = root / "output with spaces.snob.tmp-0123456789abcdef"
            input_file.write_text(source, encoding="ascii")
            exported = subprocess.run(
                [str(self.executable), "--compile", f"--input:{input_file}",
                 f"--output:{artifact}", "--O:NoDebugCalls"],
                cwd=root, capture_output=True, text=True, timeout=120,
            )
            output = exported.stdout + exported.stderr
            self.assertEqual(exported.returncode, 0, output)
            self.assertTrue(artifact.is_file(), output)

            # The batch workflow renames the temporary output before replay.
            target = root / "artifact with spaces.snob"
            artifact.replace(target)
            command = [str(self.executable), "--run", f"--file:{target}",
                       f"--source:{input_file}", f"--args:{arguments}"]
            if entry is not None:
                command.append(f"--entry:{entry}")
            replayed = subprocess.run(command, cwd=root, capture_output=True,
                                      text=True, timeout=120)
            output = replayed.stdout + replayed.stderr
            self.assertEqual(replayed.returncode, 0, output)
            self.assertNotIn("JUCE Assertion failure", output)
            self.assertNotIn("Leaked objects detected", output)
            return output

    def test_dump_index_without_portable_export(self):
        with tempfile.TemporaryDirectory(prefix="dump with-spaces-") as directory:
            source = Path(directory) / "index.snex"
            source.write_text("using Element = span<float, 13>; using Buffer = span<Element, 197>; "
                              "using Index = index::wrapped<151, false>; "
                              "Element& sample(Buffer& buffer, Index& index) { return buffer[index]; }",
                              encoding="ascii")
            output_file = Path(directory) / "helper with spaces.mir"
            result = subprocess.run(
                [str(self.executable), "--dump-mir", f"--input:{source}",
                 f"--output:{output_file}"], capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertNotIn("JUCE Assertion failure", result.stdout + result.stderr)
            text = output_file.read_text(encoding="ascii")
            self.assertIn("sample_ppp:", text)
            self.assertIn("endmodule", text)
            self.assertIn("Math_wrap_iii", text)
            self.assertNotIn("PAST", text)

    def test_paths_and_negative_integer(self):
        output = self.compile_and_run("int test(int x) { return x; }", "-12")
        self.assertRegex(output, r"(?m)^Result:\s*-12\s*$")

    def test_negative_float(self):
        output = self.compile_and_run("float test(float x) { return x; }", "-1.5f")
        self.assertRegex(output, r"(?m)^Result:\s*-1\.5f?\s*$")

    def test_zero_arguments(self):
        output = self.compile_and_run("int test() { return 7; }", "")
        self.assertRegex(output, r"(?m)^Result:\s*7\s*$")

    def test_explicit_entry_overrides_helper(self):
        output = self.compile_and_run(
            "int test() { return 12; } int main(int x) { return test() + x; }",
            "3", entry="main",
        )
        self.assertRegex(output, r"(?m)^Result:\s*15\s*$")


if __name__ == "__main__":
    unittest.main()
