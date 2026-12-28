import { lstatSync, readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { parsePlan, section, type Milestone } from "./documents";
import { isProposal, proposals } from "./proposalCatalog";
import { projectStatus } from "./lifecycle";
import { projectId, projectPath } from "./projects";
import { documentIssue, documentLink, edgeKey, endpoint, parseGraph, readGraph, touches, type Relation } from "./graph";

export interface Item extends Milestone {
	key: string;
	project: string;
	delegate?: Item;
	proposal?: string;
	requires: Item[];
	links: string[];
	issues: string[];
	blocked: string[];
	invalid: boolean;
	complete: boolean;
}

export interface Group {
	name: string;
	status: ReturnType<typeof projectStatus>;
	items: Item[];
	children: Group[];
	links: string[];
	errors: string[];
	issues: string[];
}

function readDocument(root: string, project: string, file: string) {
	const path = join(projectPath(root, project), file);
	const stat = lstatSync(path, { throwIfNoEntry: false });
	if (!stat) return undefined;
	if (!stat.isFile()) throw new Error(`Not a plain file: ${file}`);
	return readFileSync(path, "utf8");
}

export function loadRoadmap(root: string, name: string, proposedPlan?: string, graph = readGraph(root),
	allProjects = !name): Group {
	const edges = parseGraph(graph);
	const errors: string[] = [];
	const groups = new Map<string, Group>();
	function load(path: string): Group {
		const known = groups.get(path);
		if (known) return known;
		const group: Group = { name: path, status: "Active", items: [], children: [], issues: [], links: [], errors };
		groups.set(path, group);
		try {
			const plan = path === name && proposedPlan !== undefined ? proposedPlan : readDocument(root, path, "PLAN.md");
			if (plan) group.status = projectStatus(plan);
			if (!plan) group.issues.push("Missing PLAN.md");
			else group.items = parsePlan(plan).map(item => ({
				...item, key: `${path}#${item.id}`, project: path,
				requires: [], links: [], issues: [], blocked: [], invalid: false, complete: false,
			}));
		} catch (error) { group.issues.push(String(error)); }
		return group;
	}

	const top: Group = name ? load(projectId(name)) : { name, status: "Active", items: [], children: [], links: [], issues: [], errors };
	if (allProjects) {
		for (const entry of readdirSync(projectPath(root, ""), { withFileTypes: true })) {
			if (!entry.isDirectory()) continue;
			try { load(projectId(entry.name)); } catch { continue; }
		}
	}
	// Project views follow connected plans. Shared graph edits can also affect disconnected endpoints.
	const relevant = new Set<Relation>();
	const loadEndpoint = (key: string) => { if (!isProposal(key)) load(endpoint(key)); };
	for (const edge of edges) {
		if (!allProjects && !touches(edge, name)) continue;
		relevant.add(edge);
		loadEndpoint(edge.from);
		if (!documentLink(edge)) loadEndpoint(edge.to);
	}
	for (const group of groups.values()) {
		for (const edge of edges) {
			if (documentLink(edge) || endpoint(edge.from) !== group.name || !edge.from.includes("#")) continue;
			relevant.add(edge);
			loadEndpoint(edge.to);
		}
	}
	if (!name) top.children = [...groups.values()].sort((a, b) => a.name.localeCompare(b.name));
	const nodes = new Map([...groups.values()].flatMap(g => g.items.map(i => [i.key, i] as const)));
	function fail(item: Item, message: string) {
		item.invalid = true;
		item.issues.push(message);
	}
	for (const item of nodes.values()) {
		if (item.fields.Interview === "approved") item.fields.Interview = "review";
		if (item.fields.Proxy && (item.fields.Proxy !== "true" || item.checked || item.fields.Status || item.fields.Interview)) {
			fail(item, "Proxy: true cannot have local completion, interview or status");
		}
		for (const field of ["Requires", "See"] as const) {
			for (const ref of item.fields[field]?.split(",").map(s => s.trim()) ?? []) {
				const dep = ref.startsWith("#") && nodes.get(item.project + ref);
				if (field === "See") { if (!dep) item.issues.push(`Unknown See: ${ref}`); }
				else if (dep) item.requires.push(dep);
				else fail(item, `Unknown local prerequisite: ${ref}`);
			}
		}
	}
	const catalog = [...relevant].some(e => isProposal(e.from) || isProposal(e.to)) ? proposals(root) : undefined;
	const seen = new Set<string>();
	for (const edge of relevant) {
		const key = edgeKey(edge);
		const source = nodes.get(edge.from);
		const target = nodes.get(edge.to);
		let problem = seen.has(key) ? "Duplicate link" : "";
		seen.add(key);
		if (documentLink(edge)) {
			if (groups.get(endpoint(edge.from))?.issues.length) problem = "Missing project";
			else if (edge.from.includes("#") && !source) problem = "Missing milestone";
			else problem ||= documentIssue(root, edge.to);
		} else if (isProposal(edge.to) || isProposal(edge.from)) {
			for (const ref of [edge.from, edge.to]) {
				if (isProposal(ref)) {
					const entry = catalog?.get(ref);
					if (!entry?.purpose || entry.promoted) problem = "Missing, incomplete or promoted proposal";
				} else if (groups.get(endpoint(ref))?.issues.length) problem = "Missing project";
			}
			if (edge.type === "requires") {
				if (!source || source.fields.Proxy) problem = "Expected a local consumer milestone";
				else source.blocked.push(edge.to);
			} else if (edge.type === "delegates") {
				if (!source?.fields.Proxy || source.delegate || source.proposal) problem = "Invalid proxy binding";
				else source.proposal = edge.to;
			}
		} else if (edge.type === "requires" || edge.type === "delegates") {
			if (!source || !target) problem = "Missing milestone";
			else if (edge.type === "requires") source.requires.push(target);
			else if (!source.fields.Proxy || source.delegate || source.proposal || target.fields.Proxy) problem = "Invalid proxy binding";
			else source.delegate = target;
		} else if ([edge.from, edge.to].some(p => groups.get(p)!.issues.length)) problem = "Missing project";
		else if (edge.type === "extends") {
			const host = groups.get(edge.to)!.items;
			const start = host.findIndex(i => i.id === edge.after);
			if (start < 0 || start >= host.findIndex(i => i.id === edge.before)) problem = "Invalid extension window";
		}
		if (problem) {
			const message = `${problem}: ${key}`;
			errors.push(message);
			if (source && !documentLink(edge)) fail(source, message);
			for (const g of groups.values()) if (touches(edge, g.name)) g.links.push(`! ${message}`);
		}
	}
	for (const item of nodes.values()) if (item.fields.Proxy && !item.delegate && !item.proposal) fail(item, "Missing proxy binding");
	const resolved = new Set<Item>();
	const stack: Item[] = [];
	function resolve(item: Item) {
		if (resolved.has(item)) return;
		const cycle = stack.indexOf(item);
		if (cycle !== -1) {
			const loop = stack.slice(cycle);
			const diagnostic = `Cycle: ${[...loop, item].map(node => node.key).join(" -> ")}`;
			for (const node of loop) {
				node.invalid = true;
				node.issues.push(diagnostic);
			}
			return;
		}
		stack.push(item);
		for (const dep of item.requires) {
			resolve(dep);
			if (!dep.complete) item.blocked.push(dep.key);
		}
		if (item.delegate) {
			resolve(item.delegate);
			if (item.delegate.invalid) fail(item, `Invalid target: ${item.delegate.key}`);
			item.blocked.push(...item.delegate.blocked);
		}
		stack.pop();
		const checked = item.delegate ? item.delegate.complete : item.checked;
		if (checked && item.blocked.length) item.issues.push("Checked with unmet prerequisites");
		item.complete = checked && !item.invalid;
		resolved.add(item);
	}
	for (const item of nodes.values()) {
		resolve(item);
		if (item.invalid) errors.push(`${item.key}: ${item.issues.join("; ")}`);
	}
	const inverse: Partial<Record<Relation["type"], string>> = { requires: "unlocks", delegates: "implements", extends: "extended by", related: "related" };
	for (const edge of relevant) {
		let note = edge.reason ? ` - ${edge.reason}` : "";
		if (edge.description) note += `\n${edge.description.replace(/\r\n?/g, "\n")}`;
		if (edge.type === "extends") {
			const first = nodes.get(`${edge.to}#${edge.after}`);
			const last = nodes.get(`${edge.to}#${edge.before}`);
			const owner = last?.delegate ?? last;
			const started = owner && /^(in-progress|started|implementing|implemented)$/i.test(owner.fields.Status ?? "");
			const phase = last?.complete ? "closed" : !first?.complete ? "upcoming" : started ? "open! later milestone started" : "open";
			note = ` (${edge.after} -> ${edge.before}: ${phase})` + note;
		}
		if (documentLink(edge)) {
			const group = groups.get(endpoint(edge.from))!;
			const line = `${edge.from} ${edge.type} ${edge.to}${note}`;
			group.links.push(line);
			if (edge.from.includes("#")) nodes.get(edge.from)?.links.push(line);
			else for (const item of group.items) item.links.push(line);
			continue;
		}
		for (const reverse of [false, true]) {
			const [here, there] = reverse ? [edge.to, edge.from] : [edge.from, edge.to];
			const target = nodes.get(there);
			const line = `${here} ${reverse ? "<-" : "->"} ${reverse ? inverse[edge.type] : edge.type} ${there}`
				+ (target ? ` (${state(target)})` : "") + note;
			if (isProposal(here)) continue;
			const group = groups.get(endpoint(here))!;
			group.links.push(line);
			if (here.includes("#")) nodes.get(here)?.links.push(line);
			else for (const item of group.items) item.links.push(line);
		}
	}
	return top;
}

export function state(item: Item): string {
	if (item.complete) return "complete";
	if (item.invalid) return "invalid";
	if (item.blocked.length) return "blocked";
	if (item.proposal) return "proposal";
	if (item.delegate) return state(item.delegate);
	return item.fields.Status ?? "open";
}

// Join hard-wrapped prose without folding headings, list items or code into it.
function paragraphs(lines: string[]) {
	const blocks: string[] = [];
	let prose = "";
	let fence = "";
	for (const line of lines) {
		const marker = /^\s*(```+|~~~+)/.exec(line)?.[1];
		if (fence || marker || !line.trim() || /^(?:#{1,6} |\s*(?:[-*+] |\d+[.)] )|    |[>|])/.test(line)) {
			if (prose) blocks.push(prose);
			prose = "";
			if (marker && (!fence || marker.startsWith(fence))) fence = fence ? "" : marker;
			if (line.trim() || fence || blocks[blocks.length - 1]) blocks.push(line);
		} else prose = prose ? `${prose} ${line.trim()}` : line.trim();
	}
	if (prose) blocks.push(prose);
	return blocks;
}

export function details(root: string, selected: Item): string[][] {
	const lines: string[] = [];
	const seen = new Set<Item>();
	let item = selected;
	while (!seen.has(item)) {
		seen.add(item);
		if (item !== selected) lines.push(`Delegated to ${item.key} - ${item.title}`);
		const archived = item.checked || /^(abandoned|superseded)$/i.test(item.fields.Status ?? "");
		if (item.proposal) {
			const entry = proposals(root).get(item.proposal);
			return [[...lines, `Status: ${state(item)}`, item.proposal, ...item.issues, ...item.links,
				`Draft in a fresh session: /project <name> --from ${item.proposal.slice(9)}`],
				entry?.text.split(/\r?\n/) ?? [], []];
		}
		lines.push(`Status: ${state(item)} | Interview: ${item.fields.Interview ?? (archived ? "n/a" : "pending")}`);
		if (item.fields.Status && item.fields.Status !== state(item)) lines.push(`Plan status: ${item.fields.Status}`);
		if (item.blocked.length) lines.push(`! Blocked by: ${item.blocked.join(", ")}`);
		if (item.delegate) lines.push(`Proxy for ${item.delegate.key}`);
		if (item.requires.length) lines.push(`Requires: ${item.requires.map(dep => `${dep.key} (${state(dep)})`).join(", ")}`);
		if (item.fields.See) lines.push(`See: ${item.fields.See}`);
		lines.push(...item.issues.map(issue => `! ${issue}`), "");
		if (!item.delegate) break;
		item = item.delegate;
		if (seen.has(item)) return [lines];
	}
	const retired = /^(abandoned|superseded)$/i.test(item.fields.Status ?? "");
	const file = item.complete || retired ? "HISTORY.md" : "FUTURE.md";
	const spec: string[] = [];
	const activity: string[] = [];
	let review = "";
	try {
		const doc = readDocument(root, item.project, file);
		const body = doc && section(doc, item.id);
		if (!body) return [[...lines, `! Missing ${file} section for ${item.id}.`]];
		let interview = false;
		let fence = "";
		for (const line of body.split("\n").slice(1)) {
			const marker = /^\s*(```+|~~~+)/.exec(line)?.[1];
			if (fence || marker) {
				if (marker && (!fence || marker.startsWith(fence))) fence = fence ? "" : marker;
				spec.push(line);
				continue;
			}
			if (line === "### Interview progress") { interview = true; continue; }
			if (line === "<!-- end interview progress -->") { interview = false; continue; }
			if (line.startsWith("- Questionnaire:")) activity.push("Questionnaire draft saved.");
			else if (interview && line.startsWith("- Review: ")) review = line.slice(10);
			else if (interview || /^- (Sync progress|archive|implemented|accepted|superseded|abandoned):/.test(line)) {
				activity.push(line.replace(/^- (Decision|Sync progress): /, "- "), "");
			} else spec.push(line);
		}
	} catch (error) { return [[...lines, `! ${String(error)}`]]; }
	const blocks = paragraphs(spec);
	const acceptance = /^(?:#{3,6}\s+)?(?:\*\*)?Acceptance(?: criteria| checks)?(?:\*\*)?(?::|$)\s*/i;
	const start = blocks.findIndex(line => acceptance.test(line));
	const scope = blocks.slice(0, start < 0 ? undefined : start).find(line => line && !line.startsWith("#")) || review;
	if (scope) lines.push("### Scope", scope.length > 360 ? `${scope.slice(0, 357).trimEnd()}...` : scope, "");
	const checks: string[] = [];
	if (start >= 0) {
		const first = blocks[start].replace(acceptance, "");
		if (first) checks.push(first);
		for (const line of blocks.slice(start + 1)) {
			if (line.startsWith("#") || (!line && checks.length && !blocks[start].startsWith("#"))) break;
			if (line) checks.push(line);
		}
	}
	const fallback = /\bAcceptance(?: criteria| checks)?:\s*(.+)/i.exec(review)?.[1];
	if (!checks.length && fallback) checks.push(fallback);
	lines.push("### Acceptance", ...(checks.length ? checks : ["No separate acceptance checks recorded."]));
	if (review) blocks.push("", "### Interview review", review);
	if (!blocks.length) blocks.push("No separate specification recorded. See Activity.");
	return [lines, [`${item.project}/${file}`, "", ...blocks], activity.length ? activity : ["No activity recorded."]];
}
