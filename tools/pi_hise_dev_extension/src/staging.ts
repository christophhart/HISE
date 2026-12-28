import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { spawnSync } from "node:child_process";
import { createHash, randomUUID } from "node:crypto";
import { lstatSync, mkdtempSync, readFileSync, realpathSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { basename, isAbsolute, join, relative, sep } from "node:path";
import type { openProject } from "./projects";

// Keep evidence in the local branch and mirror unfinished implementation slices
// in private runtime storage for pickup. Never publish pre-edit contents.
const marker = "hise-stage-v1";
const limit = 2 * 1024 * 1024;
type Project = ReturnType<typeof openProject>;
type Change = { path: string; before: string | null; after: string };
type Evidence = { dir: string; slice: string; path: string; index: string; before: string | null;
	after: string; problem?: string };
const digest = (text: string) => createHash("sha256").update(text).digest("hex");

function git(root: string, args: string[], input?: string, allowed = [0]) {
	const env = { ...process.env, GIT_LITERAL_PATHSPECS: "1", GIT_OPTIONAL_LOCKS: "0", LC_ALL: "C" };
	for (const key of ["GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_COMMON_DIR", "GIT_PREFIX"]) {
		if (process.env[key]) throw new Error(`Unexpected ${key}; stage manually.`);
	}
	const result = spawnSync("git", ["--no-pager", "-c", "core.fsmonitor=false", ...args], {
		cwd: root, env, input, timeout: 10000, maxBuffer: 8 * limit, windowsHide: true,
	});
	if (result.error || result.status === null || !allowed.includes(result.status)) {
		throw new Error(result.error?.message ?? (result.stderr?.toString().trim().slice(0, 300) || "Git operation failed"));
	}
	const text = result.stdout.toString("utf8");
	if (!Buffer.from(text).equals(result.stdout)) throw new Error("Non-UTF-8 Git data");
	return text;
}

function repository(root: string) {
	if (realpathSync(git(root, ["rev-parse", "--show-toplevel"]).trimEnd()) !== root) throw new Error("Wrong Git root");
	if (git(root, ["ls-files", "-u", "-z"])) throw new Error("Unresolved merge; stage manually");
}

function filename(root: string, path: string) {
	const name = relative(root, path).split(sep).join("/");
	if (!name || isAbsolute(name) || name.startsWith(".") || /[^a-zA-Z0-9_./ +@()-]/.test(name)
		|| /(?:^|\/)\.git(?:\/|$)/i.test(name)) throw new Error("Unsupported path");
	return name;
}

function disk(path: string) {
	const stat = lstatSync(path, { throwIfNoEntry: false });
	if (!stat) return null;
	if (!stat.isFile() || stat.nlink !== 1 || realpathSync(path) !== path || stat.size > limit) {
		throw new Error("Not a small plain file");
	}
	const bytes = readFileSync(path);
	const text = bytes.toString("utf8");
	if (text.includes("\0") || !Buffer.from(text).equals(bytes)) throw new Error("Not plain UTF-8 text");
	return text;
}

function indexEntry(root: string, name: string) {
	const row = git(root, ["ls-files", "--stage", "-z", "--", name]);
	if (!row) return "";
	const match = /^(100644|100755) ([0-9a-f]+) 0\t([^\0]+)\0$/.exec(row);
	if (!match || match[3] !== name) throw new Error("Unsupported index entry");
	return match[2];
}

// Construct only the observed delta, never `git add <path>`. Git applies the result to the index alone.
function patch(root: string, name: string, change: Change, oid: string, skipped: string[]) {
	const { path, before, after } = change;
	if (disk(path) !== after) throw new Error("Working copy changed");
	if (before === after) return "";
	if (before === null) {
		if (oid || (git(root, ["rev-parse", "--verify", "--quiet", "HEAD"], undefined, [0, 1])
			&& git(root, ["ls-tree", "-z", "HEAD", "--", name]))) throw new Error("Existing or staged deletion");
		if (git(root, ["check-ignore", "--", name], undefined, [0, 1])) throw new Error("Ignored file");
	} else if (!oid) throw new Error("Pre-existing untracked file or staged deletion");
	const attrs = git(root, ["check-attr", "filter", "working-tree-encoding", "eol", "ident", "--", name]);
	if (attrs.trimEnd().split("\n").some(line => !/: (unspecified|unset)$/.test(line)) || after.includes("\r\n")) {
		throw new Error("Review Git content conversions manually");
	}
	const indexed = oid ? git(root, ["cat-file", "blob", oid]) : "";
	if (indexed.includes("\0")) throw new Error("Binary index entry");
	const temp = mkdtempSync(join(tmpdir(), "hise-stage-"));
	try {
		const left = join(temp, "before"), right = join(temp, "after");
		writeFileSync(left, before ?? "", { mode: 0o600 });
		writeFileSync(right, after, { mode: 0o600 });
		const diff = git(root, ["diff", "--no-index", "--no-ext-diff", "--no-textconv", "--no-color", "-U3",
			"--", left, right], undefined, [1]);
		const hunks = diff.split(/(?=^@@ -\d)/m).slice(1);
		if (!hunks.length) throw new Error("No text hunks");
		const safe = hunks.filter(hunk => {
			if (before === null || before === indexed) return true;
			// With mixed edits require a unique, unchanged context in both versions.
			const old = hunk.split("\n").slice(1).filter(s => /^[ -]/.test(s)).map(s => s.slice(1) + "\n").join("");
			const unique = (text: string) => {
				const pos = text.indexOf(old);
				return pos >= 0 && (!pos || text[pos - 1] === "\n") && text.lastIndexOf(old) === pos;
			};
			if (old && unique(before) && unique(indexed) && !hunk.includes("\\ No newline")) return true;
			skipped.push(`${name}: overlapping or ambiguous hunk ${hunk.split("\n")[0]}`);
			return false;
		});
		if (!safe.length) return "";
		const mode = lstatSync(path).mode & 0o111 ? "100755" : "100644";
		return `diff --git a/${name} b/${name}\n` + (before === null ? `new file mode ${mode}\n--- /dev/null\n` : `--- a/${name}\t\n`)
			+ `+++ b/${name}\t\n` + safe.join("");
	} finally { rmSync(temp, { recursive: true, force: true }); }
}

function expected(tool: string, input: Record<string, unknown>, before: string | null) {
	if (tool === "write" && typeof input.content === "string") return input.content;
	if (before === null || !Array.isArray(input.edits)) throw new Error("Unknown edit");
	const edits = input.edits.map(({ oldText, newText }) => {
		const at = before.indexOf(oldText);
		if (!oldText || at < 0 || before.lastIndexOf(oldText) !== at || typeof newText !== "string") {
			throw new Error("Edit does not match exactly");
		}
		return { at, end: at + oldText.length, newText };
	}).sort((a, b) => b.at - a.at);
	let text = before, boundary = before.length;
	for (const edit of edits) {
		if (edit.end > boundary) throw new Error("Overlapping edits");
		text = text.slice(0, edit.at) + edit.newText + text.slice(edit.end);
		boundary = edit.at;
	}
	return text;
}

export function activeBatch(ctx: ExtensionContext, owner: Project) {
	for (const entry of ctx.sessionManager.getBranch().reverse()) {
		if (entry.type !== "custom" || entry.customType !== "hise-active-batch") continue;
		const data = entry.data as { project?: string; ids: string[]; slice?: string };
		if ((data.project ?? owner.name) === owner.name) return data;
	}
}

export function pendingSlice(ctx: ExtensionContext, owner: Project) {
	const slice = activeBatch(ctx, owner)?.slice;
	if (!slice) return "";
	// The latest record without a path closes the slice until another observed edit.
	for (const entry of ctx.sessionManager.getBranch().reverse()) {
		if (entry.type !== "custom" || entry.customType !== marker) continue;
		const data = entry.data as Evidence;
		if (data.dir === owner.dir && data.slice === slice) return data.path ? slice : "";
	}
	return "";
}

export function checkpointSubject(verb: string, project: string, ids: string[], summary: string) {
	const milestones = [...new Set(ids)];
	const prefix = milestones.length ? `${project}#${milestones.join(",")}` : project;
	const sentence = summary.trim().split(/[.!?](?:\s|$)/, 1)[0].replace(/^implemented\s+/i, "");
	const detail = sentence.length > 86 ? sentence.slice(0, 83).replace(/\s+\S*$/, "") + "..." : sentence;
	return `${prefix}: ${detail || verb}`;
}

export function staging(pi: ExtensionAPI, root: string) {
	const pending = new Map<string, { evidence: Evidence; expected: string; owner: Project }>();
	function journal(owner: Project, slice: string) {
		return join(owner.local, `stage-${digest(slice)}.json`);
	}
	function savedEvidence(owner: Project, slice: string): Evidence[] {
		const file = journal(owner, slice);
		if (!slice || !lstatSync(file, { throwIfNoEntry: false })?.isFile()) return [];
		const records: Evidence[] = JSON.parse(readFileSync(file, "utf8"));
		if (!records.every(e => e.dir === owner.dir && e.slice === slice && typeof e.path === "string")) {
			throw new Error("Invalid staging checkpoint");
		}
		return records;
	}
	function paths(owner: Project, slice: string) {
		return [...new Set(savedEvidence(owner, slice).map(e => relative(root, e.path).split(sep).join("/")))];
	}
	function restore(owner: Project, slice: string) {
		for (const evidence of savedEvidence(owner, slice)) pi.appendEntry(marker, evidence);
	}
	pi.on("agent_end", () => pending.clear());
	pi.on("session_shutdown", () => pending.clear());
	pi.on("tool_result", event => {
		const saved = pending.get(event.toolCallId);
		pending.delete(event.toolCallId);
		if (!saved || event.isError) return;
		const { evidence, expected } = saved;
		try {
			if (disk(evidence.path) !== expected) evidence.problem = "Result differs from requested edit";
		} catch (error) { evidence.problem = String(error); }
		pi.appendEntry(marker, evidence);
		if (/^[a-f0-9-]{36}$/.test(evidence.slice)) {
			const file = journal(saved.owner, evidence.slice);
			const temp = `${file}.${randomUUID()}`;
			const records = savedEvidence(saved.owner, evidence.slice);
			writeFileSync(temp, JSON.stringify([...records, evidence]), { flag: "wx", mode: 0o600 });
			renameSync(temp, file);
		}
	});
	function watch(owner: Project, slice: string, id: string, path: string, tool: string, input: Record<string, unknown>) {
		const evidence: Evidence = { dir: owner.dir, slice, path, index: "", before: null, after: "" };
		let result = "";
		try {
			const name = filename(root, path);
			evidence.before = disk(path);
			result = expected(tool, input, evidence.before);
			evidence.after = digest(result);
			evidence.index = indexEntry(root, name);
		} catch (error) { evidence.problem = String(error); }
		pending.set(id, { evidence, expected: result, owner });
	}
	function finish(ctx: ExtensionContext, owner: Project, slice: string, title: string, docs: Change[] = [], retryOnFailure = false) {
		let retry = false;
		const skipped: string[] = [];
		try {
			if (!ctx.isProjectTrusted() || realpathSync(ctx.cwd) !== root) throw new Error("Untrusted repository");
			owner.readPlan();
			const history = new Map<string, Evidence>();
			for (const entry of ctx.sessionManager.getBranch()) {
				if (entry.type !== "custom" || entry.customType !== marker) continue;
				const data = entry.data as Evidence;
				if (data.dir !== owner.dir || data.slice !== slice) continue;
				if (!data.path) { history.clear(); continue; }
				const first = history.get(data.path);
				if (!first) history.set(data.path, { ...data });
				else {
					if (data.problem || data.index !== first.index || data.before === null || digest(data.before) !== first.after) {
						first.problem = "Intervening changes";
					}
					first.after = data.after;
				}
			}
			if (!history.size && !docs.length) return;
			repository(root);
			const stat = () => git(root, ["diff", "--cached", "--no-ext-diff", "--no-textconv", "--stat", "--no-color"]);
			const prior = stat();
			const names = () => git(root, ["diff", "--cached", "--name-only", "-z", "--no-ext-diff", "--no-textconv"])
				.split("\0").filter(Boolean);
			const previous = new Set(names());
			const changes = [...docs];
			for (const e of history.values()) {
				try {
					if (e.problem) throw new Error(e.problem);
					const after = disk(e.path);
					if (after === null || digest(after) !== e.after) throw new Error("Working copy changed");
					changes.push({ path: e.path, before: e.before, after });
				} catch (error) { skipped.push(`${e.path}: ${error}`); }
			}
			const patches = new Map<string, { text: string; oid: string; change: Change }>();
			for (const change of changes) {
				try {
					const name = filename(root, change.path);
					const oid = indexEntry(root, name);
					const evidence = history.get(change.path);
					if (evidence && evidence.index !== oid) throw new Error("Staged contents changed");
					const text = patch(root, name, change, oid, skipped);
					if (text) {
						git(root, ["apply", "--cached", "--whitespace=nowarn", "--check", "-"], text);
						patches.set(name, { text, oid, change });
					}
				} catch (error) {
					if (retryOnFailure && /index\.lock|unable to lock|could not lock|timed out|ETIMEDOUT/i.test(String(error))) {
						throw error;
					}
					skipped.push(`${change.path}: ${error}`);
				}
			}
			if (patches.size) {
				const input = [...patches.values()].map(p => p.text).join("");
				const args = ["apply", "--cached", "--whitespace=nowarn"];
				git(root, [...args, "--check", "-"], input);
				for (const [name, p] of patches) {
					if (indexEntry(root, name) !== p.oid || disk(p.change.path) !== p.change.after) {
						throw new Error(`${name} changed during staging`);
					}
				}
				git(root, [...args, "-"], input);
			}
			const total = stat();
			const paths = names();
			const other = paths.filter(p => previous.has(p) || !patches.has(p));
			const areas = [...new Set(other.map(p => p.includes("/") ? p.split("/")[0] : basename(p)))];
			// Slice-only syncs supply a verb and project but no document summary.
			const batch = slice && !title.includes(":") ? activeBatch(ctx, owner) : undefined;
			const subject = title.includes(":") ? title : checkpointSubject(title.split(" ")[0], owner.name,
				batch && batch.slice === slice ? batch.ids : [], "");
			const suggestion = subject.replace(/[^ -~]/g, " ");
			const body = areas.length ? `\n\nAlso staged: ${areas.slice(0, 4).join(", ")}`
				+ (areas.length > 4 ? ` and ${areas.length - 4} more areas` : "") : "";
			ctx.ui.notify([`Staged this checkpoint: ${[...patches.keys()].join(", ") || "none"}`,
				`Previously staged:\n${prior || "(none)"}`, `Entire staged set:\n${total || "(empty)"}`,
				...skipped.map(s => `Manual review: ${s}`), ...(patches.size && paths.length ? [`Suggested commit:\n${suggestion}${body.replace(/[^ -~\n]/g, " ")}`] : [])
			].join("\n"), skipped.length ? "warning" : "info");
		} catch (error) {
			if (retryOnFailure) {
				retry = true;
				throw new Error(`Staging failed: ${error}. Slice retained. Retry /sync or delivery; review documents manually.`);
			}
			ctx.ui.notify(`Check staging manually: ${error}\n${skipped.join("\n")}`, "warning");
		} finally {
			if (slice && !retry) {
				pi.appendEntry(marker, { dir: owner.dir, slice });
				rmSync(journal(owner, slice), { force: true });
			}
		}
	}
	return { watch, finish, restore, paths };
}
