import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { createHash, randomUUID } from "node:crypto";
import { Type } from "typebox";
import { lstatSync, readFileSync, renameSync, unlinkSync, writeFileSync } from "node:fs";
import { dirname, join, relative, resolve, sep } from "node:path";
import { mapDestinations } from "./draftReferences";
import { storage } from "./storage";
import { markdownLines, parsePlan } from "./documents";
import { documentIssue, documentLink, edgeKey, endpoint, graphPath, parseGraph, readGraph, type Relation } from "./graph";
import { documentNames, lockGraph, projectCompletions, projectPath, type Draft, type openProject } from "./projects";
import { isProposal, proposalFile, proposals } from "./proposals";
import { loadRoadmap } from "./roadmap";
import { documentRepairs } from "./cleanup";
import { snapshot as cleanupSnapshot, hasUnsyncedActivity, publishCleanup } from "./sync";
import { draftRepairs, investigate, type Finding } from "./cleanupWorker";
import { openWorkflow, type WorkflowDraft } from "./workflow";

export function replace(path: string, before: string, after: string) {
	const temp = `${path}.${randomUUID()}`;
	writeFileSync(temp, after, { flag: "wx" });
	try {
		const stat = lstatSync(path);
		if (!stat.isFile() || stat.nlink !== 1 || readFileSync(path, "utf8") !== before) {
			throw new Error(`${path} changed. Retry.`);
		}
		renameSync(temp, path);
	} finally { if (lstatSync(temp, { throwIfNoEntry: false })) unlinkSync(temp); }
}

const serialize = (relations: Relation[]) => JSON.stringify({ version: 1, relations }, null, 2) + "\n";
const describe = (e: Relation) => [ `${e.from} ${e.type} ${e.to}`, e.reason, e.description ].filter(Boolean).join(" - ");
function validate(root: string, before: string, after: string) {
	const prior = new Set(loadRoadmap(root, "", undefined, before).errors);
	const problems = loadRoadmap(root, "", undefined, after).errors.filter(e => !prior.has(e));
	if (problems.length) throw new Error(problems.join("; "));
}

