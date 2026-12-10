"""Production shared-input SNOB regressions. Malformed artifacts are validation-only."""

import copy
import hashlib
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

from test_runner import DIRECTORY, RUNNER, portable_executable


class WireReader:
    def __init__(self, data):
        self.data, self.offset = data, 0

    def take(self, count):
        result = self.data[self.offset:self.offset + count]
        if len(result) != count:
            raise ValueError("Truncated test input")
        self.offset += count
        return result

    def integer(self, size):
        return int.from_bytes(self.take(size), "little")

    def text(self, width=2):
        return self.take(self.integer(width)).decode("ascii")


def text(value, width=2):
    data = value.encode("ascii")
    return len(data).to_bytes(width, "little") + data


def read_tree(reader):
    kind = reader.text(4)
    properties = {}
    for _ in range(reader.integer(1)):
        name, tag = reader.text(4), reader.integer(1)
        if tag == 1:
            value = struct.unpack("<q", reader.take(8))[0]
        elif tag == 2:
            value = bool(reader.integer(1))
        elif tag == 3:
            value = struct.unpack("<d", reader.take(8))[0]
        elif tag == 4:
            value = reader.text(4)
        else:
            raise ValueError("Unknown test property tag")
        properties[name] = value
    return {"kind": kind, "props": properties,
            "children": [read_tree(reader) for _ in range(reader.integer(4))]}


def write_tree(tree):
    result = text(tree["kind"], 4) + bytes([len(tree["props"])])
    for name, value in sorted(tree["props"].items()):
        result += text(name, 4)
        if isinstance(value, bool):
            result += b"\x02" + bytes([value])
        elif isinstance(value, int):
            result += b"\x01" + struct.pack("<q", value)
        elif isinstance(value, float):
            result += b"\x03" + struct.pack("<d", value)
        else:
            result += b"\x04" + text(value, 4)
    return result + struct.pack("<I", len(tree["children"])) + b"".join(map(write_tree, tree["children"]))


def find(tree, kind):
    if tree["kind"] == kind:
        return tree
    for child in tree["children"]:
        result = find(child, kind)
        if result is not None:
            return result
    return None


def read_metadata(data):
    reader = WireReader(data)
    result = {key: reader.integer(4) for key in ("channels", "abi", "mir", "pointer")}
    result["hash"] = reader.text()
    for key in ("settings", "libraries", "nodes", "imports"):
        result[key] = [reader.text() for _ in range(reader.integer(2))]
    result["functions"] = [tuple(reader.text() for _ in range(4)) for _ in range(reader.integer(2))]
    result["callbacks"] = [tuple(reader.text() for _ in range(5)) for _ in range(reader.integer(2))]
    assert reader.offset == len(data)
    return result


def write_metadata(metadata):
    result = b"".join(struct.pack("<I", metadata[key]) for key in ("channels", "abi", "mir", "pointer"))
    result += text(metadata["hash"])
    for key in ("settings", "libraries", "nodes", "imports"):
        result += struct.pack("<H", len(metadata[key])) + b"".join(map(text, metadata[key]))
    result += struct.pack("<H", len(metadata["functions"]))
    result += b"".join(b"".join(map(text, function)) for function in metadata["functions"])
    result += struct.pack("<H", len(metadata["callbacks"]))
    return result + b"".join(b"".join(map(text, callback)) for callback in metadata["callbacks"])


def frame(payload, metadata):
    # Standard raw-block Zstd frames need no external Python/system Zstd package.
    compressed = b"\x28\xb5\x2f\xfd\xa0" + struct.pack("<I", len(payload))
    blocks = [payload[i:i + 65536] for i in range(0, len(payload), 65536)] or [b""]
    for i, block in enumerate(blocks):
        compressed += ((len(block) << 3) | (i == len(blocks) - 1)).to_bytes(3, "little") + block
    encoded = write_metadata(metadata)
    checked = encoded + compressed
    return (b"SNOB" + struct.pack("<HHIII", 4, 0, len(encoded), len(compressed), len(payload))
            + hashlib.sha256(checked).digest() + checked)


