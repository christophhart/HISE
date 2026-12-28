"""Build the existing Windows Debug target and summarize Hizywizard fixtures."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parent
VS = ROOT / 'Builds' / 'VisualStudio2026'
SOLUTION = VS / 'hizywizard.sln'
EXE = VS / 'x64' / 'Debug' / 'ConsoleApp' / 'hizywizard.exe'
LOGS = ROOT / 'Builds' / 'logs'
SUITES = ('parser', 'native', 'discovery', 'generation', 'binding')


def find_msbuild():
	base = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'))
	vswhere = base / 'Microsoft Visual Studio' / 'Installer' / 'vswhere.exe'
	if vswhere.is_file():
		result = subprocess.run(
			[vswhere, '-latest', '-products', '*', '-requires', 'Microsoft.Component.MSBuild',
			 '-property', 'installationPath', '-utf8'], capture_output=True, encoding='utf-8-sig', errors='replace')
		if result.returncode == 0 and result.stdout.strip():
			path = Path(result.stdout.strip()) / 'MSBuild' / 'Current' / 'Bin' / 'MSBuild.exe'
			if path.is_file():
				return path
	path = shutil.which('MSBuild.exe')
	if not path:
		raise RuntimeError('MSBuild not found. Use a Visual Studio Developer Command Prompt.')
	return path


def run(command, log, verbose):
	with log.open('wb') as stream:
		code = subprocess.call(command, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT)
	text = log.read_text(encoding='utf-8-sig', errors='replace')
	if verbose:
		print(text, end='')
	return code, text


def show_failure(text, log, pattern):
	lines = text.splitlines()
	matches = list(dict.fromkeys(line.strip() for line in lines if re.search(pattern, line, re.I)))
	for line in (matches or lines[-12:])[:20]:
		print(line[:500])
	print(f'Full log: {log}')


def summarize(text):
	counts = {name: [0, 0] for name in SUITES}
	for status, name in re.findall(r'^(PASS|FAIL) (\w+)(?=[:/\\]|$)', text, re.M):
		if name in counts:
			counts[name][0] += status == 'PASS'
			counts[name][1] += 1
	for name, (passed, total) in counts.items():
		if total:
			print(f'{name.capitalize() + ":":12}{passed}/{total} passed')
	totals = re.findall(r'^(\d+)/(\d+) passed$', text, re.M)
	if totals:
		passed, total = map(int, totals[-1])
		print(f'Total:      {passed}/{total} passed')
		return total > 0 and passed == total
	return False


def main():
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--suite', choices=SUITES, help='Run one suite instead of all suites')
	parser.add_argument('--no-build', action='store_true', help='Reuse the existing Debug executable')
	parser.add_argument('--verbose', action='store_true', help='Also print full build and test logs')
	args = parser.parse_args()
	LOGS.mkdir(parents=True, exist_ok=True)
	if not args.no_build:
		if not SOLUTION.is_file():
			raise RuntimeError(f'Missing {SOLUTION}. Ask the maintainer to generate the solution.')
		start = time.monotonic()
		log = LOGS / 'build.log'
		code, text = run([find_msbuild(), SOLUTION, '/t:Build', '/m', '/nologo', '/v:normal',
		                  '/p:Configuration=Debug', '/p:Platform=x64'], log, args.verbose)
		print(f'Build: {"FAILED" if code else "OK"} ({time.monotonic() - start:.1f}s)')
		if code:
			show_failure(text, log, r'\berror\b')
			return code

	if not EXE.is_file():
		raise RuntimeError(f'Missing {EXE}. Build Debug before using --no-build.')
	log = LOGS / 'test.log'
	code, text = run([EXE, '--test:' + args.suite if args.suite else '--test'], log, args.verbose)
	complete = summarize(text)
	if code or not complete:
		show_failure(text, log, r'^FAIL ')
		return code or 2
	return 0


if __name__ == '__main__':
	try:
		sys.exit(main())
	except (OSError, RuntimeError) as error:
		print(error, file=sys.stderr)
		sys.exit(2)
