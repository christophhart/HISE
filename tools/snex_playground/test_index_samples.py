"""Tests for the development-time MIR sampler's constrained parameterization."""

from contextlib import contextmanager
import hashlib
import json
import platform
import tempfile
from pathlib import Path
import unittest

from sample_index_mir import (canonical, normalise_sample_label, discover_parameter, substitute, matrix, source_for,
                              emit_runtime_catalog, runtime_catalog_records, reference_source_for,
                              generate, portable_executable)
from index_catalog_diagnostics import parse_catalog, decode_catalog, compare_catalogs, preserve_failure


class IndexSamplingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Never depend on MIR left behind by a previous compiler or local experiment.
        # The independent baseline and probes come from the executable being verified.
        cls.temporary = tempfile.TemporaryDirectory(prefix="verify-index-")
        cls.addClassCleanup(cls.temporary.cleanup)
        cls.directory = Path(cls.temporary.name)
        cls.executable = portable_executable(None)
        root = Path(__file__).resolve().parent
        try:
            if cls.executable is None or not cls.executable.is_file():
                raise RuntimeError("Build the full playground through buildandtest.py first")
            cls.expected_text = (root.parents[1] / "hi_snex/snex_mir/snex_MirIndexCatalog.cpp").read_text(
                encoding="ascii")
            cls.expected_metadata = json.loads((root / "index_samples/generated/catalog.json").read_text(
                encoding="ascii"))
            (cls.directory / "embedded-catalog.cpp").write_text(cls.expected_text, encoding="ascii")
            (cls.directory / "embedded-catalog.json").write_text(json.dumps(cls.expected_metadata, indent=2),
                                                               encoding="ascii")
            (cls.directory / "environment.json").write_text(json.dumps({
                "platform": platform.platform(), "python": platform.python_version(),
                "executable": str(cls.executable.resolve())}, indent=2), encoding="ascii")
            report = generate(cls.executable.resolve(), cls.directory)
            if (report["sampled"] != 126 or report["verified_templates"] != 126
                    or report["sampling_failures"] or report["parameterization_failures"]):
                raise RuntimeError("Index MIR regeneration failed: " + json.dumps(report))
        except Exception as error:
            saved = preserve_failure(cls.directory, str(error))
            raise RuntimeError(f"{error}\nFailure artifacts: {saved}") from error

    @contextmanager
    def keep_failure_artifacts(self):
        try:
            yield
        except Exception as error:
            saved = getattr(self, "saved_failure", None)
            if saved is None:
                saved = self.saved_failure = preserve_failure(self.directory, str(error))
            raise AssertionError(f"{error}\nFailure artifacts: {saved}") from error

    def test_full_portable_getfrom_matrix(self):
        cases = matrix()
        self.assertEqual(len(cases), 126)
        self.assertEqual(len({case.key for case in cases}), 126)
        self.assertEqual(len({case.shape for case in cases}), 13)
        self.assertEqual({case.policy for case in cases}, {"wrapped", "clamped"})
        for case in cases:
            self.assertFalse(case.object_kind == "dyn" and case.bounds == "static")
            self.assertTrue(case.key.endswith("_false"))
            self.assertNotIn("looped", source_for(case))
            self.assertNotIn(", true>", source_for(case))

    def test_pointer_and_interpolation_source_contracts(self):
        for case in matrix():
            source = source_for(case)
            if case.aggregate:
                self.assertIn(f"using Element = span<{case.precision}, 13>;", source)
                self.assertIn("void sample(Element& output,", source)
                self.assertIn("index.getInterpolated(", source)
                self.assertEqual(case.return_label, "sample_vppp")
                self.assertIn("buffer[index]", reference_source_for(case))
            elif case.interpolated:
                self.assertIn(f"using Element = {case.precision};", source)
                self.assertIn("Element sample(", source)
                self.assertIn(case.return_label, ("sample_fpp", "sample_dpp"))
            else:
                self.assertIn("Element& sample(", source)
                self.assertEqual(case.return_label, "sample_ppp")
            if case.object_kind == "dyn":
                self.assertIn("dyn<Element>& buffer", source)
                self.assertIn("<0, false>", source)

    def test_generated_catalog_integrity_and_inline_expansion(self):
        directory = self.directory
        with self.keep_failure_artifacts():
            catalog = json.loads((directory / "catalog.json").read_text(encoding="ascii"))
            report = json.loads((directory / "sampling_report.json").read_text(encoding="ascii"))
            self.assertEqual(catalog["optimizations"], ["Inlining"])
            self.assertEqual(report["sampled"], 126)
            self.assertEqual(report["verified_templates"], 126)
            self.assertEqual(report["sampling_failures"], {})
            self.assertEqual(report["parameterization_failures"], {})
            self.assertEqual(set(catalog["entries"]), {case.key for case in matrix()})
        for case in matrix():
            with self.subTest(case=case.key), self.keep_failure_artifacts():
                entry = catalog["entries"][case.key]
                source = (directory / "sources" / (case.key + ".snex")).read_bytes()
                template = (directory / entry["template"]).read_bytes()
                self.assertEqual(source.decode("ascii"), source_for(case))
                self.assertEqual(hashlib.sha256(source).hexdigest(), entry["source_sha256"])
                self.assertEqual(hashlib.sha256(template).hexdigest(), entry["template_sha256"])
                text = template.decode("ascii")
                for name in ("wrap_", "fmod_iii", "min_", "max_", "range_"):
                    self.assertNotIn("import Math_" + name, text)
                raw = (directory / "raw" / (case.key + ".mir")).read_text(encoding="ascii")
                self.assertEqual(substitute(text, entry["parameters"]),
                                 canonical(normalise_sample_label(raw, case.return_label)))
                if case.aggregate:
                    reference = directory / "sources" / (case.key + "_reference.snex")
                    self.assertEqual(reference.read_text(encoding="ascii"), reference_source_for(case))
                    self.assertIn("%FRAME_BYTES%", text)
                    self.assertIn("%ELEMENT_SIZE%", text)
                    self.assertNotIn("return_block", text)

    def test_embedded_catalog_is_reproducible_and_namespaced(self):
        with self.keep_failure_artifacts():
            output = self.directory / "candidate-catalog.cpp"
            emit_runtime_catalog(self.directory, output, self.executable)
            actual = output.read_text(encoding="ascii")
            if actual != self.expected_text:
                diagnosis = {"stage": "parse", "detail": "Reading embedded/candidate arrays"}
                try:
                    expected_catalog, actual_catalog = parse_catalog(self.expected_text), parse_catalog(actual)
                    metadata = json.loads((self.directory / "catalog.json").read_text(encoding="ascii"))
                    diagnosis = compare_catalogs(self.expected_text, actual, self.expected_metadata, metadata,
                                                 expected_catalog, actual_catalog, None, None)
                    if diagnosis["stage"] == "decode-required":
                        diagnosis = {"stage": "decode", "detail": "Decoding with bundled Zstd"}
                        expected_mir = decode_catalog(expected_catalog, self.executable, self.directory / "embedded")
                        actual_mir = decode_catalog(actual_catalog, self.executable, self.directory / "candidate")
                        diagnosis = compare_catalogs(self.expected_text, actual, self.expected_metadata, metadata,
                                                     expected_catalog, actual_catalog, expected_mir, actual_mir)
                except Exception as error:
                    diagnosis["error"] = str(error)
                (self.directory / "diagnosis.json").write_text(json.dumps(diagnosis, indent=2), encoding="ascii")
                message = f"Index catalog mismatch [{diagnosis['stage']}]"
                if "helper" in diagnosis:
                    message += ": " + diagnosis["helper"]
                message += "\n" + diagnosis["detail"]
                if "error" in diagnosis:
                    message += "\n" + diagnosis["error"]
                if "diff" in diagnosis:
                    message += "\n" + diagnosis["diff"]
                self.fail(message)
            self.assertEqual(actual.count('    {"'), 126)
            self.assertNotIn('R"SNEX_INDEX(', actual)
            self.assertNotIn('local i64:', actual)
            records = runtime_catalog_records(self.directory)
            fragments = "\n".join(record["fragment"] for record in records)
            self.assertNotRegex(fragments, r"\b(?:proto|L)[0-9]+\b")
            for suffix in ("ppp", "fpp", "dpp", "vppp"):
                self.assertIn(".snex_index_%HELPER_ID%_" + suffix, fragments)
            report = json.loads((self.directory / "compression_report.json").read_text())
            self.assertEqual(report["entries"], 126)
            self.assertEqual(report["total_bytes"], report["dictionary_bytes"] + report["compressed_frame_bytes"])
            self.assertEqual(report["dictionary_source"], "embedded")
            dictionary = parse_catalog(self.expected_text)["dictionary"]
            self.assertEqual(report["dictionary_bytes"], len(dictionary))
            self.assertEqual(report["dictionary_sha256"], hashlib.sha256(dictionary).hexdigest())
            self.assertLess(report["total_bytes"], report["uncompressed_bytes"] // 4)
            for record in records:
                self.assertEqual(report["fragment_sha256"][record["key"]],
                                 hashlib.sha256(record["fragment"].encode("ascii")).hexdigest())

    def test_numeric_operand_not_register_or_comment(self):
        base = canonical("local i64:reg64\nmul reg64, reg64, 64 # element 13\n")
        probe = canonical("local i64:reg64\nmul reg64, reg64, 80 # element 17\n")
        self.assertEqual(discover_parameter(base, probe), ("64", "80"))

    def test_reject_structural_or_register_changes(self):
        for probe in ("add reg0, reg0, 80\n", "mul reg1, reg1, 80\n"):
            with self.assertRaises(ValueError):
                discover_parameter("mul reg0, reg0, 64\n", probe)

    def test_reject_sentinel_with_unrelated_occurrence(self):
        with self.assertRaises(ValueError):
            discover_parameter("mov reg0, 64\nmul reg1, reg1, 64\n",
                               "mov reg0, 64\nmul reg1, reg1, 80\n")

    def test_reject_multiple_independent_changes(self):
        with self.assertRaises(ValueError):
            discover_parameter("mov reg0, 151\nmul reg1, reg1, 64\n",
                               "mov reg0, 167\nmul reg1, reg1, 80\n")

    def test_constrained_substitution(self):
        template = "mul reg0, reg0, %ELEMENT_SIZE%\n"
        self.assertEqual(substitute(template, {"ELEMENT_SIZE": 4}), "mul reg0, reg0, 4\n")
        for value in (0, -1, 2**31, "4\nret 0"):
            with self.assertRaises(ValueError):
                substitute(template, {"ELEMENT_SIZE": value})
        with self.assertRaises(ValueError):
            substitute(template, {})


if __name__ == "__main__":
    unittest.main()