class PortableV2Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.exporter = portable_executable(None)
        if cls.exporter is None or not cls.exporter.is_file() or not RUNNER.is_file():
            raise RuntimeError("Build the full playground and minimal runner first")

    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="shared snob tests-", dir=DIRECTORY)
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)

    def invoke(self, executable, *arguments, status=0, contains=None):
        result = subprocess.run([str(executable), *arguments], cwd=self.root,
                                capture_output=True, text=True, timeout=120)
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, status, output)
        self.assertNotIn("JUCE Assertion failure", output)
        self.assertNotIn("Leaked objects detected", output)
        if contains:
            self.assertIn(contains, output)
        return output

    def export(self, source, optimizations="NoDebugCalls"):
        source_file, artifact, payload = (self.root / name for name in ("source.h", "program.snob", "input.linp"))
        source_file.write_text(source, encoding="ascii")
        self.invoke(self.exporter, "--compile", f"--input:{source_file}", f"--output:{artifact}",
                    f"--ast-output:{payload}", f"--O:{optimizations}")
        data = artifact.read_bytes()
        size = struct.unpack_from("<I", data, 8)[0]
        metadata = read_metadata(data[52:52 + size])
        raw = payload.read_bytes()
        self.assertEqual(raw[:6], b"LINP\x07\x00")
        reader = WireReader(raw)
        reader.take(6)
        tree = read_tree(reader)
        return artifact, metadata, raw, tree, raw[reader.offset:]

    def reject(self, payload, metadata, contains=None):
        artifact = self.root / "malformed.snob"
        artifact.write_bytes(frame(payload, metadata))
        self.invoke(RUNNER, "--validate", f"--file:{artifact}", status=1, contains=contains)

    def run_source(self, source, arguments, expected, optimizations="NoDebugCalls"):
        artifact, _, _, _, _ = self.export(source, optimizations)
        self.invoke(RUNNER, "--validate", f"--file:{artifact}")
        for executable in (self.exporter, RUNNER):
            output = self.invoke(executable, "--run", f"--file:{artifact}", "--entry:test", f"--args:{arguments}")
            self.assertRegex(output, rf"(?m)^Result:\s*{expected}(?:\.0*)?f?\s*$")

    def test_loops_references_and_methods(self):
        self.run_source("struct S { int v = 2; int add(int x) { v += x; return v; } }; S s; "
                        "int test(int x) { int sum = 0; for (int i = 0; i < x; ++i) "
                        "{ if (i == 2) continue; sum += s.add(i); } return sum; }", "4", "11")

    def test_large_initializers(self):
        self.run_source("span<int, 20000> a = { 7 }; int test(int x) { return a[19999] + x; }", "5", "12")

    def test_repeated_constant_snapshots(self):
        self.run_source("span<double,4> a = {(double)1, (double)2, (double)3, (double)4}; "
                        "int test(int x) { return (int)a[x]; }", "2", "3")

    def test_native_root_names_are_not_numbered(self):
        self.run_source("#include <core>\ncore::peak first; core::gain<1> second; "
                        "int test(int x) { first.reset(); second.reset(); return x + 1; }", "12", "13")

    def test_native_dsp_and_reference_output(self):
        self.run_source("#include <core>\ncore::peak peak; "
                        "int test(int x) { span<float,2> frame = {0.25f,-0.75f}; "
                        "peak.processFrame(frame); double value = 0.0; peak.handleModulation(value); "
                        "return (int)(value * 100.0); }", "0", "75")

    def test_catalog_index_lowering(self):
        self.run_source("span<float,4> a = {1.f,2.f,3.f,4.f}; "
                        "int test(int x) { index::wrapped<4,false> i(x); return (int)a[i]; }",
                        "5", "2", "NoDebugCalls,Inlining")


    def test_unsupported_index_exports_fail_closed(self):
        sources = [
            "span<int,4> a = {1}; int test(int x) { index::unsafe<4,false> i(x); return a[i]; }",
            "span<int,4> a = {1}; int test(int x) { index::wrapped<4,true> i(x); return a[i]; }",
        ]
        for source in sources:
            source_file, artifact = self.root / "rejected.h", self.root / "rejected.snob"
            source_file.write_text(source, encoding="ascii")
            artifact.unlink(missing_ok=True)
            self.invoke(self.exporter, "--compile", f"--input:{source_file}", f"--output:{artifact}",
                        "--O:NoDebugCalls", status=1, contains="Index extraction:")
            self.assertFalse(artifact.exists())

    def test_frame_interpolation(self):
        for width in (3, 4):
            source = (DIRECTORY.parent / "snex_playground/test_files/regression" /
                      f"index_lerp_frame{width}.h").read_text(encoding="ascii")
            self.run_source(source, "0.25f", "4" if width == 3 else "6")
        # Equal padded strides must not deduplicate different logical lane counts.
        self.run_source("using C = index::normalised<float,index::clamped<2,false>>; index::lerp<C> idx; "
                        "span<span<float,3>,2> a = {{1.f,2.f,3.f},{5.f,6.f,7.f}}; "
                        "span<span<float,4>,2> b = {{1.f,2.f,3.f,4.f},{5.f,6.f,7.f,8.f}}; "
                        "float test(float x) { idx = x; return a[idx][2] + b[idx][3]; }", "0.25f", "11")

    def test_dynamic_frame_interpolation_small_widths(self):
        for width in (1, 2, 3, 4):
            source = (f"using Frame = span<float,{width}>; "
                      "using Coordinate = index::normalised<float,index::clamped<0,false>>; "
                      "index::lerp<Coordinate> idx; span<Frame,2> samples = {{1.f},{5.f}}; dyn<Frame> view; "
                      "float test(float x) { view.referTo(samples,2,0); idx = x; return view[idx][0]; }")
            self.run_source(source, "0.25f", "3")

    def test_expanded_index_body_cannot_bypass_runtime_requests(self):
        _, metadata, _, tree, tail = self.export("int test(int x) { return x; }")
        body = {"kind": "InlinedFunction", "props": {}, "children": []}
        tree["children"].append(body)
        for scope in ("index::unsafe::getFrom", "index::wrapped::getFrom", "index::lerp::getFrom"):
            body["props"]["ScopeId"] = scope
            self.reject(b"LINP\x07\x00" + write_tree(tree) + tail, metadata, "opaque IndexAccess")

    def test_nested_arrays_and_dynamic_views(self):
        self.run_source("span<int,4> a = {1,2,3,4}; dyn<int> d; "
                        "int test(int x) { d.referTo(a, 4, 0); index::wrapped<0,false> i(x); return d[i]; }", "5", "2")

    def test_old_payloads_are_rejected(self):
        _, metadata, _, _, _ = self.export("int test(int x) { return x; }")
        for payload in (b"PAST\x02\x00", b"LAST\x02\x00", b"LINP\x04\x00", b"LINP\x05\x00", b"LINP\x06\x00", b"test: module\nendmodule\n"):
            self.reject(payload, metadata, "schema")

    def test_truncation_and_trailing_bytes(self):
        _, metadata, raw, _, _ = self.export("int test(int x) { return x; }")
        for size in (0, 1, 5, 6, 12, len(raw) // 2, len(raw) - 1):
            self.reject(raw[:size], metadata)
        self.reject(raw + b"\x00", metadata, "trailing")

    def test_closed_vocabulary(self):
        _, metadata, _, tree, tail = self.export("int test(int x) { return x; }")
        for kind in ("Program", "ArbitraryMachineCode", "PortableAddress"):
            changed = copy.deepcopy(tree)
            changed["kind"] = kind
            self.reject(b"LINP\x07\x00" + write_tree(changed) + tail, metadata, "unknown node")
        tree["props"]["UncheckedPointer"] = 123
        self.reject(b"LINP\x07\x00" + write_tree(tree) + tail, metadata, "unknown property")

    def test_descriptor_budgets_and_missing_keys(self):
        _, metadata, _, tree, tail = self.export("int test(int x) { return x; }")
        self.reject(b"LINP\x07\x00" + write_tree(tree) + b"\xff\xff\xff\xff" + tail[4:], metadata, "count")
        find(tree, "VariableReference")["props"]["Symbol"] = "int missing"
        self.reject(b"LINP\x07\x00" + write_tree(tree) + tail, metadata)

    def test_fixed_operands_are_required_before_lowering(self):
        _, metadata, _, tree, tail = self.export("int test(int x) { return x; }")
        find(tree, "Function")["children"] = []
        self.reject(b"LINP\x07\x00" + write_tree(tree) + tail, metadata, "node shape")

    def test_initializer_allocation_prefix_is_bounded(self):
        _, metadata, _, tree, tail = self.export("span<int,4> a = {1}; int test(int x) { return a[0]; }")
        find(tree, "ComplexTypeDefinition")["props"]["InitValuesB64"] = "2147483647.A"
        self.reject(b"LINP\x07\x00" + write_tree(tree) + tail, metadata, "initializer encoding")

    def test_start_address_guard_is_not_an_extent_proof(self):
        _, metadata, _, tree, tail = self.export(
            "#include <core>\ncore::peak peak; span<int,4> data = {1}; "
            "int test(int x) { peak.reset(); return data[0] + x; }")
        call = find(tree, "FunctionCall")
        # Deliberately malformed native receivers are ONLY passed to --validate.
        # Byte 15 starts inside the 16-byte allocation; this does not prove that
        # the native method's complete access would fit. Do not execute it.
        call["children"][0] = {
            "kind": "MemoryReference", "props": {"Offset": 15, "Type": "core::peak"},
            "children": [{"kind": "VariableReference", "props": {"Symbol": "span<int, 4> data"},
                          "children": []}],
        }
        artifact = self.root / "range-only.snob"
        artifact.write_bytes(frame(b"LINP\x07\x00" + write_tree(tree) + tail, metadata))
        self.invoke(RUNNER, "--validate", f"--file:{artifact}")
        for offset in (-1, 16):
            call["children"][0]["props"]["Offset"] = offset
            self.reject(b"LINP\x07\x00" + write_tree(tree) + tail, metadata, "outside JIT allocation")

    def test_metadata_must_match_lowering(self):
        _, metadata, raw, _, _ = self.export("int test(int x) { return x; }")
        for key in ("imports", "functions", "nodes"):
            changed = copy.deepcopy(metadata)
            changed[key] = [] if changed[key] else ["unknown::factory"]
            self.reject(raw, changed, "metadata")
        changed = copy.deepcopy(metadata)
        function = changed["functions"][0]
        changed["functions"][0] = (function[0], function[1], "int(double*)", function[3])
        self.reject(raw, changed, "function metadata mismatch")
        for key, value in (("abi", 99), ("pointer", 4), ("mir", 1), ("channels", 0)):
            changed = copy.deepcopy(metadata)
            changed[key] = value
            self.reject(raw, changed)

    def test_checksum_is_required(self):
        artifact, _, _, _, _ = self.export("int test(int x) { return x; }")
        data = bytearray(artifact.read_bytes())
        data[-1] ^= 1
        artifact.write_bytes(data)
        self.invoke(RUNNER, "--validate", f"--file:{artifact}", status=1)


if __name__ == "__main__":
    unittest.main()
