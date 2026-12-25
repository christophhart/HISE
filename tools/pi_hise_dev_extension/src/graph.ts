import { lstatSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { isProposal, proposalFile } from "./proposals";
import { projectId, projectPath } from "./projects";

export type Relation = {
	type: "requires" | "delegates" | "extends" | "related";
	from: string; to: string; reason?: string; description?: string; after?: string; before?: string;
};
export const graphPath = (root: string) => join(projectPath(root, ""), "dependencies.json");
export const emptyGraph = '{\n  "version": 1,\n  "relations": []\n}\n';
export function initializeGraph(root: string) {
	projectPath(root, "", true);
	writeFileSync(graphPath(root), emptyGraph, { flag: "wx" });
}
export function readGraph(root: string) {
	const path = graphPath(root);
	const stat = lstatSync(path, { throwIfNoEntry: false });
	if (!stat?.isFile() || stat.nlink !== 1) throw new Error("Missing or unsafe dependencies.json. Restore it or run /graph-init for first setup.");
	return readFileSync(path, "utf8");
}
export const milestoneId = /^[A-Za-z0-9][A-Za-z0-9_.-]*$/;
export function relation(input: unknown): Relation {
	if (!input || typeof input !== "object") throw new Error("Expected a relationship.");
	const r = input as Relation;
	const allowed = ["type", "from", "to", "reason", "description"];
	if (r.type === "extends") allowed.push("after", "before");
	if (!["requires", "delegates", "extends", "related"].includes(r.type)
		|| Object.keys(r).some(k => !allowed.includes(k))
		|| (r.description !== undefined && (typeof r.description !== "string" || /[^\t\n\r -~]/.test(r.description)))
		|| (r.reason !== undefined && (typeof r.reason !== "string" || /[^ -~]/.test(r.reason) || r.reason.length > 500))) {
		throw new Error("Invalid relationship type, fields or reason.");
	}
	const hard = r.type === "requires" || r.type === "delegates";
	const projects = [r.from, r.to].map((value, index) => {
		if (typeof value !== "string") throw new Error("Missing graph endpoint.");
		if (isProposal(value) && (r.type === "related" || (index === 1 && hard))) {
			proposalFile(value);
			return value;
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
export const touches = (edge: Relation, name: string) => endpoint(edge.from) === name || endpoint(edge.to) === name;
