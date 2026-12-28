import { lstatSync, readFileSync, realpathSync } from "node:fs";
import { isAbsolute, join } from "node:path";
import { documentIssue, documentLink, parseGraph, readGraph } from "../src/graph";
import { northStar, proposals } from "../src/proposalCatalog";
import { documentNames } from "../src/projects";
import { loadRoadmap, state } from "../src/roadmap";
import { runtimePath, storage } from "../src/storage";

export function snapshot(input: string) {
	if (!isAbsolute(input) || /^[/\\]{2}/.test(input)) throw new Error("Enter an absolute local repository path.");
	const root = realpathSync(input);
	const { projectRoot, proposalRoot } = storage(root);
	const local = runtimePath(root);
	const graph = readGraph(root);
	const edges = parseGraph(graph);
	const roadmap = loadRoadmap(root, "", undefined, graph);
	const files = new Set(["hise-dev.json", projectRoot, proposalRoot, `${projectRoot}/dependencies.json`]);
	const docs: { path: string; text: string; owners: string[] }[] = [];
	function add(path: string, owner: string) {
		const known = docs.find(doc => doc.path === path);
		if (known) {
			if (!known.owners.includes(owner)) known.owners.push(owner);
			return known.text;
		}
		files.add(path);
		if (documentIssue(root, path)) return "";
		const file = join(root, path);
		if (lstatSync(file).nlink !== 1) return "";
		const text = readFileSync(file, "utf8");
		docs.push({ path, text, owners: [owner] });
		return text;
	}
	const projects = roadmap.children.map(group => {
		const { name, status, issues, links } = group;
		const dir = `${projectRoot}/${name}`;
		const plan = add(`${dir}/PLAN.md`, name);
		for (const file of [...documentNames.slice(1), "PROPOSAL.md", "POSTMORTEM.md"])
			add(`${dir}/${file}`, name);
		add(`${local}/${name}/HANDOFF.md`, name);
		const items = group.items.map(item => {
			for (const dep of item.requires) {
				if (dep.project === name) edges.push({ type: "requires", from: item.key, to: dep.key });
			}
			return { key: item.key, title: item.title, state: state(item), blocked: item.blocked,
				owner: item.delegate?.key ?? item.proposal, issues: item.issues, links: item.links };
		});
		return { name, status, issues, links, purpose: northStar(plan), items };
	});
	const ideas = [...proposals(root)].map(([key, p]) => {
		const path = `${proposalRoot}/${key.slice("proposal:".length)}`;
		files.add(path);
		docs.push({ path, text: p.text, owners: [key] });
		return { key, purpose: p.purpose, promoted: p.promoted };
	});
	for (const edge of edges) {
		if (documentLink(edge) && /\.md$/i.test(edge.to)) add(edge.to, edge.from.split("#")[0]);
	}
	// Observe optional files too, including a handoff created after the first page load.
	function stamp() {
		return [...files].map(path => {
			const stat = lstatSync(join(root, path), { throwIfNoEntry: false });
			return stat ? `${stat.ctimeMs}:${stat.mtimeMs}:${stat.size}:${stat.ino}` : "-";
		}).join("|");
	}
	const initial = stamp();
	return { changed: () => stamp() !== initial, data: { root, projects, ideas, docs, edges, errors: roadmap.errors } };
}

export type Dashboard = ReturnType<typeof snapshot>["data"];
export type Project = Dashboard["projects"][number];
export type Milestone = Project["items"][number];
