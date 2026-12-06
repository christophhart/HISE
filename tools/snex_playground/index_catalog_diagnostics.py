"""Offline diagnostics for the generated index catalog; never an artifact loading API."""

import difflib
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


FAILURE_ROOT = Path(__file__).resolve().parents[1] / "snex_minimal_runner/m2_work/index-catalog-failure"


def parse_catalog(text):
    """Read only the arrays and records emitted by sample_index_mir.py."""
    def array(name):
        match = re.search(r"unsigned\s+char\s+" + name + r"\s*\[\s*\]\s*=\s*\{([\d,\s]+)\s*\};", text)
        if match is None:
            raise ValueError("Missing catalog array: " + name)
        return bytes(int(value) for value in match[1].split(",") if value.strip())

    dictionary = array("indexDictionary")
    size = re.search(r"indexDictionarySize\s*=\s*(\d+);", text)
    if size is None or int(size[1]) > len(dictionary):
        raise ValueError("Invalid catalog dictionary size")
    data = array("indexCompressedData")
    table = re.search(r"IndexCatalogEntry\s+indexCatalog\s*\[\s*\]\s*=\s*\{(.*?)\s*\};", text, re.S)
    if table is None:
        raise ValueError("Missing catalog records")
    entries = []
    for key, imports, offset, compressed, raw in re.findall(
            r'\{\s*"([A-Za-z0-9_]+)",\s*"([^"]*)",\s*(\d+),\s*(\d+),\s*(\d+)\s*\}', table[1]):
        offset, compressed, raw = int(offset), int(compressed), int(raw)
        if compressed == 0 or offset + compressed > len(data) or not 0 < raw <= 32768:
            raise ValueError("Invalid catalog frame extent: " + key)
        entries.append({"key": key, "imports": imports, "offset": offset,
                        "frame": data[offset:offset + compressed], "raw_size": raw})
    if not entries or len(entries) != len({entry["key"] for entry in entries}):
        raise ValueError("Empty or duplicate catalog records")
    return {"dictionary": dictionary[:int(size[1])], "data": data, "entries": entries}


def decode_catalog(catalog, executable, directory):
    """Use bundled Zstd, saving both the decoder request and readable MIR for inspection."""
    directory.mkdir(parents=True, exist_ok=True)
    source, output = directory / "decode-input.json", directory / "decoded.json"
    request = {"dictionary": catalog["dictionary"].hex(), "frames": [
        {"data": entry["frame"].hex(), "raw_size": entry["raw_size"]} for entry in catalog["entries"]]}
    source.write_text(json.dumps(request), encoding="ascii")
    result = subprocess.run([str(executable.resolve()), "--unpack-index-catalog", f"--input:{source}",
                             f"--output:{output}"], capture_output=True, text=True, timeout=120)
    (directory / "decoder-output.txt").write_text(result.stdout + "\n" + result.stderr, encoding="utf-8")
    if (result.returncode or not output.is_file()
            or "JUCE Assertion failure" in result.stdout + result.stderr
            or "Leaked objects detected" in result.stdout + result.stderr):
        raise RuntimeError("Catalog decoder failed: " + (result.stdout + result.stderr).strip()[:2000])
    fragments = json.loads(output.read_text(encoding="utf-8"))["fragments"]
    if len(fragments) != len(catalog["entries"]):
        raise ValueError("Incomplete decoded catalog")
    decoded = {}
    for entry, fragment in zip(catalog["entries"], fragments):
        if not isinstance(fragment, str) or len(fragment.encode("ascii")) != entry["raw_size"]:
            raise ValueError("Decoded fragment size mismatch: " + entry["key"])
        decoded[entry["key"]] = fragment
        (directory / (entry["key"] + ".mir")).write_text(fragment, encoding="ascii", newline="\n")
    return decoded


def short_diff(expected, actual):
    lines = list(difflib.unified_diff(expected.splitlines(), actual.splitlines(),
                                    fromfile="embedded", tofile="candidate", lineterm="", n=3))
    return "\n".join(line[:240] for line in lines[:40]) + ("\n... diff truncated" if len(lines) > 40 else "")


