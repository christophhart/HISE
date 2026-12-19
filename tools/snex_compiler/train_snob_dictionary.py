"""Measure SNOB dictionaries on repository fixtures. Requires Python 3.14 and the Debug CLI.

Use --write SIZE only when intentionally replacing the shared dictionary. Rebuild both
producer and consumer afterwards. The dictionary can contain verbatim training bytes.
"""
import argparse
from compression import zstd
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import re
import statistics
import struct
import subprocess
import tempfile
import time

from buildandtest import debug_build

ROOT = Path(__file__).resolve().parents[2]
FIXTURES = ROOT / 'tools/snex_playground/test_files'
HEADER = ROOT / 'hi_snex/snex_mir_runtime/SnobDictionary.inc'
SIZES = (1024, 2048, 4096, 8192)


def current_dictionary():
    if HEADER.exists():
        data = bytes(int(x) for x in re.findall(r'\d+', HEADER.read_text(encoding='ascii')))
        return zstd.ZstdDict(data)


def payload(artifact, dictionary):
    size, = struct.unpack_from('<I', artifact, 8)
    frame = artifact[52 + size:]
    if zstd.get_frame_info(frame).dictionary_id:
        return zstd.decompress(frame, zstd_dict=dictionary)
    return zstd.decompress(frame)


def collect(exe, path, dictionary):
    text = path.read_text(encoding='utf-8-sig', errors='replace')
    if 'error: ""' not in text or 'END_TEST_DATA' not in text:
        return None
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / 'Sample.snex'
        source.write_text(text, encoding='utf-8', newline='\n')
        run = subprocess.run([exe, 'compile', '--input:Sample.snex'], cwd=tmp, capture_output=True, timeout=30)
        if run.returncode:
            return None  # Not every playground fixture is a standalone CLI program.
        return payload(source.with_suffix('.snob').read_bytes(), dictionary)


def measure(test, dictionary=None):
    frames = [zstd.compress(s, level=3, zstd_dict=dictionary) for s in test]
    timings = []
    for _ in range(31):
        start = time.perf_counter_ns()
        decoded = [zstd.decompress(f, zstd_dict=dictionary) for f in frames]
        timings.append((time.perf_counter_ns() - start) / len(test) / 1000)
        assert decoded == test
    print(f'{len(dictionary) if dictionary else 0:5} bytes dictionary: {sum(map(len, frames)):6} bytes, '
          f'{timings[0]:.2f} us first batch, {statistics.median(timings[1:]):.2f} us median per file')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', type=int, choices=SIZES)
    args = parser.parse_args()
    exe = debug_build()[1]
    dictionary = current_dictionary()
    paths = sorted(FIXTURES.rglob('*.h'), key=lambda p: p.relative_to(FIXTURES).as_posix())
    with ThreadPoolExecutor(max_workers=4) as pool:
        samples = list(pool.map(lambda p: collect(exe, p, dictionary), paths))
    train, test = [], []
    for sample in sorted(set(filter(None, samples))):
        (test if hashlib.sha256(sample).digest()[0] < 51 else train).append(sample)
    print(f'{len(train)} training, {len(test)} held out, {sum(map(len, train))} training bytes, zstd {zstd.zstd_version}')
    if len(train) < 100 or len(test) < 20:
        raise RuntimeError('Insufficient standalone fixtures')
    measure(test)
    for size in SIZES:
        trained = zstd.train_dict(train, size)
        measure(test, trained)
        if args.write == size:
            data = trained.dict_content
            lines = [','.join(map(str, data[i:i+24])) + ',\n' for i in range(0, len(data), 24)]
            HEADER.write_text(''.join(lines), encoding='ascii', newline='\n')
            print('Wrote', HEADER, 'ID', trained.dict_id)


if __name__ == '__main__':
    main()
