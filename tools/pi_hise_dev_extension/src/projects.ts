import { createHash, randomUUID } from "node:crypto";
import {
	linkSync, lstatSync, mkdirSync, readdirSync, readFileSync, renameSync,
	rmdirSync, unlinkSync, writeFileSync,
} from "node:fs";
import { homedir, hostname } from "node:os";
import { join } from "node:path";
import { plainDirectory, runtime, storage } from "./storage";

export const documentNames = ["PLAN.md", "FUTURE.md", "SPEC.md", "HISTORY.md"] as const;
export type Draft = { "PLAN.md": string; "FUTURE.md": string; "SPEC.md"?: string; "HISTORY.md"?: string };

export function projectId(input: string): string {
	if (!/^[a-z0-9][a-z0-9_-]{0,62}$/.test(input)
		|| /^(con|prn|aux|nul|com[1-9]|lpt[1-9])$/.test(input)) {
		throw new Error("Use a flat lowercase project name, e.g. /project snex-deployment");
	}
	return input;
}

function directory(path: string, create: boolean) {
	if (create) {
		try { mkdirSync(path); }
		catch (error) { if ((error as NodeJS.ErrnoException).code !== "EEXIST") throw error; }
	}
	if (!lstatSync(path).isDirectory()) throw new Error(`Not a plain directory: ${path}`);
}

export function projectPath(root: string, name: string, create = false) {
	const { projectRoot } = storage(root);
	return plainDirectory(root, name ? `${projectRoot}/${projectId(name)}` : projectRoot, create);
}

export function projectCompletions(root: string, prefix: string) {
	const names: string[] = [];
	function visit(name: string) {
		try {
			const entries = readdirSync(projectPath(root, name), { withFileTypes: true });
			if (name && name.startsWith(prefix) && ["PLAN.md", "FUTURE.md"].every(file =>
				entries.some(entry => entry.name === file && entry.isFile()))) {
				names.push(name);
			}
			if (name) return;
			for (const entry of entries) {
				if (entry.isDirectory() && entry.name.startsWith(prefix)) visit(entry.name);
			}
		} catch {
			// Invalid project IDs and inaccessible directories should not interrupt typing.
		}
	}
	visit("");
	return names.length ? names.sort().map(value => ({ value, label: value })) : null;
}

function confirmedDead(file: string): boolean {
	const info = JSON.parse(readFileSync(file, "utf8"));
	if (info.host !== hostname() || !Number.isSafeInteger(info.pid) || info.pid <= 0) return false;
	try { process.kill(info.pid, 0); }
	catch (error) { return (error as NodeJS.ErrnoException).code === "ESRCH"; }
	return false;
}

// Only the unique marker's remover can retire a lock. Never recursively delete a
// lock, even on failed acquisition: an empty or malformed lock is ambiguous.
function acquire(lock: string, session: string) {
	const marker = join(lock, randomUUID());
	try { mkdirSync(lock); }
	catch (error) {
		if ((error as NodeJS.ErrnoException).code !== "EEXIST") throw error;
		directory(lock, false);
		const names = readdirSync(lock);
		const old = join(lock, names[0] ?? "");
		if (names.length !== 1 || !/^[a-f0-9-]{36}$/.test(names[0]) || !lstatSync(old).isFile()
			|| !confirmedDead(old)) throw new Error("Project is in use or its owner cannot be verified.");
		unlinkSync(old);
		rmdirSync(lock);
		mkdirSync(lock);
	}
	const data = JSON.stringify({ session, host: hostname(), pid: process.pid });
	try { writeFileSync(marker, data, { flag: "wx", mode: 0o600 }); }
	catch (error) {
		// We own the newly-created directory; never remove a different owner's marker.
		if (lstatSync(marker, { throwIfNoEntry: false })?.isFile()) unlinkSync(marker);
		rmdirSync(lock);
		throw error;
	}
	return marker;
}

export function receiptPath(dir: string, id: string, kind: "review" | "approval" | "diagnostic") {
	const hash = (value: string) => createHash("sha256").update(value).digest("hex");
	return join(homedir(), ".pi", "hise-authorization", hash(dir), `${hash(id)}.${kind}`);
}

export function lockGraph(root: string, name: string) {
	const lock = join(runtime(root), ".graph-lock");
	const marker = acquire(lock, name);
	return () => { unlinkSync(marker); rmdirSync(lock); };
}

