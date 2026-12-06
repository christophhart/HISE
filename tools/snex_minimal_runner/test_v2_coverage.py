"""Execute every scalar portable fixture through the production shared-input loader.

The original 307-source ledger is an accounting baseline, not a whitelist.
Only explicitly recorded index-policy/catalog rejections are expected negatives.
Unexpected compiler/export/load failures fail the run. Every disposition is
reported by pathname; expected negatives are never counted as execution passes.
"""

import argparse
import json
import subprocess
import sys
from pathlib import Path

from portable_test_helpers import (check_result, execute, parse_portable_fixture,
                                   portable_executable, PLAYGROUND, DIRECTORY, RUNNER)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify-origin", choices=("mac", "win"),
                        help="Only consume artifacts produced on the selected OS")
    options = parser.parse_args()
    exporter = portable_executable(None)
    if exporter is None or not exporter.is_file() or not RUNNER.is_file():
        print("Build both executables first", file=sys.stderr)
        return 2
    consumer = "mac" if sys.platform == "darwin" else "win"
    origin = options.verify_origin or consumer
    output_dir = DIRECTORY / "v2_artifacts" / origin
    output_dir.mkdir(parents=True, exist_ok=True)
    report = {"producer": origin, "consumer": consumer, "passed": [], "index_rejected": {},
              "excluded": {}, "failures": {}}
    ledger = json.loads((DIRECTORY / "portable_corpus.json").read_text(encoding="ascii"))
    baseline = set(ledger["original_sources"])
    rejected = ledger["index_rejections"]
    producer_report = {}
    if options.verify_origin:
        producer_report = json.loads((output_dir / "coverage.json").read_text(encoding="ascii"))
    observed = set()
    for source in sorted((PLAYGROUND / "test_files").rglob("*.h")):
        relative = source.relative_to(PLAYGROUND / "test_files").as_posix()
        spec, reason = parse_portable_fixture(source)
        if reason:
            report["excluded"][relative] = reason
            continue
        observed.add(relative)
        artifact = (output_dir / relative).with_suffix(".snob")
        artifact.parent.mkdir(parents=True, exist_ok=True)
        try:
            if options.verify_origin and relative in rejected:
                evidence = producer_report.get("index_rejected", {}).get(relative, "")
                if rejected[relative]["reason"] not in evidence or artifact.exists():
                    raise RuntimeError("Producer rejection evidence missing or artifact unexpectedly present")
                report["index_rejected"][relative] = evidence
                print(f"REJECT {relative}: {evidence}", flush=True)
                continue
            if not options.verify_origin:
                artifact.unlink(missing_ok=True)
                command = [str(exporter), "--compile", f"--input:{source}",
                           f"--output:{artifact}", "--O:NoDebugCalls"]
                if relative in rejected:
                    # Require an ordinary rejection exit, not a crash, assertion, leak or admission.
                    output = execute(command, expected_returncode=1)
                    reason = rejected[relative]["reason"]
                    if reason not in output or artifact.exists():
                        raise RuntimeError("Expected index rejection mismatch: " + output)
                    report["index_rejected"][relative] = reason
                    print(f"REJECT {relative}: {reason}", flush=True)
                    continue
                execute(command)
            if not artifact.is_file():
                raise RuntimeError("Missing producer artifact: " + str(artifact))
            execute([str(RUNNER), "--validate", f"--file:{artifact}"])
            for executable in (exporter, RUNNER):
                output = execute([str(executable), "--run", f"--file:{artifact}",
                                  f"--entry:{spec['function']}", f"--args:{spec['args']}"])
                check_result(output, spec)
            report["passed"].append(relative)
            print(f"PASS {relative}", flush=True)
        except (RuntimeError, ValueError, subprocess.TimeoutExpired) as error:
            report["failures"][relative] = str(error)
            print(f"FAIL {relative}: {error}", flush=True)
    for relative in sorted(baseline - observed):
        report["failures"][relative] = "Original corpus fixture disappeared or lost scalar metadata"
    report["original_passed"] = len(set(report["passed"]) & baseline)
    report["original_rejected"] = len(set(report["index_rejected"]) & baseline)
    for relative in rejected:
        if relative not in report["index_rejected"]:
            report["failures"].setdefault(relative, "Expected index rejection disappeared")
    report["known_unchecked_source"] = ledger["known_unchecked_source"]
    filename = "coverage.json" if not options.verify_origin else f"verified-on-{consumer}.json"
    (output_dir / filename).write_text(json.dumps(report, indent=2) + "\n", encoding="ascii")
    print(f"Shared SNOB {origin} -> {consumer}: {len(report['passed'])} passed "
          f"({report['original_passed']} original positives), "
          f"{len(report['index_rejected'])} explicit index rejections "
          f"({report['original_rejected']} original), "
          f"{report['original_passed'] + report['original_rejected']}/{len(baseline)} original sources accounted for, "
          f"{len(report['excluded'])} explicitly listed metadata/negative-test exclusions, "
          f"{len(report['failures'])} failed")
    accounted = report["original_passed"] + report["original_rejected"]
    return 1 if report["failures"] or accounted != len(baseline) else 0


if __name__ == "__main__":
    sys.exit(main())