function scan(root: string, all: boolean, owner?: string) {
	const graph = readGraph(root);
	const edges = parseGraph(graph);
	const catalog = proposals(root);
	const available = [...catalog].filter(([, p]) => p.purpose && !p.promoted).map(([key]) => key);
	const docs = new Map<string, string>();
	const missing = new Set<string>();
	const backlog = join(root, storage(root).proposalRoot);
	function checkReferences(path: string, text: string) {
		mapDestinations(text, target => {
			if (/^(?:[a-z][\w+.-]*:|[/?#])/i.test(target)) return target;
			let name: string;
			try { name = decodeURIComponent(target.split(/[?#]/, 1)[0]); } catch { return target; }
			const file = resolve(dirname(path), name);
			if (dirname(file) === backlog && /\.md$/i.test(file) && !lstatSync(file, { throwIfNoEntry: false })) {
				missing.add(`${relative(root, path)}: missing proposal link ${target} (check for a promoted PROPOSAL.md)`);
			}
			return target;
		});
	}
	for (const p of catalog.values()) checkReferences(p.path, p.text);
	// Resolve every endpoint, but omit inactive documents, mention suggestions and repair targets by default.
	const group = loadRoadmap(root, "", undefined, graph);
	const hidden = new Set(group.children.filter(g => !all && g.name !== owner && g.status !== "Active").map(g => g.name));
	const projects = (projectCompletions(root, "", true) ?? []).map(row => row.value);
	for (const value of projects) {
		if (hidden.has(value)) continue;
		const dir = projectPath(root, value);
		const text = documentNames.map(file => {
			const path = join(dir, file);
			const body = lstatSync(path, { throwIfNoEntry: false })?.isFile() ? readFileSync(path, "utf8") : "";
			checkReferences(path, body);
			return body;
		});
		docs.set(value, text.join("\n"));
	}
	const items = group.children.flatMap(g => g.items).filter(i => projects.includes(i.project));
	const milestones = items.map(i => i.key);
	const proxies = items.filter(i => i.fields.Proxy).map(i => i.key);
	const owners = milestones.filter(key => !proxies.includes(key));
	const entities = [...projects, ...available];
	const visible = (key: string) => !hidden.has(endpoint(key));
	const suggestions = entities.filter(visible);
	const issues: { label: string; index: number; side: "from" | "to"; choices: string[]; edge: Relation }[] = [];
	function inspect(edge: Relation, index: number, side: "from" | "to", choices: string[]) {
		if (choices.includes(edge[side]) || !visible(edge.from)) return;
		issues.push({ label: `Replace ${side}: ${describe(edge)}`, edge, index, side, choices: choices.filter(visible) });
	}
	edges.forEach((edge, index) => {
		const { type } = edge;
		if (documentLink(edge)) return; // File targets must never be rebound to a project.
		inspect(edge, index, "from", type === "delegates" ? proxies : type === "requires" ? milestones
			: type === "related" ? entities : projects);
		inspect(edge, index, "to", type === "delegates" ? [...owners, ...available] : type === "requires" ? [...milestones, ...available]
			: type === "related" ? entities : projects);
	});
	for (const from of proxies.filter(visible)) {
		if (!edges.some(e => e.type === "delegates" && e.from === from)) {
			issues.push({ label: `Bind proxy ${from}`, index: -1, side: "to", choices: [...owners.filter(visible), ...available],
				edge: { type: "delegates", from, to: "" } });
		}
	}
	const report = [...missing, ...group.errors, ...group.children.flatMap(g => g.issues.map(issue => `${g.name}: ${issue}`))];
	for (const [key, p] of catalog) {
		const related = edges.filter(e => e.from === key || e.to === key);
		report.push(`${key} [${p.promoted ? `promoted to ${p.promoted}` : !p.purpose ? "missing purpose" : related.length ? "linked" : "unlinked"}] ${p.purpose}`);
		report.push(...related.map(describe));
		if (available.includes(key)) {
			docs.set(key, p.text);
			if (!related.length && suggestions.length > 1) issues.push({ label: `Connect ${key} (informational)`,
				index: -1, side: "to", choices: suggestions, edge: { type: "related", from: key, to: "" } });
		}
	}
	const known = new Set(edges.map(edgeKey));
	for (const [from, text] of docs) {
		const prose = [...markdownLines(text.split(/\r?\n/))].map(row => row.line).join("\n").replace(/%20/gi, " ");
		for (const to of suggestions) {
			if (to === from) continue;
			const edge: Relation = { type: "related", from, to };
			const name = isProposal(to) ? proposalFile(to).slice(0, -3) : to;
			const literal = name.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
			if (known.has(edgeKey(edge)) || !new RegExp(`(?:^|[^\\w-])${literal}(?![\\w-])`, "i").test(prose)) continue;
			known.add(edgeKey(edge));
			issues.push({ label: `Mention: ${from} -> ${to}`, index: -1, side: "to", choices: [to], edge });
		}
	}
	return { graph, edges, issues, report, stamp: JSON.stringify([graph, [...docs], report, issues]) };
}

type Owner = ReturnType<typeof openProject>;

function audit(root: string, ctx: ExtensionContext, all: boolean, owner?: Owner) {
	const rescan = () => scan(root, all, owner?.name);
	const { edges, issues, report, stamp } = rescan();
	const before = owner && cleanupSnapshot(owner);
	let local: ReturnType<typeof documentRepairs> = { report: [], repairs: [], structural: [] };
	if (owner && before) {
		try { local = documentRepairs(before, owner.dir, ctx); }
		catch (error) { report.push(`Document scan: ${error}`); }
	}
	const repairs = [...local.repairs, ...issues.filter(issue => !issue.label.startsWith("Mention:"))];
	const candidates = repairs.map((issue, i) => {
		const id = i + 1;
		if ("apply" in issue) return { id, label: issue.label };
		const edge = issue.index < 0 ? issue.edge : edges[issue.index];
		const other = edge[issue.side === "from" ? "to" : "from"];
		return { id, label: issue.label, targets: issue.choices.filter(key => endpoint(key) !== endpoint(other)) };
	});
	const mentions = issues.filter(issue => issue.label.startsWith("Mention:")).map(issue => issue.label);
	const documents = edges.filter(documentLink).filter(e => !owner || endpoint(e.from) === owner.name);
	const warnings: string[] = [];
	const linkedDocuments = documents.filter(edge => {
		const issue = documentIssue(root, edge.to);
		if (issue) warnings.push(`${issue}: ${describe(edge)}`);
		return !issue;
	});
	const findings = { documents: local.report, structural: local.structural, graph: report, candidates, mentions, linkedDocuments };
	const linked = () => documents.map(edge => documentIssue(root, edge.to)
		|| createHash("sha256").update(readFileSync(join(root, edge.to))).digest("hex"));
	const hashes = linked();
	const input = { all, stamp, before, findings, hashes };
	const unchanged = (current = rescan()) => current.stamp === stamp && JSON.stringify(linked()) === JSON.stringify(hashes)
		&& (!owner || JSON.stringify(cleanupSnapshot(owner)) === JSON.stringify(before));
	return { rescan, stamp, before, repairs, warnings, findings, input, unchanged };
}

export function registerCleanup(pi: ExtensionAPI, root: string, project: () => Owner | undefined,
	check: (ctx: ExtensionContext) => void) {
	let pending: { audit: ReturnType<typeof audit>; owner?: Owner; token: string; findings: Finding[];
		draft: WorkflowDraft } | undefined;
	const clear = () => { pending = undefined; };
	pi.on("session_shutdown", clear);
	pi.on("session_tree", clear);
	pi.registerTool({
		name: "apply_cleanup", label: "Apply cleanup repairs",
		description: "Apply agreed /cleanup IDs together after explicit user agreement. Delegates document corrections. Include target for graph choices.",
		parameters: Type.Object({ repairs: Type.Array(Type.Object({ id: Type.Integer({ minimum: 1 }),
			target: Type.Optional(Type.String()) }), { minItems: 1 }) }),
		async execute(_id, args, signal, _update, ctx) {
			check(ctx);
			const owner = project();
			if (!pending || pending.owner !== owner || signal?.aborted) throw new Error("No current cleanup report.");
			const { audit: saved, token, findings, draft } = pending;
			const branch = ctx.sessionManager.getBranch();
			const start = branch.findIndex(e => e.type === "custom_message" && e.customType === "hise-cleanup-review"
				&& (e.details as { token?: string })?.token === token);
			if (start < 0 || !branch.slice(start + 1).some(e => e.type === "message" && e.message.role === "user")) {
				throw new Error("Present the findings first and wait for the maintainer's choice.");
			}
			const current = saved.rescan();
			const { graph, edges } = current;
			if (!saved.unchanged(current)) throw new Error("Documents or graph changed. Refresh with /cleanup.");
			const after = saved.before && { ...saved.before };
			const applied = new Set<number>();
			const selected: Finding[] = [];
			let documentsChanged = false;
			let graphChanged = false;
			for (const { id, target } of args.repairs) {
				const index = id - findings.length - 1;
				const repair = saved.repairs[index];
				if (applied.has(id)) throw new Error(`Repeated repair: ${id}`);
				applied.add(id);
				if (!repair) {
					const finding = findings[id - 1];
					if (!finding?.file || target || !owner || !after) throw new Error(`Not an applicable repair: ${id}`);
					selected.push(finding);
					continue;
				}
				if ("apply" in repair) {
					if (!after || target) throw new Error(`Invalid document repair: ${id}`);
					repair.apply(after);
					documentsChanged = true;
				} else {
					graphChanged = true;
					const options = saved.findings.candidates[index].targets!;
					const value = target ?? (options.length === 1 ? options[0] : undefined);
					if (!value || !options.includes(value)) throw new Error(`Specify a listed target for repair ${id}.`);
					const edge = repair.index < 0 ? { ...repair.edge } : edges[repair.index];
					edge[repair.side] = value;
					if (repair.index < 0) edges.push(edge);
				}
			}
			if (selected.length && owner && after) {
				await draftRepairs(pi, ctx, signal, owner.dir, selected, after, draft, saved.input);
				check(ctx);
				if (signal?.aborted || pending?.token !== token || owner !== project() || !saved.unchanged()) {
					throw new Error("Cleanup interrupted or project changed. No changes applied.");
				}
				documentsChanged = true;
			}
			const next = graphChanged ? serialize(edges) : graph;
			validate(root, graph, next);
			// A report can outlive a discard in /drafts, even for worker-free repairs.
			draft.save();
			if (documentsChanged && owner && saved.before && after) {
				publishCleanup(pi, root, owner, saved.before, after, { before: graph, after: next });
			} else {
				const release = lockGraph(root, "cleanup");
				try {
					if (!saved.unchanged()) throw new Error("Scan changed. Run /cleanup again.");
					replace(graphPath(root), graph, next);
				} finally { release(); }
			}
			clear();
			draft.finish();
			return { content: [{ type: "text" as const, text: `Applied cleanup repairs: ${[...applied].join(", ")}` }], details: {} };
		},
	});
	return async (ctx: ExtensionContext, args: string, controller: AbortController, recheck: () => void) => {
		const flags = args.trim().split(/\s+/).filter(Boolean);
		if (flags.some(flag => flag !== "--force" && flag !== "--all")) throw new Error("Usage: /cleanup [--force] [--all]");
		const owner = project();
		if (owner && !flags.includes("--force") && hasUnsyncedActivity(ctx, owner.name)) {
			ctx.ui.notify("Unsynced activity. Run /sync first or /cleanup --force to audit saved documents only.", "warning");
			return;
		}
		clear();
		const result = audit(root, ctx, flags.includes("--all"), owner);
		const draft = await openWorkflow(ctx, root, "cleanup", owner?.name ?? "", result.input, controller.signal);
		if (!draft) return;
		recheck();
		const findings = await investigate(pi, ctx, controller, owner?.dir, result.findings, draft, result.input);
		recheck();
		if (!result.unchanged()) {
			throw new Error("Project changed during audit. Retry /cleanup.");
		}
		const token = randomUUID();
		const applicable = findings.filter(row => row.file && result.before?.[row.file]);
		const lines = result.warnings.map(issue => `- Review: ${issue}. Restore or update the graph link.`);
		lines.push(...result.findings.structural.map(issue => `- Review: ${issue}`));
		lines.push(...findings.map(row => applicable.includes(row)
			? `${applicable.indexOf(row) + 1}. ${row.file}: ${row.summary} ${row.correction}`
			: `- Review: ${row.summary} ${row.correction}`));
		for (const row of result.findings.candidates) {
			lines.push(`${applicable.length + row.id}. ${row.label}${row.targets ? ` Targets: ${row.targets.join(", ")}` : ""}`);
		}
		if (!lines.length) {
			draft.finish();
			return ctx.ui.notify("Cleanup: no material issues found.", "info");
		}
		pi.sendMessage({ customType: "hise-cleanup-review", display: true, details: { token },
			content: ["Cleanup findings (saved state only; no changes made):", ...lines,
				"Reply with the repair numbers to apply. Unnumbered findings need discussion."].join("\n") });
		if (applicable.length || result.repairs.length) pending = { audit: result, owner, token, findings: applicable, draft };
		else draft.finish();
	};
}

export async function promotion(ctx: ExtensionContext, root: string, owner: ReturnType<typeof openProject>,
	key: string, source: { path: string; text: string }, plan: string, draft?: WorkflowDraft) {
	const graph = readGraph(root);
	const edges = parseGraph(graph);
	const targets = parsePlan(plan).filter(item => !item.fields.Proxy);
	const changes: string[] = [];
	for (const edge of edges) {
		if (edge.to !== key && edge.from !== key) continue;
		const before = describe(edge);
		if (edge.type === "delegates" || edge.type === "requires") {
			if (!targets.length) throw new Error("No destination milestone. Revise the proposal before promotion.");
			const labels = targets.map(item => `${item.id} - ${item.title}`);
			const choose = () => ctx.ui.select(`Which milestone delivers ${edge.from}?`, labels);
			const selected = draft ? await draft.step(`promotion-${edges.indexOf(edge)}`,
				{ graph, plan, key, owner: owner.name }, choose) : await choose();
			if (!selected || !labels.includes(selected)) throw new Error("Promotion cancelled.");
			edge.to = `${owner.name}#${targets[labels.indexOf(selected)].id}`;
		} else if (edge.from === key) edge.from = owner.name;
		else edge.to = owner.name;
		changes.push(`${before} -> ${describe(edge)}`);
	}
	const after = changes.length ? serialize(edges) : graph;
	const origin = relative(root, source.path).split(sep).join("/");
	const notice = ["> Original proposal - read-only historical reference.",
		"> The actual implementation is subject to change. Consult PLAN.md and SPEC.md for current requirements.",
		"> Do not update this snapshot during implementation. Compare it with HISTORY.md at completion.",
		`> Original location for resolving relative links: ${origin}`].join("\n");
	const snapshot = `${notice}\n\n${source.text}`;
	if (!Buffer.from(source.text).equals(readFileSync(source.path))) throw new Error("Expected unchanged UTF-8 proposal.");
	if (!await ctx.ui.confirm(`Promote ${key} to ${owner.name}?`,
		[plan, ...changes, `Move ${origin} to ${owner.name}/PROPOSAL.md and remove the backlog copy.`,
			"Other Markdown links will not be rewritten. Run /cleanup to check them.", notice].join("\n"))) {
		throw new Error("Promotion cancelled.");
	}
	return (draft: Draft) => {
		const release = lockGraph(root, owner.name);
		try {
			const current = proposals(root).get(key);
			if (!current || current.path !== source.path || current.text !== source.text || current.promoted
				|| readGraph(root) !== graph) throw new Error("Proposal or graph changed. Retry promotion.");
			const prior = new Set(loadRoadmap(root, "").errors);
			owner.initialize({ ...draft, "PROPOSAL.md": snapshot }, () => {
				const next = loadRoadmap(root, "", undefined, after);
				const errors = next.errors.filter(error => !prior.has(error));
				if (errors.length) throw new Error(errors.join("; "));
				if (graph !== after) replace(graphPath(root), graph, after);
				try {
					// Remove the backlog copy last, only after verifying both files byte for byte.
					const stat = lstatSync(source.path);
					if (!stat.isFile() || stat.nlink !== 1 || !readFileSync(source.path).equals(Buffer.from(source.text))
						|| !readFileSync(join(owner.dir, "PROPOSAL.md")).equals(Buffer.from(snapshot))) {
						throw new Error("Proposal changed during promotion. Source retained.");
					}
					unlinkSync(source.path);
				} catch (error) {
					if (graph !== after) replace(graphPath(root), after, graph);
					throw error;
				}
			});
		} finally { release(); }
	};
}