def compare_catalogs(expected_text, actual_text, expected_metadata, actual_metadata,
                     expected, actual, expected_fragments, actual_fragments):
    """Report the first differing stage without treating compression identity as MIR identity."""
    def difference(stage, detail, helper=None, before=None, after=None):
        result = {"stage": stage, "detail": detail}
        if helper is not None:
            result["helper"] = helper
        if before is not None:
            result["diff"] = short_diff(before, after)
        return result

    def metadata(value):
        # Hash changes must reach the decoded-MIR comparison, not hide it as metadata noise.
        return {key: item for key, item in value.items() if not key.endswith("_sha256")}

    if set(expected_metadata["entries"]) != set(actual_metadata["entries"]):
        return difference("metadata", "Catalog metadata helper names differ")
    for field in sorted((set(expected_metadata) | set(actual_metadata)) - {"entries"}):
        if expected_metadata.get(field) != actual_metadata.get(field):
            return difference("metadata", "Catalog field differs: " + field)
    keys = [entry["key"] for entry in expected["entries"]]
    if keys != [entry["key"] for entry in actual["entries"]]:
        return difference("metadata", "Embedded/candidate helper names or record order differ")
    for key in keys:
        before = metadata(expected_metadata["entries"].get(key, {}))
        after = metadata(actual_metadata["entries"].get(key, {}))
        if before != after:
            return difference("metadata", "Helper configuration or parameters differ", key,
                              json.dumps(before, indent=2, sort_keys=True), json.dumps(after, indent=2, sort_keys=True))
    for before, after in zip(expected["entries"], actual["entries"]):
        key = before["key"]
        if before["imports"] != after["imports"]:
            return difference("metadata", "Native imports differ", key, before["imports"], after["imports"])
    if expected_fragments is None or actual_fragments is None:
        return {"stage": "decode-required", "detail": "Metadata matches; compare decoded MIR next"}
    for key in keys:
        if expected_fragments[key] != actual_fragments[key]:
            return difference("decoded-mir", "Decoded helper MIR differs", key,
                              expected_fragments[key], actual_fragments[key])

    def byte_details(before, after):
        offset = next((i for i, (a, b) in enumerate(zip(before, after)) if a != b), min(len(before), len(after)))
        return (f"first differing byte {offset}; embedded {len(before)} bytes "
                f"sha256={hashlib.sha256(before).hexdigest()}; candidate {len(after)} bytes "
                f"sha256={hashlib.sha256(after).hexdigest()}")

    if expected["dictionary"] != actual["dictionary"]:
        return difference("dictionary", "Decoded MIR matches; dictionary differs: "
                          + byte_details(expected["dictionary"], actual["dictionary"]))
    for before, after in zip(expected["entries"], actual["entries"]):
        if before["frame"] != after["frame"]:
            return difference("compressed-bytes", "Decoded MIR and dictionary match; compressed frame differs: "
                              + byte_details(before["frame"], after["frame"]), before["key"])
    if expected["data"] != actual["data"] or any(
            before["offset"] != after["offset"] for before, after in zip(expected["entries"], actual["entries"])):
        return difference("compressed-bytes", "Decoded MIR and frames match; compressed-data layout differs")
    if expected_text != actual_text:
        return difference("formatting", "Metadata, decoded MIR, dictionary and frames match; C++ text differs",
                          before=expected_text, after=actual_text)
    return {"stage": "identical", "detail": "Catalogs match exactly"}


def preserve_failure(directory, message, root=FAILURE_ROOT):
    """Keep separate runs so retrying verification cannot overwrite the original evidence."""
    root.mkdir(parents=True, exist_ok=True)
    saved = Path(tempfile.mkdtemp(prefix="run-", dir=root))
    shutil.copytree(directory, saved, dirs_exist_ok=True)
    (saved / "failure.txt").write_text(message, encoding="utf-8")
    return saved
