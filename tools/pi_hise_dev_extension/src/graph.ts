import { lstatSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { isProposal, proposalKey } from "./proposalCatalog";
import { projectId, projectPath } from "./projects";

export type Relation = {
	type: "requires" | "delegates" | "extends" | "related" | "maintains" | "references";
	from: string; to: string; reason?: string; description?: string; after?: string; before?: string;
};
export const graphPath = (root: string) => join(projectPath(root, ""), "dependencies.json");
export const emptyGraph = '{\n  "version": 1,\n  "relations": []\n}\n';
// The project root has already passed storage path validation. Never replace a
// missing graph with an empty one when the directory contains project data.
export function graphSetup(root: string, projectRoot: string) {
	const dir = join(root, projectRoot);
	if (!lstatSync(dir, { throwIfNoEntry: false })) return "new";
	const stat = lstatSync(join(dir, "dependencies.json"), { throwIfNoEntry: false });
	if (stat) {
		if (!stat.isFile() || stat.nlink !== 1) throw new Error("Unsafe dependencies.json. No changes made.");
		return "existing";
	}
	return readdirSync(dir).length ? "missing" : "new";
}
export function initializeGraph(root: string, projectRoot: string) {
	const dir = projectPath(root, "", true);
	if (dir !== join(root, projectRoot) || graphSetup(root, projectRoot) !== "new") {
		throw new Error("Project storage changed. No graph created. Retry /project-setup.");
	}
	writeFileSync(join(dir, "dependencies.json"), emptyGraph, { flag: "wx" });
}
export function readGraph(root: string) {
	const path = graphPath(root);
	const stat = lstatSync(path, { throwIfNoEntry: false });
	if (!stat?.isFile() || stat.nlink !== 1) throw new Error("Missing or unsafe dependencies.json. Restore it or run /project-setup for first setup.");
	return readFileSync(path, "utf8");
}
export const milestoneId = /^[A-Za-z0-9][A-Za-z0-9_.-]*$/;
export function documentLink(edge: Relation) {
	return edge.type === "maintains" || edge.type === "references";
}

// Document targets are repository paths, never project or proposal identifiers.
// A moved file is a diagnostic, not a reason to invalidate the owning milestone.
export function documentIssue(root: string, path: string) {
	let current = root;
	const parts = path.split("/");
	try {
		for (const [i, part] of parts.entries()) {
			current = join(current, part);
			const stat = lstatSync(current, { throwIfNoEntry: false });
			if (!stat) return "Missing document";
			if (i === parts.length - 1 ? !stat.isFile() : !stat.isDirectory()) return "Unsafe document path";
		}
	} catch { return "Inaccessible document"; }
	return "";
}

export function relation(input: unknown): Relation {
	if (!input || typeof input !== "object") throw new Error("Expected a relationship.");
	const r = { ...input } as Relation;
	const allowed = ["type", "from", "to", "reason", "description"];
	if (r.type === "extends") allowed.push("after", "before");
	if ((!documentLink(r) && !["requires", "delegates", "extends", "related"].includes(r.type))
		|| Object.keys(r).some(k => !allowed.includes(k))
		|| (r.description !== undefined && (typeof r.description !== "string" || /[^\t\n\r -~]/.test(r.description)))
		|| (r.reason !== undefined && (typeof r.reason !== "string" || /[^ -~]/.test(r.reason) || r.reason.length > 500))) {
		throw new Error("Invalid relationship type, fields or reason.");
	}
	if (documentLink(r)) {
		if (typeof r.from !== "string" || typeof r.to !== "string") throw new Error("Missing document endpoint.");
		const [project, id, ...extra] = r.from.split("#");
		projectId(project);
		if (extra.length || (id !== undefined && !milestoneId.test(id))) throw new Error(`Invalid owner: ${r.from}`);
		if (/[^ -~]|[\\:#]/.test(r.to) || r.to.split("/").some(p => !p || p.startsWith(".") || p.trim() !== p)) {
			throw new Error(`Expected a repository-relative document path: ${r.to}`);
		}
		return r;
	}
	const hard = r.type === "requires" || r.type === "delegates";
	const projects = [r.from, r.to].map((value, index) => {
		if (typeof value !== "string") throw new Error("Missing graph endpoint.");
		if (isProposal(value) && (r.type === "related" || (index === 1 && hard))) {
			const key = proposalKey(value);
			r[index === 0 ? "from" : "to"] = key;
			return key;
		}
		const parts = value.split("#");
		if (hard ? parts.length !== 2 || !milestoneId.test(parts[1]) : parts.length !== 1) {
			throw new Error(`Invalid ${r.type} endpoint: ${value}`);
		}
		return projectId(parts[0]);
	});
	if (projects[0] === projects[1]) throw new Error("Use PLAN.md for local relationships.");
	if (r.type === "extends" && (r.after === r.before || ![r.after, r.before].every(id =>
		typeof id === "string" && milestoneId.test(id)))) throw new Error("Invalid extension boundaries.");
	return r;
}
export function edgeKey(r: Relation) {
	const endpoints = [r.from, r.to];
	if (r.type === "related") endpoints.sort();
	return [r.type, ...endpoints].join(":");
}
export function parseGraph(text: string): Relation[] {
	const graph = JSON.parse(text);
	if (graph?.version !== 1 || !Array.isArray(graph.relations) || Object.keys(graph).length !== 2) {
		throw new Error("Invalid dependencies.json. Expected version 1 and relations.");
	}
	return graph.relations.map(relation);
}
export const endpoint = (key: string) => key.split("#")[0];
export const touches = (edge: Relation, name: string) => endpoint(edge.from) === name
	|| (!documentLink(edge) && endpoint(edge.to) === name);
