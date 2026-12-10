#!/usr/bin/env python3
"""Development-time sampling of existing index inliners. Not a runtime MIR reader."""

import argparse
from dataclasses import dataclass
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path

from buildandtest import portable_executable

CPP_LICENSE_HEADER = """/*  ===========================================================================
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

"""

ROOT = Path(__file__).resolve().parent
SAMPLES = ROOT / "index_samples"
INTEGER = re.compile(r"(?<![A-Za-z0-9_.])[-+]?\d+(?![A-Za-z0-9_.])")


@dataclass(frozen=True)
class Case:
    policy: str
    shape: str
    precision: str
    scaling: str
    interpolation: str
    object_kind: str
    bounds: str
    aggregate: bool = False

    @property
    def key(self):
        return f"{self.policy}_{self.shape}{'_frame' if self.aggregate else ''}_{self.object_kind}_{self.bounds}_false"

    @property
    def interpolated(self):
        return bool(self.interpolation)

    @property
    def return_label(self):
        if self.aggregate:
            return "sample_vppp"
        return "sample_" + ({"float": "f", "double": "d"}[self.precision] if self.interpolated else "p") + "pp"


def matrix():
    shapes = [("integer", "float", "", "")]
    for precision in ("float", "double"):
        for scaling in ("unscaled", "normalised"):
            shapes.append((f"{scaling}_{precision}", precision, scaling, ""))
            for interpolation in ("lerp", "hermite"):
                shapes.append((f"{interpolation}_{scaling}_{precision}", precision, scaling, interpolation))
    return [Case(policy, shape, precision, scaling, interpolation, obj, bounds, aggregate)
            for policy in ("wrapped", "clamped")
            for shape, precision, scaling, interpolation in shapes
            for obj, bounds in (("span", "static"), ("span", "dynamic"), ("dyn", "dynamic"))
            for aggregate in ((False, True) if interpolation else (False,))]


def source_for(case, width=13, capacity=197, limit=151):
    # Pointer-returning operations use frames to expose stride as a distinct numeric operand.
    # Scalar interpolators fix load type/stride; frames share coordinates and interpolate per lane.
    element = case.precision if case.interpolated and not case.aggregate else f"span<{case.precision}, {width}>"
    bound = limit if case.bounds == "static" else 0
    lines = [f"using Element = {element};", f"using BaseIndex = index::{case.policy}<{bound}, false>;"]
    if case.scaling:
        lines.append(f"using FloatIndex = index::{case.scaling}<{case.precision}, BaseIndex>;")
    index = f"index::{case.interpolation}<FloatIndex>" if case.interpolated else ("FloatIndex" if case.scaling else "BaseIndex")
    lines.append(f"using Index = {index};")
    # Keep the original harness spelling stable rather than relying on a Buffer alias.
    obj = f"span<Element, {capacity}>" if case.object_kind == "span" else "dyn<Element>"
    if case.aggregate:
        # Reuse the compiler's scalar interpolation method, with coordinates calculated
        # once for the whole frame. An output argument avoids width-dependent temporary
        # initialization/return copies; reference_source_for retains native getFrom
        # separately so execution tests can compare the two implementations.
        lines.extend(["", f"void sample(Element& output, {obj}& buffer, Index& index)", "{"])
        offsets = (0, 1) if case.interpolation == "lerp" else (-1, 0, 1, 2)
        for i, offset in enumerate(offsets):
            lines.append(f"\tauto i{i} = index.idx.getIndex(buffer.size(), {offset});")
        lines.extend(["\tauto alpha = index.idx.getAlpha(buffer.size());", "\tint channel = 0;",
                      "\tfor(auto& value: output)", "\t{"])
        for i in range(len(offsets)):
            lines.append(f"\t\tauto x{i} = ({case.precision})buffer[i{i}][channel];")
        arguments = ", ".join(f"x{i}" for i in range(len(offsets)))
        lines.extend(["\t\t++channel;", f"\t\tvalue = index.getInterpolated({arguments}, alpha);", "\t}", "}", ""])
        return "\n".join(lines)
    result = "Element" if case.interpolated else "Element&"
    lines.extend(["", f"{result} sample({obj}& buffer, Index& index)", "{", "\treturn buffer[index];", "}", ""])
    return "\n".join(lines)


