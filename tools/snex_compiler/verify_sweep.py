"""Exercise stateful comparison batches. --build also builds and verifies the native Debug runner."""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

from buildandtest import debug_build
from verify_runner import debug_runner


INPUTS = ("raw/Meter.snex", "wrapped/Meter.snex")
CASES = (1, 2, 1)

# Neither the DSP counter nor the JS counter is cleared by reset(). Every case must get new instances.
PROCESS = """
    ++blocks;
    int level = Probe.level();
    float delta = (float)(blocks + level + @BIAS@ + SHIFT * (level - 1) * blocks) * 0.03125f;
    for (auto& sample : pd[0]) sample += delta;
"""
SCRIPT = '''var CommandLineConfig = {sweep:{mode:"compare", "wrap-node":@WRAPPED@, "block-size":32,
    tolerance:0, scenarios:[{N:1}, {N:2}, {N:1}]}};
var calls = 0;
var RuntimeCallables = [{signature:"int Probe.level()", realtimeSafe:true, callback:function() {
    calls = calls + 1;
    return Preprocessors.N;
}}];
var TestSignal = {file:Preprocessors.N == 2 ? "second.wav" : "first.wav"};
var Listeners = {onFinish:function(result) {
    Test.expect(calls == 2, "fresh JS instance and two blocks");
    Test.expect(Preprocessors.N != Preprocessors.FAIL, "intentional middle failure");
}};'''


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def agent(exe, cwd, *args, fail=False):
    result = subprocess.run([exe, *args, "--agent"], cwd=cwd, capture_output=True, timeout=120)
    if result.returncode != int(fail) or b"Assertion failure" in result.stderr:
        raise RuntimeError(f"{args}: exit {result.returncode}\n{result.stdout.decode(errors='replace')}\n"
                           f"{result.stderr.decode(errors='replace')}")
    return json.loads(result.stdout)


def signals(folder):
    for n, name in enumerate(("first.wav", "second.wav"), 1):
        with wave.open(str(folder / name), "wb") as audio:
            audio.setparams((1, 2, 44100, 0, "NONE", "not compressed"))
            audio.writeframes(struct.pack("<h", n * 2048) * 64)


def fixtures(compiler, folder):
    for bias, uri in enumerate(INPUTS):
        path = folder / uri
        path.parent.mkdir()
        signals(path.parent)
        agent(compiler, path.parent, "create", "--output:Meter.snex", *(["--wrap-node"] if bias else []))
        code = path.read_text().replace("#pragma snexclusive\n", "")
        marker = "void process(ProcessData<1>& pd)"
        start = code.index("{", code.index(marker)) + 1
        code = code[:start] + PROCESS.replace("@BIAS@", str(bias)) + code[start:]
        code = code.replace("SNEX_NODE(Meter);", "SNEX_NODE(Meter);\nint blocks = 0;")
        path.write_text(code, encoding="ascii")
        path.with_suffix(".js").write_text(SCRIPT.replace("@WRAPPED@", json.dumps(bool(bias))), encoding="ascii")


def samples(path):
    data = path.read_bytes()
    fmt = data.index(b"fmt ") + 8
    require(struct.unpack_from("<HHI", data, fmt) == (3, 1, 44100), f"Not mono float WAV: {path}")
    start = data.index(b"data") + 8
    require(struct.unpack_from("<I", data, start - 4)[0] == 256, f"Expected 64 float samples: {path}")
    return struct.unpack_from("<64f", data, start)


def verify_single(exe, cwd, uri, backend, index, n, expected, options):
    path = cwd / "single" / Path(uri).parent / f"{backend}-{index}.wav"
    agent(exe, cwd, "process", f"--input:{uri}", f"--backend:{backend}", f"-MN={n}", "--block-size:32",
          f"--output:{path}", *options)
    # Normal process writes 24-bit PCM. Allow one quantization step against the float comparison render.
    with wave.open(str(path), "rb") as audio:
        require(audio.getparams()[:4] == (1, 3, 44100, 64), f"Unexpected process format: {path}")
        data = audio.readframes(64)
    pcm = [int.from_bytes(data[i:i+3], "little", signed=True) for i in range(0, len(data), 3)]
    require(len(pcm) == 64 and all(abs(a - b * 8388608) <= 1 for a, b in zip(pcm, expected)),
            f"Separate process differs from batch: {path}")