export function openProject(root: string, name: string, session: string, create: boolean) {
	const fresh = create && !lstatSync(join(projectPath(root, "", true), projectId(name)), { throwIfNoEntry: false });
	const dir = projectPath(root, projectId(name), create);
	const local = plainDirectory(runtime(root), name, true);
	const lock = join(local, ".hise-owner");
	const marker = acquire(lock, session);
	let released = false;

	function checkOwner() {
		if (released || projectPath(root, name, false) !== dir || plainDirectory(runtime(root), name) !== local) throw new Error("Project binding changed.");
		directory(lock, false);
		if (!lstatSync(marker).isFile()) throw new Error("Lost project ownership.");
	}

	function readPlan(allowBlank = false): string | undefined {
		checkOwner();
		const present = documentNames.filter(file => {
			const stat = lstatSync(join(dir, file), { throwIfNoEntry: false });
			if (stat && !stat.isFile()) throw new Error(`Unsafe project document: ${file}`);
			return !!stat;
		});
		if (!present.length && create && allowBlank) return undefined;
		if (!present.includes("PLAN.md") || !present.includes("FUTURE.md")) {
			throw new Error("Incomplete project: expected PLAN.md and FUTURE.md. No documents overwritten.");
		}
		return readFileSync(join(dir, "PLAN.md"), "utf8");
	}

	function initialize(draft: Draft & { "PROPOSAL.md"?: string }, publish?: () => void) {
		if (readPlan(true) !== undefined) throw new Error("Project already exists.");
		const created: (keyof typeof draft)[] = [];
		try {
			// PLAN is the last file published. Never overwrite a concurrently created file.
			for (const file of ["PROPOSAL.md", "FUTURE.md", "SPEC.md", "HISTORY.md", "PLAN.md"] as const) {
				if (draft[file] === undefined) continue;
				writeFileSync(join(dir, file), draft[file], { flag: "wx", mode: file === "PROPOSAL.md" ? 0o444 : 0o666 });
				created.push(file);
			}
			publish?.();
		} catch (error) {
			checkOwner();
			for (const file of created) {
				const path = join(dir, file);
				if (lstatSync(path, { throwIfNoEntry: false })?.isFile() && readFileSync(path, "utf8") === draft[file]) {
					unlinkSync(path);
				}
			}
			throw error;
		}
	}

	function release() {
		if (released) return;
		checkOwner();
		unlinkSync(marker);
		if (fresh && !readdirSync(dir).length) rmdirSync(dir);
		released = true;
		rmdirSync(lock);
	}

	function prepareHandoff() {
		checkOwner();
		const file = join(local, "HANDOFF.md");
		function read() {
			const stat = lstatSync(file, { throwIfNoEntry: false });
			if (!stat) return undefined;
			if (!stat.isFile()) throw new Error("Unsafe HANDOFF.md");
			return readFileSync(file, "utf8");
		}
		const previous = read();
		return (summary: string) => {
			checkOwner();
			if (read() !== previous) throw new Error("HANDOFF.md changed while drafting. Reset cancelled.");
			const temp = join(local, `.handoff-${randomUUID()}`);
			const backup = previous === undefined ? undefined : `${temp}.previous`;
			try {
				writeFileSync(temp, summary, { flag: "wx", mode: 0o600 });
				if (backup) {
					linkSync(file, backup);
					renameSync(temp, file);
				} else linkSync(temp, file);
			} finally {
				if (lstatSync(temp, { throwIfNoEntry: false })) unlinkSync(temp);
			}
			// Disk and Pi's session log cannot share a transaction. Keep the prior
			// file recoverable until Pi confirms the matching compaction entry.
			return (committed: boolean) => {
				checkOwner();
				if (committed) {
					if (backup) unlinkSync(backup);
				} else if (read() !== summary) {
					throw new Error(`Concurrent handoff edit. Previous file: ${backup ?? "none"}`);
				} else if (backup) renameSync(backup, file);
				else unlinkSync(file);
			};
		};
	}

	function interviewSnapshot() {
		const plan = readPlan()!;
		const future = readFileSync(join(dir, "FUTURE.md"), "utf8");
		const spec = join(dir, "SPEC.md");
		const contracts = lstatSync(spec, { throwIfNoEntry: false }) ? readFileSync(spec, "utf8") : "";
		return { plan, future, contracts };
	}

	function saveInterview(before: ReturnType<typeof interviewSnapshot>, plan: string, future: string) {
		const now = interviewSnapshot();
		if (before.plan !== now.plan || before.future !== now.future || before.contracts !== now.contracts) {
			throw new Error("Project changed. Resume with /interview before answering again.");
		}
		// FUTURE is authoritative. If the PLAN mirror fails, resuming repairs it.
		for (const [file, text, previous] of [["FUTURE.md", future, before.future], ["PLAN.md", plan, before.plan]]) {
			if (text === previous) continue;
			const temp = join(dir, `.interview-${randomUUID()}`);
			writeFileSync(temp, text, { flag: "wx", mode: 0o600 });
			try {
				checkOwner();
				renameSync(temp, join(dir, file));
			} finally {
				if (lstatSync(temp, { throwIfNoEntry: false })) unlinkSync(temp);
			}
		}
	}

	return { name, dir, local, readPlan, initialize, release, prepareHandoff, interviewSnapshot, saveInterview };
}
