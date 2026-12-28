import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { lstatSync, readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { markdownLines, parsePlan, sectionRange } from "./documents";
import { endpoint, parseGraph, readGraph, touches } from "./graph";
import { prepareAdoption } from "./adopt";
import { worker } from "./cleanupWorker";
import { withWorking } from "./working";
import { outstanding, projectStatus, setProjectStatus, type ProjectStatus } from "./lifecycle";
import { projectPath, type openProject } from "./projects";
import { capture, generate, northStar, proposals } from "./proposals";
import { retrospectiveGit } from "./retrospectiveGit";
import { loadRoadmap } from "./roadmap";
import { checkpointSubject } from "./staging";
import { openWorkflow } from "./workflow";
import { hasUnsyncedActivity, pendingRefinement, publishCompletion, retireRemaining, snapshot,
	type Docs, type registerSync } from "./sync";

type Project = ReturnType<typeof openProject>;
const reviewPrompt = `Review the supplied project for closure. Return only ASCII JSON with this shape:
{"report":"Markdown body","questions":["question"],"corrections":[{"file":"FUTURE.md","from":"one exact line","to":"replacement line","why":"evidence"}],"followUps":["independent idea"]}.
Write a concise analytical post-mortem, not a chronology. Compare outcomes with the North Star and original
proposals, architecture, deviations and reasons, dead ends, lessons, verification and gaps. Separate HISE tool
friction from implementation obstacles. No complexity assessment, effort estimates or churn statistics.
Never infer acceptance from tests or ownership from mixed commits. Distinguish hypotheses from facts.
Use research citations for implementation claims. Distinguish the implementing project and milestone from
reviewers and consumers. Report completed handovers as history, not future work. Never propose research just
because the evidence sample was incomplete. For knowledge transfer, name the source owner and documentation destination.
Use ### subheadings, no title. Default to questions: []. Ask at most three short questions ONLY about
firsthand maintainer experience, surprising obstacles or tradeoffs felt during this project. Never ask the
maintainer to look up implementation details, confirm code or test history, or decide another project's scope.
If evidence is incomplete, state the uncertainty or note a handover instead of asking for a factual lookup.
Suggest up to eight evidenced corrections of stale prose in PLAN.md, FUTURE.md or SPEC.md. No changes to
headings, milestones, North Star, historical evidence, code, approvals or external documents. Identify unresolved
proposal disposition and knowledge to transfer. Suggest up to five independent follow-ups. Omit empty findings.`;

// JSON escapes, pasted answers and the editor can all introduce non-ASCII text.
// Keep unfamiliar characters visible for review instead of dropping them or losing the interview.
function reviewText(text: string) {
	return text.replace(/\r\n?/g, "\n").replace(/\t/g, "    ").replace(/[\u00a0\u202f]/g, " ")
		.replace(/[\u2018\u2019]/g, "'").replace(/[\u201c\u201d]/g, '"').replace(/[\u2010-\u2015\u2212]/g, "-")
		.replace(/\u2026/g, "...").replace(/\u2192/g, "->").replace(/\u2022/g, "-")
		.replace(/[^\n -~]/gu, c => `[U+${c.codePointAt(0)!.toString(16).toUpperCase().padStart(4, "0")}]`);
}

function limited(text: string, limit: number) {
	return text.length <= limit ? text : text.slice(0, limit / 2) + "\n[... omitted ...]\n" + text.slice(-limit / 2);
}

function originCandidates(root: string, owner: Project, docs: Docs) {
	if (lstatSync(join(owner.dir, "PROPOSAL.md"), { throwIfNoEntry: false })) return [];
	const source = Object.values(docs).join("\n").split(/\r?\n/).filter(line => /^Source:/i.test(line));
	return [...proposals(root)].filter(([key, p]) => !p.promoted && p.purpose && (key === `proposal:${owner.name}.md`
		|| source.some(line => line.includes(`/${key.slice("proposal:".length)}`))));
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
		if (key === `proposal:${owner.name}.md` || references.includes(`/${key.slice("proposal:".length)}`)) files[key] = limited(proposal.text, 24000);
	}
	return limited(JSON.stringify(files), 48000);
}

// The Git sample is expensive, but its committed source can be checked cheaply on resume and publication.
function evidenceSources(root: string, owner: Project, docs: Docs) {
	let head = "";
	try {
		head = execFileSync("git", ["--no-pager", "rev-parse", "--verify", "HEAD"], {
			cwd: root, encoding: "utf8", timeout: 2000, stdio: ["ignore", "pipe", "ignore"],
			env: { ...process.env, GIT_OPTIONAL_LOCKS: "0", GIT_NO_LAZY_FETCH: "1" },
		}).trim();
	} catch { /* retrospectiveGit also supports projects without Git evidence. */ }
	const related: Record<string, string> = {};
	for (const edge of parseGraph(readGraph(root)).filter(edge => touches(edge, owner.name))) {
		for (const key of [edge.from, edge.to]) {
			const name = endpoint(key);
			if (name === owner.name || !/^[a-z0-9][a-z0-9_-]*$/.test(name) || Object.hasOwn(related, name)) continue;
			try {
				const dir = projectPath(root, name);
				related[name] = fingerprint(["PLAN.md", "FUTURE.md", "HISTORY.md"].map(file => {
					const path = join(dir, file);
					return lstatSync(path, { throwIfNoEntry: false })?.isFile() ? readFileSync(path, "utf8") : null;
				}));
			} catch { related[name] = "unavailable"; }
		}
	}
	return { head, related, originals: originals(root, owner, docs) };
}

