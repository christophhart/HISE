import { createHash, randomUUID } from "node:crypto";
import { lstatSync, readFileSync, renameSync, unlinkSync, writeFileSync } from "node:fs";
import { join as pathJoin } from "node:path";
import { markdownLines, sectionRange } from "./documents";
import type { openProject } from "./projects";
import { answered, validateRound, type Round } from "./questionnaire";

type Project = ReturnType<typeof openProject>;
export type Snapshot = ReturnType<Project["interviewSnapshot"]>;
export interface Progress {
	decisions: string[];
	deferred: string[];
	pending: string;
	review: string;
	round?: Round;
}

const heading = "### Interview progress";
const footer = "<!-- end interview progress -->";

function render(progress: Progress) {
	return [heading, ...progress.decisions.map(text => `- Decision: ${text}`),
		...progress.deferred.map(text => `- Deferred: ${text}`),
		...(progress.pending ? [`- Pending: ${progress.pending}`] : []),
		...(progress.review ? [`- Review: ${progress.review}`] : []),
		...(progress.round ? [`- Questionnaire: ${JSON.stringify(progress.round)}`] : []), footer];
}

function locate(future: string, id: string) {
	const range = sectionRange(future, id);
	if (!range) return;
	const lines = future.split(/\r?\n/).slice(range.start, range.end);
	const markers = [...markdownLines(lines)].filter(({ line }) => line === heading || line === footer);
	if (!markers.length) return;
	if (markers.length !== 2 || markers[0].line !== heading || markers[1].line !== footer) {
		throw new Error(`Malformed interview block for ${id}`);
	}
	const start = range.start + markers[0].index;
	const count = markers[1].index - markers[0].index + 1;
	const block = lines.slice(markers[0].index, markers[1].index + 1);
	const values = (key: string) => block.filter(line => line.startsWith(`- ${key}: `))
		.map(line => line.slice(key.length + 4));
	const draft = values("Questionnaire")[0];
	const progress: Progress = { round: draft ? validateRound(JSON.parse(draft)) : undefined,
		decisions: values("Decision"), deferred: values("Deferred"),
		pending: values("Pending")[0] ?? "", review: values("Review")[0] ?? "" };
	if (render(progress).join("\n") !== block.join("\n")) throw new Error(`Unexpected interview contents for ${id}`);
	return { start, count, progress };
}

export function progressFor(future: string, id: string) {
	return locate(future, id)?.progress;
}

function draftPath(owner: Project, id: string) {
	return pathJoin(owner.local, createHash("sha256").update(id).digest("hex") + ".draft");
}

function stamp(snapshot: Snapshot, id: string) {
	return createHash("sha256").update(JSON.stringify([id, snapshot.plan, snapshot.future, snapshot.contracts])).digest("hex");
}

export function resumeProgress(owner: Project, snapshot: Snapshot, id: string) {
	const progress = progressFor(snapshot.future, id);
	const path = draftPath(owner, id);
	if (!progress || progress.review || !lstatSync(path, { throwIfNoEntry: false })?.isFile()) return progress;
	const saved = JSON.parse(readFileSync(path, "utf8"));
	if (saved.stamp !== stamp(snapshot, id)) return progress;
	return { ...progress, pending: "", round: validateRound(saved.round) };
}

export function saveProgress(owner: Project, before: Snapshot, id: string, progress: Progress) {
	const lines = before.future.split(/\r?\n/);
	const old = locate(before.future, id);
	const range = sectionRange(before.future, id);
	if (!range) throw new Error(`Missing FUTURE.md section for ${id}`);
	const pending = progress.round?.items.filter(item => !progress.round?.informal || !answered(item))
		.map(item => item.prompt).join(" | ") ?? progress.pending;
	const block = render({ ...progress, pending, round: undefined });
	if (old) lines.splice(old.start, old.count, ...block);
	else lines.splice(range.start + 1, 0, "", ...block, "");
	const join = (lines: string[], original: string) => lines.join(original.includes("\r\n") ? "\r\n" : "\n");
	const future = join(lines, before.future);
	const plan = before.plan.split(/\r?\n/);
	let row = -1;
	let field = -1;
	for (const { line, index } of markdownLines(plan)) {
		if (row < 0) {
			if (line.startsWith(`- [ ] ${id} - `)) row = index;
		} else if (/^\S/.test(line)) break;
		else if (/^\s+Interview:/.test(line)) field = index;
	}
	if (row < 0) throw new Error(`Missing open milestone ${id}`);
	const state = progress.review ? "review" : "in-progress";
	plan.splice(field < 0 ? row + 1 : field, field < 0 ? 0 : 1, `  Interview: ${state}`);
	const next = { ...before, plan: join(plan, before.plan), future };
	owner.saveInterview(before, next.plan, next.future);
	const path = draftPath(owner, id);
	if (progress.round) {
		const temp = `${path}.${randomUUID()}`;
		writeFileSync(temp, JSON.stringify({ stamp: stamp(next, id), round: progress.round }), { flag: "wx", mode: 0o600 });
		renameSync(temp, path);
	} else if (lstatSync(path, { throwIfNoEntry: false })?.isFile()) unlinkSync(path);
	return next;
}
