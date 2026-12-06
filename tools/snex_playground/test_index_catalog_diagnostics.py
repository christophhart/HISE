"""Focused tests for catalog mismatch classification, decoding and evidence retention."""

import copy
import json
import subprocess
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from buildandtest import portable_executable
from index_catalog_diagnostics import compare_catalogs, decode_catalog, parse_catalog, preserve_failure


CATALOG = '''inline static const unsigned char indexDictionary[] = {1,2,};
static constexpr unsigned int indexDictionarySize = 2;
inline static const unsigned char indexCompressedData[] = {3,4,};
inline static const IndexCatalogEntry indexCatalog[] = {
    {"wrapped_test", "Math_fmod_ddd", 0, 2, 4},
};
'''


class CatalogDiagnosticTests(unittest.TestCase):
    def setUp(self):
        self.expected = parse_catalog(CATALOG)
        self.actual = copy.deepcopy(self.expected)
        self.metadata = {"optimizations": ["Inlining"], "entries": {
            "wrapped_test": {"parameters": {"ELEMENT_SIZE": 4}, "template_sha256": "old"}}}
        self.actual_metadata = copy.deepcopy(self.metadata)
        self.expected_mir = {"wrapped_test": "ret\n"}
        self.actual_mir = dict(self.expected_mir)

    def compare(self, text=CATALOG):
        return compare_catalogs(CATALOG, text, self.metadata, self.actual_metadata,
                                self.expected, self.actual, self.expected_mir, self.actual_mir)

    def test_exact_match(self):
        self.assertEqual(self.compare()["stage"], "identical")

    def test_configuration_before_mir(self):
        self.actual_metadata["entries"]["wrapped_test"]["parameters"]["ELEMENT_SIZE"] = 8
        self.actual_mir["wrapped_test"] = "changed\n"
        report = self.compare()
        self.assertEqual(report["stage"], "metadata")
        self.assertEqual(report["helper"], "wrapped_test")
        self.assertIn("ELEMENT_SIZE", report["diff"])

    def test_import_metadata_before_mir(self):
        self.actual["entries"][0]["imports"] = "Math_sin_dd"
        self.assertEqual(self.compare()["stage"], "metadata")

    def test_hash_difference_does_not_hide_mir_difference(self):
        self.actual_metadata["entries"]["wrapped_test"]["template_sha256"] = "new"
        self.actual_mir["wrapped_test"] = "ret 1\n"
        self.actual["dictionary"] = b"different"
        report = self.compare()
        self.assertEqual(report["stage"], "decoded-mir")
        self.assertEqual(report["helper"], "wrapped_test")
        self.assertIn("+ret 1", report["diff"])

    def test_dictionary_before_frames(self):
        self.actual["dictionary"] = b"different"
        self.actual["entries"][0]["frame"] = b"different frame"
        report = self.compare()
        self.assertEqual(report["stage"], "dictionary")
        self.assertIn("first differing byte", report["detail"])
        self.assertIn("sha256=", report["detail"])

    def test_compressed_frame(self):
        self.actual["entries"][0]["frame"] = b"different frame"
        report = self.compare()
        self.assertEqual(report["stage"], "compressed-bytes")
        self.assertEqual(report["helper"], "wrapped_test")

    def test_formatting_does_not_pass_equality(self):
        text = CATALOG.replace('{"wrapped_test",', '{ "wrapped_test",')
        self.assertEqual(parse_catalog(text), self.expected)
        self.assertEqual(self.compare(text)["stage"], "formatting")

    def test_reject_invalid_extent(self):
        with self.assertRaisesRegex(ValueError, "extent"):
            parse_catalog(CATALOG.replace(', 0, 2, 4}', ', 0, 20, 4}'))

    def test_names_and_record_order(self):
        self.actual["entries"][0]["key"] = "other"
        self.assertEqual(self.compare()["stage"], "metadata")

    def test_bounded_text_diff(self):
        self.actual_mir["wrapped_test"] = "changed line\n" * 1000
        self.assertLessEqual(len(self.compare()["diff"].splitlines()), 41)

    def test_preserve_complete_and_unique_evidence(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary) / "input"
            directory.mkdir()
            (directory / "catalog.json").write_text("{}")
            (directory / "raw").mkdir()
            (directory / "raw/test.mir").write_text("ret\n")
            root = Path(temporary) / "failures"
            first = preserve_failure(directory, "first mismatch", root)
            second = preserve_failure(directory, "second mismatch", root)
            self.assertNotEqual(first, second)
            self.assertEqual((first / "raw/test.mir").read_text(), "ret\n")
            self.assertEqual((first / "failure.txt").read_text(), "first mismatch")
            self.assertTrue((second / "catalog.json").is_file())

    def test_failed_sampler_keeps_artifacts_without_dumping_arrays(self):
        from test_index_samples import IndexSamplingTests

        root = Path(__file__).resolve().parents[2]
        embedded = (root / "hi_snex/snex_mir/snex_MirIndexCatalog.cpp").read_text(encoding="ascii")
        metadata = json.loads((root / "tools/snex_playground/index_samples/generated/catalog.json").read_text())
        executable = portable_executable(None)
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary) / "inputs"
            directory.mkdir()
            (directory / "catalog.json").write_text(json.dumps(metadata))
            (directory / "raw").mkdir()
            (directory / "raw/sample.mir").write_text("ret\n")
            test = IndexSamplingTests("test_embedded_catalog_is_reproducible_and_namespaced")
            test.directory, test.executable = directory, executable
            test.expected_text = embedded.replace("Copyright 2026", "Copyright 2025")
            test.expected_metadata = metadata
            (directory / "embedded-catalog.cpp").write_text(test.expected_text)
            failure_root = Path(temporary) / "failures"
            # Avoid resampling the matrix: only candidate emission is replaced. Parsing,
            # both bundled-Zstd decodes, classification and evidence retention are real.
            with patch("test_index_samples.emit_runtime_catalog",
                       side_effect=lambda source, target, exe: target.write_text(embedded)), patch(
                           "test_index_samples.preserve_failure",
                           side_effect=lambda source, message: preserve_failure(source, message, failure_root)):
                with self.assertRaisesRegex(AssertionError, r"\[formatting\]") as error:
                    test.test_embedded_catalog_is_reproducible_and_namespaced()
            self.assertLess(len(str(error.exception)), 2500)
            self.assertIn("Failure artifacts:", str(error.exception))
            saved = next(failure_root.iterdir())
            self.assertEqual(json.loads((saved / "diagnosis.json").read_text())["stage"], "formatting")
            for path in ("embedded-catalog.cpp", "candidate-catalog.cpp", "catalog.json", "raw/sample.mir",
                         "embedded/decoded.json", "candidate/decoded.json", "failure.txt"):
                self.assertTrue((saved / path).is_file(), path)

    def test_packaging_reuses_embedded_dictionary_for_changed_samples(self):
        root = Path(__file__).resolve().parents[2]
        embedded = parse_catalog((root / "hi_snex/snex_mir/snex_MirIndexCatalog.cpp").read_text(encoding="ascii"))
        executable = portable_executable(None)
        self.assertTrue(executable is not None and executable.is_file(), "Build the full playground first")
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            for i, samples in enumerate((["ret\n"], ["changed sample\n", "another changed helper\n"])):
                source, output = directory / "input.json", directory / "packed.json"
                source.write_text(json.dumps({"fragments": samples}), encoding="ascii")
                result = subprocess.run([str(executable.resolve()), "--pack-index-catalog", f"--input:{source}",
                                         f"--output:{output}"], capture_output=True, text=True, timeout=120)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                packed = json.loads(output.read_text(encoding="ascii"))
                self.assertEqual(packed["dictionary_source"], "embedded")
                self.assertEqual(bytes.fromhex(packed["dictionary"]), embedded["dictionary"])
                self.assertEqual(len(packed["frames"]), len(samples))
                catalog = {"dictionary": embedded["dictionary"], "entries": [
                    {"key": "helper_" + str(n), "frame": bytes.fromhex(frame), "raw_size": len(text)}
                    for n, (frame, text) in enumerate(zip(packed["frames"], samples))]}
                decoded = decode_catalog(catalog, executable, directory / str(i))
                self.assertEqual(list(decoded.values()), samples)

    def test_bundled_decoder_round_trip_and_size_rejection(self):
        root = Path(__file__).resolve().parents[2]
        catalog = parse_catalog((root / "hi_snex/snex_mir/snex_MirIndexCatalog.cpp").read_text(encoding="ascii"))
        executable = portable_executable(None)
        self.assertTrue(executable is not None and executable.is_file(), "Build the full playground first")
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            fragments = decode_catalog(catalog, executable, directory / "valid")
            self.assertEqual(len(fragments), 126)
            for key, text in fragments.items():
                self.assertIn(".snex_index_%HELPER_ID%_", text)
                self.assertEqual((directory / "valid" / (key + ".mir")).read_text(encoding="ascii"), text)
            catalog["entries"][0]["raw_size"] += 1
            with self.assertRaisesRegex(RuntimeError, "size mismatch"):
                decode_catalog(catalog, executable, directory / "invalid")


if __name__ == "__main__":
    unittest.main()
