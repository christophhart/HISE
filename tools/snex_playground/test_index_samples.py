"""Tests for the development-time MIR sampler's constrained parameterization."""

import hashlib
import json
import tempfile
from pathlib import Path
import unittest

from sample_index_mir import (canonical, discover_parameter, substitute, matrix, source_for,
                              emit_runtime_catalog, runtime_catalog_records, reference_source_for,
                              generate, portable_executable)


class IndexSamplingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Never depend on MIR left behind by a previous compiler or local experiment.
        # The independent baseline and probes come from the executable being verified.
        cls.temporary = tempfile.TemporaryDirectory(prefix="verify-index-")
        cls.addClassCleanup(cls.temporary.cleanup)
        cls.directory = Path(cls.temporary.name)
        cls.executable = portable_executable(None)
        if cls.executable is None or not cls.executable.is_file():
            raise RuntimeError("Build the full playground through buildandtest.py first")
        report = generate(cls.executable.resolve(), cls.directory)
        if (report["sampled"] != 126 or report["verified_templates"] != 126
                or report["sampling_failures"] or report["parameterization_failures"]):
            raise RuntimeError("Index MIR regeneration failed: " + json.dumps(report))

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
        catalog = json.loads((directory / "catalog.json").read_text(encoding="ascii"))
        report = json.loads((directory / "sampling_report.json").read_text(encoding="ascii"))
        self.assertEqual(catalog["optimizations"], ["Inlining"])
        self.assertEqual(report["sampled"], 126)
        self.assertEqual(report["verified_templates"], 126)
        self.assertEqual(report["sampling_failures"], {})
        self.assertEqual(report["parameterization_failures"], {})
        self.assertEqual(set(catalog["entries"]), {case.key for case in matrix()})
        for case in matrix():
            with self.subTest(case=case.key):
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
                self.assertEqual(substitute(text, entry["parameters"]), canonical(raw))
                if case.aggregate:
                    reference = directory / "sources" / (case.key + "_reference.snex")
                    self.assertEqual(reference.read_text(encoding="ascii"), reference_source_for(case))
                    self.assertIn("%FRAME_BYTES%", text)
                    self.assertIn("%ELEMENT_SIZE%", text)
                    self.assertNotIn("return_block", text)

    def test_embedded_catalog_is_reproducible_and_namespaced(self):
        root = Path(__file__).resolve().parent
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / "catalog.cpp"
            emit_runtime_catalog(self.directory, output, self.executable)
            actual = output.read_text(encoding="ascii")
        expected = root.parents[1] / "hi_snex" / "snex_mir" / "snex_MirIndexCatalog.cpp"
        self.assertEqual(actual, expected.read_text(encoding="ascii"))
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
        self.assertEqual(report["total_bytes"], min(row["total_bytes"] for row in report["candidates"]))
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