def reference_source_for(case, width=13, capacity=197, limit=151):
    """Unchanged native getFrom operation, separate from the coalesced output harness."""
    source = source_for(case, width, capacity, limit)
    prefix, _ = source.split("\nvoid sample", 1)
    obj = f"span<Element, {capacity}>" if case.object_kind == "span" else "dyn<Element>"
    return (prefix + f"\nvoid sample(Element& output, {obj}& buffer, Index& index)\n"
            "{\n\tint channel = 0;\n\tfor(auto& value: buffer[index])\n"
            "\t\toutput[channel++] = value;\n}\n")


def canonical(text):
    return "\n".join(line.split("#", 1)[0].rstrip() for line in text.splitlines()
                     if line.split("#", 1)[0].strip()) + "\n"


def normalise_sample_label(text, expected):
    """Keep sampled helper names stable when root MIR labels encode argument types."""
    labels = re.findall(r"^([A-Za-z_][A-Za-z_0-9]*):\s+func\b", text, re.MULTILINE)
    suffix = expected.removeprefix("sample_")
    if len(labels) != 1 or not (labels[0] == expected or
                                (labels[0].startswith("sample_arg0_") and labels[0].endswith("_" + suffix))):
        raise ValueError(f"Expected complete module with helper {expected}")
    text = re.sub(r"\b" + re.escape(labels[0]) + r"\b", expected, text)
    # MIR aligns every instruction after its longest label. Restore the original
    # helper's column so type-encoded argument sizes cannot affect numeric probes.
    column = len(expected) + 2
    lines = []
    for line in text.splitlines():
        match = re.match(r"^([A-Za-z_][A-Za-z_0-9]*:)?[ \t]+(?=\S)", line)
        if match:
            label = match.group(1) or ""
            line = label + " " * max(1, column - len(label)) + line[match.end():]
        lines.append(line)
    return "\n".join(lines) + "\n"


def discover_parameter(base, probe):
    """Only admit a single uniform numeric change, never changed code structure."""
    if INTEGER.sub("@NUMBER@", base) != INTEGER.sub("@NUMBER@", probe):
        raise ValueError("Probe changed MIR structure, symbols or register allocation")
    changes = {(a, b) for a, b in zip(INTEGER.findall(base), INTEGER.findall(probe)) if a != b}
    if len(changes) != 1:
        raise ValueError(f"Expected one numeric parameter change, got {sorted(changes)}")
    old, new = changes.pop()
    if INTEGER.sub(lambda m: new if m.group() == old else m.group(), base) != probe:
        raise ValueError("Sentinel also occurs in an unrelated numeric operand")
    return old, new


def substitute(text, parameters):
    for name, value in parameters.items():
        if type(value) is not int or value <= 0 or value > 2**31 - 1:
            raise ValueError(f"Invalid numeric template parameter: {name}")
        text = text.replace("%" + name + "%", str(value))
    if "%" in text:
        raise ValueError("Unresolved MIR template marker")
    return text