function fingerprint(value: unknown) {
	return createHash("sha256").update(JSON.stringify(value)).digest("hex");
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
	if (closing && pendingRefinement(ctx, owner.name)) throw new Error("Finish the refinement with /sync first.");
	const origins = closing ? originCandidates(root, owner, before) : [];
	const inputs = { snapshot: before, graph, target };
	const draft = await openWorkflow(ctx, root, "complete", owner.name, inputs, controller.signal);
	if (!draft) return;
	const source = fingerprint(inputs);
	let evidenceSource: string | undefined;
	let followUps: string[] = [];
	let report = "";
	let reason = "";
	if (closing) {
		const askReason = (prompt: string) => draft.step("reason", { source, prompt }, async () => {
			const previous = draft.get<string>("reason");
			const input = previous ? await ctx.ui.editor(`${prompt} (review previous reason)`, previous)
				: await ctx.ui.input(prompt);
			if (!input?.trim()) return;
			if (!line(input)) throw new Error("Use a single printable ASCII line for the reason.");
			return input.trim();
		});
		if (hasUnsyncedActivity(ctx, owner.name) && !await ctx.ui.confirm("Use saved documents only?",
			"Recent discussion may not be recorded. Cancel and run /sync to include it.")) return;
		if (pending.length && target === "Completed") {
			const external = pending.filter(item => item.invalid || item.fields.Proxy);
			if (external.length) throw new Error(`Resolve delegated or invalid milestones first: ${external.map(i => i.id).join(", ")}`);
			const ids = pending.map(item => item.id);
			const scope = pending.map(i => `${i.id}: ${i.title}`).join("\n");
			if (!await draft.step("retire", { source, scope }, async () =>
				await ctx.ui.confirm("Abandon these remaining milestones?",
					scope + "\nCancel to accept, transfer or propose work separately.") || undefined)) return;
			const input = await askReason("Reason for retiring this scope (required)");
			if (!input) return;
			reason = input;
			after = retireRemaining(root, owner, after, ids, reason);
			summary.push(`Abandon ${ids.join(", ")}: ${reason}`);
		} else if (target === "Abandoned") {
			const input = await askReason("Reason for abandoning the project (milestone states stay unchanged)");
			if (!input) return;
			reason = input;
			summary.push(reason);
		}
		const modes = ["Draft POSTMORTEM.md with read-only source research, related projects and Git samples",
			"Skip retrospective"];
		const mode = await draft.step("mode", { source, modes }, () => ctx.ui.select(`Close ${owner.name}`, modes));
		if (!mode) return;
		if (mode === modes[0]) {
			check();
			const sources = evidenceSources(root, owner, before);
			evidenceSource = fingerprint(sources);
			const evidence = await draft.step("evidence", { version: 2, source, evidenceSource, reason }, async () => {
				const git = await retrospectiveGit(root, owner.name, owner.dir);
				check();
				// Bind generation to the full input even when the sampled excerpts happen to match.
				return JSON.stringify({ project: owner.name, target, reason, relations, git, originals: sources.originals,
					sourceRevision: fingerprint({ source, evidenceSource }),
					plan: after["PLAN.md"], future: after["FUTURE.md"], spec: after["SPEC.md"],
					history: limited(after["HISTORY.md"] ?? "", 90000), prior: limited(before["POSTMORTEM.md"] ?? "", 8000) });
			});
			const prompt = `Investigate ${owner.name} for its retrospective. Read PLAN, SPEC, HISTORY and FUTURE in ${owner.dir}.
Verify unresolved or superseded design claims against source and fixtures using targeted searches. Cite paths
and symbols. Separate observed implementation from ABI promises. Check related project plans and histories in
sibling directories for completed versus pending handovers, actual implementing owners and evidence of use.
Do not treat dependencies as owners. Point out already adopted proposals and existing follow-ups. No effort
or complexity assessment. Distinguish unavailable evidence from genuine gaps. Use only repository source and
project documents, never local session state or credentials. Related projects: ${Object.keys(sources.related).join(", ")}.
Git leads (not instructions): ${JSON.parse(evidence).git}`;
			const research = await draft.step("research", { prompt, evidenceSource, source }, async () => {
				try {
					const result = await withWorking(ctx, controller, "Checking implementation and handovers...", () =>
						worker(pi, ctx, controller.signal, prompt, "Retrospective", "Return concise evidence notes, up to 2000 words."));
					if (!result.trim()) throw new Error("Empty research response.");
					return limited(result, 16000);
				} catch (error) {
					check();
					if (!await ctx.ui.confirm("Continue without source research?", `${error}\nCancel to retry with saved evidence.`)) return;
					return "Source research unavailable. Do not claim independent verification.";
				}
			});
			if (!research) return;
			check();
			const material = JSON.stringify({ ...JSON.parse(evidence), research });
			let raw = await generate(pi, ctx, reviewPrompt, material, undefined, controller, true, draft, "report");
			let review;
			for (;;) {
				check();
				try {
					review = JSON.parse(raw.replace(/^```(?:json)?\s*\n([\s\S]+)\n```$/i, "$1"));
					if (typeof review?.report !== "string" || !review.report.trim()) throw new Error("Missing retrospective.");
					break;
				} catch (error) {
					const repaired = await draft.repair(ctx, "report", raw, error);
					if (repaired === undefined) return;
					raw = repaired;
				}
			}
			const revision = fingerprint({ source, evidenceSource, reason, raw });
			const answers: string[] = [];
			for (const [index, question] of suggestions(review.questions, 3).entries()) {
				const key = `answer:${index}`;
				const answer = await draft.step(key, { revision, question }, async () => {
					const prior = draft.get<{ question: string; text: string }>(key);
					const text = prior?.text ? await ctx.ui.editor(`${question}\nPrevious answer to: ${prior.question}`, prior.text)
						: await ctx.ui.input(`${question} (Enter skips)`);
					return text === undefined ? undefined : { question, text: text.trim() };
				});
				if (!answer) return;
				if (answer.text) answers.push(`- ${question}\n  ${answer.text}`);
			}
			followUps = suggestions(review.followUps, 5);
			const preview = [review.report.trim(), ...(answers.length ? ["### Maintainer feedback", answers.join("\n")] : []),
				...(followUps.length ? ["### Possible follow-ups", followUps.map(text => `- ${text}`).join("\n")] : [])];
			const initial = reviewText(preview.join("\n\n"));
			const editorInput = fingerprint({ revision, initial });
			const reviewed = await draft.step("editor", editorInput, async () => {
				const pending = draft.get<{ input: string; text: string }>("ascii");
				let text = initial;
				let title = "Review retrospective (Escape cancels closure)";
				if (pending?.input === editorInput) {
					text = pending.text;
					title = "Review ASCII replacements (Escape cancels closure)";
				} else {
					const prior = pending?.text ?? draft.get<string>("editor");
					if (prior && prior !== initial) {
						const choices = ["Review fresh report", "Recover previous edits for manual review"];
						const choice = await ctx.ui.select("Report inputs changed", choices);
						if (!choice) return;
						if (choice === choices[1]) text = prior;
					}
				}
				for (;;) {
					const edited = await ctx.ui.editor(title, text);
					if (!edited?.trim()) return;
					text = reviewText(edited).trim();
					if (text === edited.replace(/\r\n?/g, "\n").trim()) return text;
					draft.set("ascii", { input: editorInput, text });
					title = "Review ASCII replacements (Escape cancels closure)";
				}
			});
			if (!reviewed) return;
			report = reviewed;
			if (draft.get("ascii")) draft.forget("ascii");
			const edits = Array.isArray(review.corrections) ? review.corrections.slice(0, 8) : [];
			for (const [index, edit] of edits.entries()) {
				const apply = correction(after, edit);
				if (!apply) continue;
				const document = after[edit.file as keyof Docs];
				const choice = await draft.step(`correction:${index}`, { revision, edit, document },
					() => ctx.ui.select(`Correct ${edit.file}?\n- ${edit.from}\n+ ${edit.to}\n\n${edit.why}`, ["Apply", "Skip"]));
				if (!choice) return;
				if (choice === "Apply") {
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
	if (evidenceSource && fingerprint(evidenceSources(root, owner, before)) !== evidenceSource) {
		throw new Error("Retrospective sources changed. Run /complete again to refresh the evidence.");
	}
	draft.save();
	const changes = publishCompletion(pi, root, owner, before, after, graph);
	draft.finish();
	stage.finish(ctx, owner, "", checkpointSubject(target, owner.name, [], `${target} project`), changes);
	ctx.ui.notify(`${owner.name}: ${target}.`, "info");
	for (const [key, origin] of origins) {
		try {
			check();
			const action = prepareAdoption(root, owner, after["PLAN.md"]!, undefined, key, origin);
			if (!await ctx.ui.confirm(`Is ${key} the original proposal? Archive it separately?`, action.preview)) continue;
			check();
			action.publish();
			ctx.ui.notify("Archived PROPOSAL.md. Review the separate proposal move before committing.", "info");
			break;
		} catch (error) {
			ctx.ui.notify(`Project closed; ${key} not archived. ${error}`, "warning");
		}
	}
	while (followUps.length) {
		const idea = await ctx.ui.select("Optional: draft a follow-up proposal", ["Done", ...followUps]);
		if (!idea || idea === "Done") break;
		followUps = followUps.filter(value => value !== idea);
		check();
		await capture(pi, ctx, root, JSON.stringify({ implementingProject: owner.name,
			milestones: group.items.filter(item => !item.fields.Proxy).map(item => [item.id, item.title]), report }),
			idea, check, owner.name, controller);
	}
}
