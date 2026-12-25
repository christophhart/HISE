import type { ExtensionContext } from "@earendil-works/pi-coding-agent";
import { randomUUID } from "node:crypto";
import { lstatSync, readFileSync, renameSync, unlinkSync, writeFileSync } from "node:fs";
import { dirname, join, relative, resolve, sep } from "node:path";
import { mapDestinations } from "./draftReferences";
import { storage } from "./storage";
import { markdownLines, parsePlan } from "./documents";
import { edgeKey, endpoint, graphPath, parseGraph, readGraph, type Relation } from "./graph";
import { documentNames, lockGraph, projectCompletions, projectPath, type Draft, type openProject } from "./projects";
import { isProposal, proposalFile, proposals } from "./proposals";
import { loadRoadmap } from "./roadmap";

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

function scan(root: string) {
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
	for (const { value } of projectCompletions(root, "") ?? []) {
		const dir = projectPath(root, value);
		const text = documentNames.map(file => {
			const path = join(dir, file);
			const body = lstatSync(path, { throwIfNoEntry: false })?.isFile() ? readFileSync(path, "utf8") : "";
			checkReferences(path, body);
			return body;
		});
		docs.set(value, text.join("\n"));
	}
	const projects = [...docs.keys()];
	const group = loadRoadmap(root, "", undefined, graph);
	const items = group.children.flatMap(g => g.items).filter(i => docs.has(i.project));
	const milestones = items.map(i => i.key);
	const proxies = items.filter(i => i.fields.Proxy).map(i => i.key);
	const owners = milestones.filter(key => !proxies.includes(key));
	const entities = [...projects, ...available];
	const issues: { label: string; index: number; side: "from" | "to"; choices: string[]; edge: Relation }[] = [];
	function inspect(edge: Relation, index: number, side: "from" | "to", choices: string[]) {
		if (choices.includes(edge[side])) return;
		issues.push({ label: `Replace ${side}: ${describe(edge)}`, edge, index, side, choices });
	}
	edges.forEach((edge, index) => {
		const { type } = edge;
		inspect(edge, index, "from", type === "delegates" ? proxies : type === "requires" ? milestones
			: type === "related" ? entities : projects);
		inspect(edge, index, "to", type === "delegates" ? [...owners, ...available] : type === "requires" ? [...milestones, ...available]
			: type === "related" ? entities : projects);
	});
	for (const from of proxies) {
		if (!edges.some(e => e.type === "delegates" && e.from === from)) {
			issues.push({ label: `Bind proxy ${from}`, index: -1, side: "to", choices: [...owners, ...available],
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
			if (!related.length && entities.length > 1) issues.push({ label: `Connect ${key} (informational)`,
				index: -1, side: "to", choices: entities, edge: { type: "related", from: key, to: "" } });
		}
	}
	const known = new Set(edges.map(edgeKey));
	for (const [from, text] of docs) {
		const prose = [...markdownLines(text.split(/\r?\n/))].map(row => row.line).join("\n").replace(/%20/gi, " ");
		for (const to of entities) {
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

export async function checkLinks(ctx: ExtensionContext, root: string, check: () => void, readOnly: boolean) {
	const { graph, edges, issues, report, stamp } = scan(root);
	ctx.ui.notify([...report, ...issues.map(i => i.label)].join("\n") || "No proposals or link issues.", "info");
	if (readOnly || !issues.length) return;
	const changes: string[] = [];
	const remaining = [...issues];
	while (remaining.length) {
		const labels = remaining.map((issue, i) => `${i + 1}. ${issue.label}`);
		const choice = await ctx.ui.select("Choose a link to repair or add", ["Preview selected changes", ...labels]);
		if (!choice) return;
		if (choice === "Preview selected changes") break;
		const index = labels.indexOf(choice);
		const issue = remaining[index];
		const edge = issue.index < 0 ? issue.edge : edges[issue.index];
		const other = edge[issue.side === "from" ? "to" : "from"];
		const options = issue.choices.filter(key => endpoint(key) !== endpoint(other));
		if (!options.length) { ctx.ui.notify("No eligible destination.", "warning"); continue; }
		const target = await ctx.ui.select(issue.label, options);
		if (!target) continue;
		const old = describe(edge);
		edge[issue.side] = target;
		if (issue.index < 0) edges.push(edge);
		changes.push(`${issue.index < 0 ? "Add" : `Replace ${old} with`} ${describe(edge)}`);
		remaining.splice(index, 1);
	}
	if (!changes.length) return;
	const after = serialize(edges);
	validate(root, graph, after);
	if (!await ctx.ui.confirm("Apply selected graph changes?", changes.join("\n"))) return;
	check();
	const release = lockGraph(root, "links");
	try {
		if (scan(root).stamp !== stamp) throw new Error("Scan changed. Run /links again.");
		validate(root, graph, after);
		replace(graphPath(root), graph, after);
	} finally { release(); }
	ctx.ui.notify("Graph updated.", "info");
}

export async function promotion(ctx: ExtensionContext, root: string, owner: ReturnType<typeof openProject>,
	key: string, source: { path: string; text: string }, plan: string) {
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
			const selected = await ctx.ui.select(`Which milestone delivers ${edge.from}?`, labels);
			if (!selected) throw new Error("Promotion cancelled.");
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
			"Other Markdown links will not be rewritten. Run /links to check them.", notice].join("\n"))) {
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
