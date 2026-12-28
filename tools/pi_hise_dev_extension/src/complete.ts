import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { lstatSync, readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { markdownLines, parsePlan, sectionRange } from "./documents";
import { parseGraph, readGraph, touches } from "./graph";
import { outstanding, projectStatus, setProjectStatus, type ProjectStatus } from "./lifecycle";
import type { openProject } from "./projects";
import { capture, generate, northStar, proposals } from "./proposals";
import { retrospectiveGit } from "./retrospectiveGit";
import { loadRoadmap } from "./roadmap";
import { checkpointSubject } from "./staging";
import { hasUnsyncedActivity, pendingRefinement, publishCompletion, retireRemaining, snapshot,
	type Docs, type registerSync } from "./sync";

type Project = ReturnType<typeof openProject>;
const reviewPrompt = `Review the supplied project for closure. Return only ASCII JSON with this shape:
{"report":"Markdown body","questions":["question"],"corrections":[{"file":"FUTURE.md","from":"one exact line","to":"replacement line","why":"evidence"}],"followUps":["independent idea"]}.
Write a concise analytical post-mortem, not a chronology. Compare outcomes with the North Star and original
proposals, architecture, deviations and reasons, dead ends, lessons, verification and gaps. Separate HISE tool
friction from implementation difficulty. Assess complexity qualitatively. Never infer effort from churn,
acceptance from tests, ownership from mixed commits, or missing estimates. Distinguish hypotheses from facts.
Use ### subheadings, no title. Ask up to three short evidence-driven questions ONLY about meaningful gaps.
Suggest up to eight evidenced corrections of stale prose in PLAN.md, FUTURE.md or SPEC.md. No changes to
headings, milestones, North Star, historical evidence, code, approvals or external documents. Identify unresolved
proposal disposition and knowledge to transfer. Suggest up to five independent follow-ups. Omit empty findings.`;

function limited(text: string, limit: number) {
	return text.length <= limit ? text : text.slice(0, limit / 2) + "\n[... omitted ...]\n" + text.slice(-limit / 2);
}

// Read local proposal snapshots and explicitly named backlog sources, not arbitrary Markdown links.
function originals(root: string, owner: Project, docs: Docs) {
	const files: Record<string, string> = {};
	const ref = join(owner.dir, "reference");
	const references = Object.values(docs).join("\n");
	const names = lstatSync(ref, { throwIfNoEntry: false })?.isDirectory()
		? readdirSync(ref).filter(file => file.endsWith(".md") && references.includes(`reference/${file}`))
			.sort().map(file => `reference/${file}`) : [];
	for (const name of ["PROPOSAL.md", ...names]) {
		const file = join(owner.dir, name);
		const stat = lstatSync(file, { throwIfNoEntry: false });
		if (stat?.isFile() && stat.size <= 512000) files[name] = limited(readFileSync(file, "utf8"), 24000);
	}
	for (const [key, proposal] of proposals(root)) {
		if (references.includes(`/${key.slice("proposal:".length)}`)) files[key] = limited(proposal.text, 24000);
	}
	return limited(JSON.stringify(files), 48000);
}

function line(value: unknown, max = 600): value is string {
	return typeof value === "string" && !!value.trim() && value.length <= max && !/[^ -~]/.test(value);
}

function suggestions(values: unknown, limit: number): string[] {
	return Array.isArray(values) ? values.filter(value => line(value)).slice(0, limit) : [];
}

// Never let model output select a path or rewrite control fields, fenced examples or interview records.
function correction(docs: Docs, edit: any) {
	const file: unknown = edit?.file;
	if (file !== "PLAN.md" && file !== "FUTURE.md" && file !== "SPEC.md") return;
	const doc = docs[file];
	if (!doc || !line(edit.from) || !line(edit.to) || !line(edit.why)) return;
	const reserved = /^(?:\s|#|- \[|North Star:|Project status:|```|~~~|- (?:Decision|Review|Sync progress):)|<!--/;
	if (reserved.test(edit.from) || reserved.test(edit.to) || edit.from === edit.to) return;
	const lines = doc.split(/\r?\n/);
	const i = lines.indexOf(edit.from);
	if (i < 0 || lines.lastIndexOf(edit.from) !== i || ![...markdownLines(lines)].some(row => row.index === i)) return;
	lines[i] = edit.to;
	const next = lines.join(doc.includes("\r\n") ? "\r\n" : "\n");
	if (file === "PLAN.md" && (northStar(next) !== northStar(doc) || projectStatus(next) !== projectStatus(doc)
		|| JSON.stringify(parsePlan(next)) !== JSON.stringify(parsePlan(doc)))) return;
	return () => { docs[file] = next; };
}

export async function complete(pi: ExtensionAPI, ctx: ExtensionContext, root: string, owner: Project,
	arg: string, controller: AbortController, check: () => void, stage: ReturnType<typeof registerSync>["stage"]) {
	const transitions = new Map<string, ProjectStatus>([["", "Completed"], ["pause", "Paused"],
		["reopen", "Active"], ["abandon", "Abandoned"]]);
	const target = transitions.get(arg);
	if (!target) throw new Error("Usage: /complete [pause|reopen|abandon]");
	const before = snapshot(owner, true);
	const plan = before["PLAN.md"]!;
	const current = projectStatus(plan);
	if (target === current) return ctx.ui.notify(`${owner.name} is already ${target}.`, "info");
	if ((current === "Completed" || current === "Abandoned") && target !== "Active") {
		throw new Error("Use /complete reopen first.");
	}
	const closing = target === "Completed" || target === "Abandoned";
	const graph = readGraph(root);
	const group = loadRoadmap(root, owner.name, plan, graph);
	const pending = outstanding(group.items);
	let after = { ...before };
	const summary = [`${owner.name}: ${current} -> ${target}`, ...group.issues,
		...group.items.flatMap(item => item.issues.map(issue => `${item.id}: ${issue}`)), ...group.links];
	const relations = parseGraph(graph).filter(edge => touches(edge, owner.name));
	const stamp = new Date().toISOString().slice(0, 10);
	let followUps: string[] = [];
	let report = "";
	let reason = "";
	if (closing) {
		if (pendingRefinement(ctx, owner.name)) throw new Error("Finish the refinement with /sync first.");
		if (hasUnsyncedActivity(ctx, owner.name) && !await ctx.ui.confirm("Use saved documents only?",
			"Recent discussion may not be recorded. Cancel and run /sync to include it.")) return;
		if (pending.length && target === "Completed") {
			const external = pending.filter(item => item.invalid || item.fields.Proxy);
			if (external.length) throw new Error(`Resolve delegated or invalid milestones first: ${external.map(i => i.id).join(", ")}`);
			const ids = pending.map(item => item.id);
			if (!await ctx.ui.confirm("Abandon these remaining milestones?",
				pending.map(i => `${i.id}: ${i.title}`).join("\n") + "\nCancel to accept, transfer or propose work separately.")) return;
			const input = await ctx.ui.input("Reason for retiring this scope (required)");
			if (!input?.trim()) return;
			if (!line(input)) throw new Error("Use a single printable ASCII line for the reason.");
			reason = input.trim();
			after = retireRemaining(root, owner, after, ids, reason);
			summary.push(`Abandon ${ids.join(", ")}: ${reason}`);
		} else if (target === "Abandoned") {
			const input = await ctx.ui.input("Reason for abandoning the project (milestone states stay unchanged)");
			if (!input?.trim()) return;
			if (!line(input)) throw new Error("Use a single printable ASCII line for the reason.");
			reason = input.trim();
			summary.push(reason);
		}
		const modes = ["Draft POSTMORTEM.md with model (documents, proposals and sampled Git diffs)",
			"Skip retrospective"];
		const mode = await ctx.ui.select(`Close ${owner.name}`, modes);
		if (!mode) return;
		if (mode === modes[0]) {
			check();
			const git = await retrospectiveGit(root, owner.name, owner.dir);
			check();
			const evidence = { project: owner.name, target, reason, relations, git, originals: originals(root, owner, before),
				plan: after["PLAN.md"], future: after["FUTURE.md"], spec: after["SPEC.md"],
				history: limited(after["HISTORY.md"] ?? "", 90000), prior: limited(before["POSTMORTEM.md"] ?? "", 8000) };
			const raw = await generate(pi, ctx, reviewPrompt, JSON.stringify(evidence), undefined, controller);
			check();
			const draft = JSON.parse(raw.replace(/^```(?:json)?\s*\n([\s\S]+)\n```$/i, "$1"));
			if (typeof draft.report !== "string" || !draft.report.trim()) throw new Error("Missing retrospective. Nothing saved.");
			const answers: string[] = [];
			for (const question of suggestions(draft.questions, 3)) {
				const answer = await ctx.ui.input(`${question} (Enter skips)`);
				if (answer === undefined) return;
				if (answer.trim()) answers.push(`- ${question}\n  ${answer.trim()}`);
			}
			followUps = suggestions(draft.followUps, 5);
			const preview = [draft.report.trim(), ...(answers.length ? ["### Maintainer feedback", answers.join("\n")] : []),
				...(followUps.length ? ["### Possible follow-ups", followUps.map(text => `- ${text}`).join("\n")] : [])];
			const reviewed = await ctx.ui.editor("Review retrospective (Escape cancels closure)", preview.join("\n\n"));
			if (!reviewed?.trim()) return;
			if (/[^\n -~]/.test(reviewed)) throw new Error("Use printable ASCII and line breaks in the retrospective.");
			report = reviewed.trim();
			for (const edit of Array.isArray(draft.corrections) ? draft.corrections.slice(0, 8) : []) {
				const apply = correction(after, edit);
				if (apply && await ctx.ui.confirm(`Correct ${edit.file}?`, `- ${edit.from}\n+ ${edit.to}\n\n${edit.why}`)) {
					apply();
					summary.push(`Correct ${edit.file}: ${edit.to}`);
				}
			}
		}
	}
	if (report) {
		const prior = before["POSTMORTEM.md"] ?? `# Retrospectives - ${owner.name}\n`;
		after["POSTMORTEM.md"] = `${prior}\n## ${stamp} - ${target}\n\n${report}\n`;
		summary.push("Append reviewed retrospective to POSTMORTEM.md.");
	}
	after["PLAN.md"] = setProjectStatus(after["PLAN.md"]!, target);
	const history = after["HISTORY.md"] ?? `# History - ${owner.name}\n`;
	const lines = history.split(/\r?\n/);
	const lifecycle = sectionRange(history, "_lifecycle");
	if (!lifecycle) lines.push("", "## _lifecycle - Project transitions", "");
	lines.splice(lifecycle?.end ?? lines.length, 0, `- ${stamp}: ${current} -> ${target}${reason ? `: ${reason}` : ""}`, "");
	after["HISTORY.md"] = lines.join(history.includes("\r\n") ? "\r\n" : "\n");
	if (!await ctx.ui.confirm("Publish project status and history?", summary.join("\n"))) return;
	check();
	if (target === "Completed" && outstanding(loadRoadmap(root, owner.name, after["PLAN.md"]!, graph).items).length) {
		throw new Error("Outstanding milestones changed. Review the roadmap before completion.");
	}
	const changes = publishCompletion(pi, root, owner, before, after, graph);
	stage.finish(ctx, owner, "", checkpointSubject(target, owner.name, [], `${target} project`), changes);
	ctx.ui.notify(`${owner.name}: ${target}.`, "info");
	while (followUps.length) {
		const idea = await ctx.ui.select("Optional: draft a follow-up proposal", ["Done", ...followUps]);
		if (!idea || idea === "Done") break;
		followUps = followUps.filter(value => value !== idea);
		check();
		await capture(pi, ctx, root, report, idea, check);
	}
}