def parameterize(case, base, compile_probe):
    markers, defaults, probes = {}, {}, []
    if case.aggregate:
        payload_probe = compile_probe("frame_payload_probe", source_for(case, width=14))
        payload, other_payload = discover_parameter(base, payload_probe)
        markers[payload] = "%FRAME_BYTES%"
        defaults["FRAME_BYTES"] = int(payload)
        probes.append((payload_probe, {"FRAME_BYTES": int(other_payload)}))
        element_probe = compile_probe("element_probe", source_for(case, width=17))
        scalar_bytes = 4 if case.precision == "float" else 8
        adjusted = INTEGER.sub(lambda m: str(17 * scalar_bytes) if m.group() == payload else m.group(), base)
        stride, other_stride = discover_parameter(adjusted, element_probe)
        markers[stride] = "%ELEMENT_SIZE%"
        defaults["ELEMENT_SIZE"] = int(stride)
        probes.append((element_probe, {"ELEMENT_SIZE": int(other_stride), "FRAME_BYTES": 17 * scalar_bytes}))
    elif not case.interpolated:
        element_probe = compile_probe("element_probe", source_for(case, width=17))
        stride, other_stride = discover_parameter(base, element_probe)
        markers[stride] = "%ELEMENT_SIZE%"
        defaults["ELEMENT_SIZE"] = int(stride)
        probes.append((element_probe, {"ELEMENT_SIZE": int(other_stride)}))
    if case.bounds == "static":
        probe = compile_probe("bounds_probe", source_for(case, limit=167))
        limit, other_limit = discover_parameter(base, probe)
        markers[limit] = "%INDEX_LIMIT%"
        defaults["INDEX_LIMIT"] = int(limit)
        probes.append((probe, {"INDEX_LIMIT": int(other_limit)}))
        if compile_probe("object_probe", source_for(case, capacity=227)) != base:
            raise ValueError("Static-index helper unexpectedly depends on the span capacity")
    elif case.object_kind == "span":
        probe = compile_probe("bounds_probe", source_for(case, capacity=227))
        limit, other_limit = discover_parameter(base, probe)
        markers[limit] = "%OBJECT_LIMIT%"
        defaults["OBJECT_LIMIT"] = int(limit)
        probes.append((probe, {"OBJECT_LIMIT": int(other_limit)}))
    if len(markers) != len(defaults):
        raise ValueError("Parameter sentinels collide")
    template = INTEGER.sub(lambda m: markers.get(m.group(), m.group()), base)
    for expected, changed in [(base, {}), *probes]:
        if substitute(template, {**defaults, **changed}) != expected:
            raise ValueError("Instantiated template differs from independently compiled MIR")
    combined_parameters = dict(defaults)
    if case.aggregate:
        scalar_bytes = 4 if case.precision == "float" else 8
        element_only = compile_probe("second_element_probe", source_for(case, width=23))
        adjusted = substitute(template, {**defaults, "FRAME_BYTES": 23 * scalar_bytes})
        _, stride = discover_parameter(adjusted, element_only)
        combined_parameters["ELEMENT_SIZE"] = int(stride)
        combined_parameters["FRAME_BYTES"] = 23 * scalar_bytes
        for width in (1, 2, 3, 4, 8):
            probe = compile_probe(f"frame_width_{width}_probe", source_for(case, width=width))
            parameters = {**defaults, "FRAME_BYTES": width * scalar_bytes,
                          "ELEMENT_SIZE": (width * scalar_bytes + 15) // 16 * 16}
            if substitute(template, parameters) != probe:
                raise ValueError(f"Frame width {width} changed sampled code structure")
    elif not case.interpolated:
        element_only = compile_probe("second_element_probe", source_for(case, width=23))
        _, stride = discover_parameter(base, element_only)
        combined_parameters["ELEMENT_SIZE"] = int(stride)
    if case.bounds == "static":
        combined_parameters["INDEX_LIMIT"] = 173
    elif case.object_kind == "span":
        combined_parameters["OBJECT_LIMIT"] = 239
    combined = compile_probe("combined_probe", source_for(case, width=23, capacity=239, limit=173))
    if substitute(template, combined_parameters) != combined:
        raise ValueError("Combined parameter probe changed helper semantics/structure")
    return template, defaults


def generate(executable, destination, selected=None, raw_only=False):
    raw_dir, source_dir = destination / "raw", destination / "sources"
    raw_dir.mkdir(parents=True, exist_ok=True)
    source_dir.mkdir(exist_ok=True)
    cases = [case for case in matrix() if not selected or case.key in selected]
    if selected and len(cases) != len(set(selected)):
        raise ValueError("Unknown or duplicate case selection")
    report = {"requested": len(cases), "sampled": 0, "verified_templates": 0,
              "sampling_failures": {}, "parameterization_failures": {}}
    catalog = {"prototype_only": True, "check_on_assign": False,
               "optimizations": ["Inlining"], "entries": {}}
    bases = {}
    with tempfile.TemporaryDirectory(prefix="sample-", dir=destination) as temporary:
        work = Path(temporary)

        def compile_sample(case, suffix, code):
            name = case.key + ("_" + suffix if suffix else "")
            source, output = work / (name + ".snex"), raw_dir / (name + ".mir")
            source.write_text(code, encoding="ascii", newline="\n")
            result = subprocess.run([str(executable), "--dump-mir", "--O:Inlining", f"--input:{source}",
                                     f"--output:{output}"], capture_output=True, text=True, timeout=120)
            if result.returncode or "JUCE Assertion failure" in result.stdout + result.stderr:
                raise RuntimeError((result.stdout + result.stderr).strip())
            text = output.read_text(encoding="ascii")
            if "endmodule" not in text:
                raise ValueError(f"Expected complete module with helper {case.return_label}")
            if any("import Math_" + name in text for name in ("wrap_", "fmod_iii", "min_", "max_", "range_")):
                raise ValueError("Scalar index math did not expand through the high-level inliners")
            return canonical(normalise_sample_label(text, case.return_label))

        # First collect the entire matrix, independently of parameterization success.
        for case in cases:
            code = source_for(case)
            (source_dir / (case.key + ".snex")).write_text(code, encoding="ascii", newline="\n")
            try:
                bases[case.key] = compile_sample(case, "", code)
                if case.aggregate:
                    reference = reference_source_for(case)
                    (source_dir / (case.key + "_reference.snex")).write_text(reference, encoding="ascii", newline="\n")
                    compile_sample(case, "reference", reference)
                report["sampled"] += 1
                print("SAMPLED", case.key, flush=True)
            except (RuntimeError, ValueError, subprocess.TimeoutExpired) as error:
                report["sampling_failures"][case.key] = str(error)
                print("SAMPLE FAILED", case.key, str(error), flush=True)
        if not raw_only:
            for case in cases:
                template_path = destination / (case.key + ".mir.in")
                # Never leave a stale usable template for a failed regeneration.
                template_path.unlink(missing_ok=True)
                if case.key not in bases:
                    continue
                try:
                    template, defaults = parameterize(case, bases[case.key],
                        lambda suffix, code: compile_sample(case, suffix, code))
                    template_path.write_text(template, encoding="ascii", newline="\n")
                    code = source_for(case)
                    catalog["entries"][case.key] = {
                        "policy": case.policy, "operation": "getFrom", "shape": case.shape,
                        "object": case.object_kind, "bounds": case.bounds, "check_on_assign": False,
                        "element_kind": "scalar" if case.interpolated and not case.aggregate else "frame",
                        "aggregate_interpolation": case.aggregate,
                        "element_scalar": case.precision, "template": template_path.name,
                        "helper_label": case.return_label, "parameters": defaults,
                        "source_sha256": hashlib.sha256(code.encode("ascii")).hexdigest(),
                        "template_sha256": hashlib.sha256(template.encode("ascii")).hexdigest()}
                    report["verified_templates"] += 1
                    print("VERIFIED", case.key, defaults, flush=True)
                except (RuntimeError, ValueError, subprocess.TimeoutExpired) as error:
                    report["parameterization_failures"][case.key] = str(error)
                    print("PARAMETERIZATION FAILED", case.key, str(error), flush=True)
    (destination / "sampling_report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="ascii", newline="\n")
    if not raw_only:
        (destination / "catalog.json").write_text(json.dumps(catalog, indent=2) + "\n", encoding="ascii", newline="\n")
    print(f"Matrix: {report['sampled']}/{len(cases)} sampled; {report['verified_templates']} verified templates")
    return report


def runtime_catalog_records(destination):
    """Extract trusted fragments offline; never rewrite producer MIR at runtime."""
    catalog = json.loads((destination / "catalog.json").read_text(encoding="ascii"))
    if set(catalog["entries"]) != {case.key for case in matrix()}:
        raise ValueError("Runtime catalog requires the complete verified matrix")
    if catalog.get("optimizations") != ["Inlining"]:
        raise ValueError("Runtime catalog requires high-level Inlining")
    rows = []
    for key, entry in sorted(catalog["entries"].items()):
        text = (destination / entry["template"]).read_text(encoding="ascii")
        if hashlib.sha256(text.encode("ascii")).hexdigest() != entry["template_sha256"]:
            raise ValueError(f"Template hash mismatch: {key}")
        lines = text.splitlines()
        if lines[0].split() != ["main:", "module"] or lines[-1].strip() != "endmodule":
            raise ValueError(f"Unexpected module framing: {key}")
        imports, body = [], []
        exported = False
        for line in lines[1:-1]:
            words = line.split()
            if words[:1] == ["import"]:
                if len(words) != 2 or not re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*", words[1]):
                    raise ValueError(f"Unexpected import: {key}")
                imports.append(words[1])
            elif words[:1] == ["export"]:
                if words != ["export", entry["helper_label"]] or exported:
                    raise ValueError(f"Unexpected export: {key}")
                exported = True
            else:
                body.append(line)
        if not exported:
            raise ValueError(f"Missing helper export: {key}")
        fragment = "\n".join(body) + "\n"
        # Only known trusted prototype/function tokens are renamed, offline.
        # A leading dot cannot be produced by SNEX identifier mangling.
        prefix = ".snex_index_%HELPER_ID%"
        fragment = re.sub(r"\b(?:proto|L)[0-9]+\b", lambda match: prefix + "_" + match.group(), fragment)
        label = prefix + "_" + entry["helper_label"].removeprefix("sample_")
        fragment = re.sub(r"\b" + re.escape(entry["helper_label"]) + r"\b", label, fragment)
        if len(fragment.encode("ascii")) > 32768:
            raise ValueError("Catalog fragment exceeds the bounded runtime decompression size")
        rows.append({"key": key, "imports": ','.join(dict.fromkeys(imports)), "fragment": fragment})
    return rows


def emit_runtime_catalog(destination, target, executable=None):
    rows = runtime_catalog_records(destination)
    executable = portable_executable(executable)
    if executable is None or not executable.is_file():
        raise ValueError("Build the full playground before packing the runtime catalog")
    with tempfile.TemporaryDirectory(prefix="pack-index-") as temporary:
        source, packed_file = Path(temporary) / "input.json", Path(temporary) / "packed.json"
        source.write_text(json.dumps({"fragments": [row["fragment"] for row in rows]}), encoding="ascii", newline="\n")
        result = subprocess.run([str(executable.resolve()), "--pack-index-catalog", f"--input:{source}",
                                 f"--output:{packed_file}"], capture_output=True, text=True, timeout=120)
        if result.returncode or not packed_file.is_file() or "JUCE Assertion failure" in result.stdout + result.stderr:
            raise RuntimeError((result.stdout + result.stderr).strip() or "Packer produced no output")
        packed = json.loads(packed_file.read_text(encoding="ascii"))
    if packed.get("dictionary_source") != "embedded":
        raise ValueError("Rebuild the playground: packaging must use the embedded dictionary")
    dictionary = bytes.fromhex(packed["dictionary"])
    frames = [bytes.fromhex(frame) for frame in packed["frames"]]
    if len(frames) != len(rows):
        raise ValueError("Incomplete compressed index catalog")
    data = b"".join(frames)
    def byte_array(name, value):
        lines = ["    " + ",".join(str(byte) for byte in value[i:i+24]) + "," for i in range(0, len(value), 24)]
        return "inline static const unsigned char " + name + "[] = {\n" + ("\n".join(lines) or "    0,") + "\n};\n"
    table, offset = [], 0
    for row, frame in zip(rows, frames):
        raw = row["fragment"].encode("ascii")
        table.append('    {"' + row["key"] + '", "' + row["imports"] + '", '
                     + f'{offset}, {len(frame)}, {len(raw)}' + '},')
        offset += len(frame)
    content = (CPP_LICENSE_HEADER + '// Generated by sample_index_mir.py --emit-catalog. Do not edit.\n'
               f'// Independent Zstd frames for {len(rows)} trusted fragments; dictionary reused from the embedded catalog.\n'
               + byte_array("indexDictionary", dictionary)
               + f'static constexpr unsigned int indexDictionarySize = {len(dictionary)};\n'
               + byte_array("indexCompressedData", data)
               + 'inline static const IndexCatalogEntry indexCatalog[] = {\n' + '\n'.join(table) + '\n};\n')
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(content, encoding="ascii", newline="\n")
    report = {key: packed[key] for key in ("dictionary_source", "total_bytes", "uncompressed_bytes")}
    report.update({"dictionary_sha256": hashlib.sha256(dictionary).hexdigest(), "dictionary_bytes": len(dictionary), "compressed_frame_bytes": len(data), "entries": len(rows),
                   "fragment_sha256": {row["key"]: hashlib.sha256(row["fragment"].encode("ascii")).hexdigest() for row in rows}})
    (destination / "compression_report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="ascii", newline="\n")
    print(f"Embedded catalog: {len(dictionary)} dictionary + {len(data)} frame bytes; "
          f"{packed['uncompressed_bytes']} raw bytes", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, help="Full playground executable (already built)")
    parser.add_argument("--output", type=Path, default=SAMPLES / "generated")
    parser.add_argument("--case", action="append", help="Exact matrix key; repeat to select multiple cases")
    parser.add_argument("--raw-only", action="store_true", help="Collect raw outputs without parameterization")
    parser.add_argument("--emit-catalog", type=Path, help="Write trusted C++ catalog after a full successful generation")
    args = parser.parse_args()
    if args.emit_catalog and (args.raw_only or args.case):
        parser.error("--emit-catalog requires a complete parametrized matrix")
    executable = portable_executable(args.exe)
    if executable is None or not executable.is_file():
        parser.error("Build the full playground through buildandtest.py first")
    report = generate(executable.resolve(), args.output.resolve(), args.case, args.raw_only)
    failed = bool(report["sampling_failures"] or report["parameterization_failures"])
    if args.emit_catalog and not failed:
        emit_runtime_catalog(args.output.resolve(), args.emit_catalog.resolve(), executable)
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