def sweep(exe, cwd, native):
    names = ["jit", "cpp", "debug"] if native else ["jit", "debug"]
    args = ["launch", "--input:*/Meter.snex", "--config:sweep", "--backends:" + ",".join(names), "--time-report"]
    if not native:
        args.append("-DSHIFT=0")
    runs = agent(exe, cwd, *args, "--output:captures/{input}-{scenario}-{backend}.wav")["runs"]
    require([r["input"] for r in runs] == list(INPUTS), f"Wrong inputs: {runs}")
    files = set()
    for bias, run in enumerate(runs):
        def count(name):
            return sum(p["calls"] for p in run["profiles"] if p["errorMessage"] == name)

        require(count("compilation") == 2, f"Expected one JIT and one interpreter compilation: {run['profiles']}")
        require(count("binding native instance") == (3 if native else 0), "Wrong native instance count")
        require([s["scenario"] for s in run["scenarios"]] == [0, 1, 2], "Incomplete sweep")
        uri = run["input"]
        options = [] if native else ["-DSHIFT=0", *(["--wrap-node"] if bias else [])]
        if not native:
            agent(exe, cwd, "compile", f"--input:{uri}", *options)
        for case, n in zip(run["scenarios"], CASES):
            require([b["backend"] for b in case["backends"]] == names, "Wrong backend order")
            for backend in case["backends"]:
                path = Path(backend["outputFile"])
                require(path.parent == cwd / "captures" and path not in files, f"Unexpected output: {path}")
                require(path.name.endswith(f"-{case['scenario']}-{backend['backend']}.wav"), f"Ambiguous name: {path}")
                files.add(path)
                # Independent oracle: external PCM level + DSP block count + JS level + per-input bias.
                expected = tuple(n / 16 + (i // 32 + 1 + n + bias) / 32 for i in range(64))
                rendered = samples(path)
                require(rendered == expected, f"Unexpected samples or leaked state: {path}")
                verify_single(exe, cwd, uri, backend["backend"], case["scenario"], n, rendered, options)
            if not native:
                snob = Path(uri).with_suffix(".snob").as_posix()
                verify_single(exe, cwd, snob, "snob", case["scenario"], n, expected, [])
    require(files == set((cwd / "captures").glob("*.wav")), "Unexpected artifacts on success")
    for short in (False, True):
        extra = ["--fail-fast"] if short else []
        failed = agent(exe, cwd, *args, "-MFAIL=2", "--no-output", *extra, fail=True)["runs"]
        require(len(failed) == (1 if short else 2), "Unexpected failed batch length")
        for run in failed:
            codes = [s["exitCode"] for s in run["scenarios"]]
            require(codes == ([0, 1] if short else [0, 1, 0]), f"Wrong scenario failure sequence: {codes}")
    require(not (cwd / "renders").exists(), "--no-output wrote failure artifacts")
    print(f"Verified {len(files)} renders, isolated state, compile counts and failure handling: {names}")
    if not native:
        return

    # The runner has SHIFT=0 baked in. Make only the middle case disagree on the two SNEX backends.
    runs = agent(exe, cwd, *args, "-DSHIFT=1", fail=True)["runs"]
    artifacts = set()
    require(len(runs) == 2, "Missing input after mismatch")
    for run in runs:
        require([s["exitCode"] for s in run["scenarios"]] == [0, 1, 0], "Unexpected mismatch sequence")
        for backend in run["scenarios"][1]["backends"]:
            artifacts.add(Path(backend["outputFile"]))
            if backend["backend"] == "cpp":
                diff = Path(backend["differenceFile"])
                artifacts.add(diff)
                require(backend["firstMismatch"] == "channel 0 sample 0", f"Wrong mismatch: {backend}")
                require(samples(diff) == (-1 / 32,) * 32 + (-2 / 32,) * 32, f"Wrong difference: {diff}")
    require(len(artifacts) == 8 and artifacts == set((cwd / "renders").glob("*.wav")), "Wrong failure artifacts")
    print("Verified native mismatch diagnostics and 8 failure-only artifacts.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True, help="Dedicated project directory, retained after testing")
    parser.add_argument("--build", action="store_true", help="Maintainer: also build and run the native Debug project")
    args = parser.parse_args()
    output = args.output.resolve()
    compiler = debug_build()[1]
    root = Path(__file__).resolve().parents[2]
    with tempfile.TemporaryDirectory(prefix="SNEX sweep sources ") as tmp:
        folder = Path(tmp).resolve()
        fixtures(compiler, folder)
        sweep(compiler, folder, False)
        command = [compiler, "export", "--input:*/Meter.snex", "--wrap-node:wrapped/*.snex", "-DSHIFT=0",
                   "--optimizations:O0", f"--output:{output}", f"--hise-path:{root}", "--build-config:Debug"]
        if args.build:
            command.append("--build")
        subprocess.run(command, cwd=folder, check=True)
    if args.build:
        with tempfile.TemporaryDirectory(prefix="SNEX sweep audio ") as tmp:
            folder = Path(tmp).resolve()
            signals(folder)
            sweep(debug_runner(output), folder, True)
    else:
        print(f"Generated {output}. Pass --build for native verification.")


if __name__ == "__main__":
    main()
