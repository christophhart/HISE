"""Per-build concurrency for the SNEX macOS build scripts."""

import os
import subprocess
import sys


def xcode_job_args():
    jobs = os.environ.get("HISE_BUILD_JOBS", "").strip()
    if jobs:
        if jobs.isascii() and jobs.isdecimal() and int(jobs) > 0:
            return ["-jobs", jobs]
        print("Ignoring HISE_BUILD_JOBS: expected a positive integer.", file=sys.stderr)

    try:
        result = subprocess.run(
            ["/usr/bin/defaults", "read", "com.apple.dt.Xcode",
             "IDEBuildOperationMaxNumberOfConcurrentCompileTasks"],
            capture_output=True, text=True,
        )
    except OSError:
        return []

    jobs = result.stdout.strip()
    if result.returncode == 0 and jobs.isascii() and jobs.isdecimal() and int(jobs) > 0:
        return ["-jobs", jobs]
    return []
