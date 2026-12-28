import { lstatSync, readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { parsePlan, type Milestone } from "./documents";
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

export function roadmapSummary(group: Group, all: boolean) {
	const clip = (value: string) => {
		const line = value.replace(/[\x00-\x1f\x7f-\x9f]+/g, " ").trim();
		return line.length > 140 ? line.slice(0, 137) + "..." : line;
	};
	const progress = (g: Group) => `${g.items.filter(i => i.complete).length}/${g.items.length} complete`;
	if (!group.name) {
		const groups = group.children.filter(g => all || g.status === "Active");
		const rows = groups.map(g => `- **${g.name}** (${g.status}): ${progress(g)}`
			+ (g.issues.length || g.items.some(i => i.invalid) ? " - check plan" : ""));
		return ["## Project roadmap", "", ...(rows.length ? rows : ["No matching projects."])].join("\n");
	}
	const open = group.items.filter(i => !i.complete && !/^(abandoned|superseded)$/i.test(i.fields.Status ?? ""));
	const lines = [`## ${group.name} (${group.status})`, "", progress(group), ""];
	for (const issue of group.issues.slice(0, 2)) lines.push(`- Check: ${clip(issue)}`);
	for (const item of open.slice(0, 6)) {
		const note = item.issues[0] || (item.blocked.length ? `needs ${item.blocked.join(", ")}`
			: item.delegate?.key || item.proposal || state(item));
		lines.push(`- **${item.id}** ${clip(item.title)} - ${clip(note)}`);
	}
	if (open.length > 6) lines.push(`- ${open.length - 6} more open milestones`);
	if (!open.length && !group.issues.length) lines.push("No open milestones.");
	for (const link of group.links.slice(0, 3)) lines.push(`- ${clip(link)}`);
	return lines.join("\n");
}
