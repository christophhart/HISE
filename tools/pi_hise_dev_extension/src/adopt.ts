import type { ExtensionAPI } from "@earendil-works/pi-coding-agent";
import { closeSync, fstatSync, lstatSync, mkdirSync, openSync, readFileSync, rmdirSync, unlinkSync,
	writeFileSync } from "node:fs";
import { join, relative, sep } from "node:path";
import { markdownLines, parsePlan } from "./documents";
import { documentLink, edgeKey, graphPath, parseGraph, readGraph } from "./graph";
import { replace } from "./links";
import { lockGraph, type openProject } from "./projects";
import { proposalKey, proposals } from "./proposals";
import { loadRoadmap } from "./roadmap";
import { plainDirectory } from "./storage";

type Owner = ReturnType<typeof openProject>;

function verify(path: string, text: string) {
	const stat = lstatSync(path);
	if (!stat.isFile() || stat.nlink !== 1 || !readFileSync(path).equals(Buffer.from(text))) {
		throw new Error(`Expected unchanged UTF-8 file: ${path}`);
	}
}

export function prepareAdoption(root: string, owner: Owner, plan: string, id: string | undefined, key: string,
	source: { path: string; text: string }) {
	const dir = id ? join(owner.dir, "reference") : owner.dir;
	if (id && lstatSync(dir, { throwIfNoEntry: false })) plainDirectory(owner.dir, "reference");
	let number = 1;
	let file = "PROPOSAL.md";
	if (id) {
		do { file = `proposal-${id}-${number++}.md`; }
		while (lstatSync(join(dir, file), { throwIfNoEntry: false }) || plan.includes(`reference/${file}`));
	}
	const path = join(dir, file);
	if (lstatSync(path, { throwIfNoEntry: false })) throw new Error("Project already has a proposal snapshot.");
	const origin = relative(root, source.path).split(sep).join("/");
	const notice = ["> Original proposal - read-only historical reference.",
		"> The actual implementation is subject to change. Consult PLAN.md and SPEC.md for current requirements.",
		"> Do not update this snapshot during implementation. Compare it with HISTORY.md at completion.",
		`> Original location for resolving relative links: ${origin}`].join("\n");
	const snapshot = `${notice}\n\n${source.text}`;
	const link = `  Proposal: [Original proposal ${number - 1}](reference/${file})`;
	const lines = plan.split("\n");
	const row = [...markdownLines(lines)].find(({ line }) => /^- \[[ xX]\] (\S+) - /.exec(line)?.[1] === id);
	if (id && !row) throw new Error(`Missing milestone: ${id}`);
	if (id && row) lines.splice(row.index + 1, 0, link + (row.line.endsWith("\r") ? "\r" : ""));
	const updated = lines.join("\n");
	const planPath = join(owner.dir, "PLAN.md");
	const graph = readGraph(root);
	const edges = parseGraph(graph);
	const changes: string[] = [];
	const destinations = new Set(edges.filter(e => e.from !== key && e.to !== key).map(edgeKey));
	for (const edge of edges) {
		if (documentLink(edge) && edge.to === origin) {
			throw new Error(`Resolve the ${edge.type} link to ${origin} before adoption.`);
		}
		if (edge.from !== key && edge.to !== key) continue;
		const before = `${edge.from} ${edge.type} ${edge.to}`;
		if (edge.type === "requires" || edge.type === "delegates") {
			if (!id) throw new Error(`Choose a milestone with /adopt for ${before}.`);
			edge.to = `${owner.name}#${id}`;
		}
		else if (edge.from === key) edge.from = owner.name;
		else edge.to = owner.name;
		if (destinations.has(edgeKey(edge))) throw new Error(`Resolve duplicate relationship before adoption: ${before}`);
		destinations.add(edgeKey(edge));
		changes.push(`${before} -> ${edge.from} ${edge.type} ${edge.to}`);
	}
	const after = changes.length ? JSON.stringify({ version: 1, relations: edges }, null, 2) + "\n" : graph;
	function check() {
		const current = proposals(root).get(key);
		if (owner.readPlan() !== plan || current?.path !== source.path || current.promoted || readGraph(root) !== graph) {
			throw new Error("Project, proposal or graph changed. Retry /adopt.");
		}
		verify(source.path, source.text);
		verify(planPath, plan);
		verify(graphPath(root), graph);
		const prior = new Set(loadRoadmap(root, "").errors);
		const errors = loadRoadmap(root, owner.name, updated, after, true).errors.filter(error => !prior.has(error));
		if (errors.length) throw new Error(errors.join("; "));
	}
	check();
	const preview = [`Move ${origin} to ${relative(root, path)} and remove the backlog copy.`,
		...(id && row ? [`PLAN.md: ${row.line.trim()}`, link] : []), ...changes,
		"Other Markdown links will not be rewritten. Run /cleanup to check them.", snapshot].join("\n");
	function publish() {
		const release = lockGraph(root, owner.name);
		const undo: (() => void)[] = [];
		try {
			check();
			if (!lstatSync(dir, { throwIfNoEntry: false })) {
				mkdirSync(dir);
				undo.push(() => rmdirSync(dir));
			}
			if (id) plainDirectory(owner.dir, "reference");
			const fd = openSync(path, "wx", 0o444);
			try {
				const created = fstatSync(fd);
				undo.push(() => {
					if (id) plainDirectory(owner.dir, "reference");
					const now = lstatSync(path);
					if (created.ino !== now.ino || created.dev !== now.dev || !now.isFile()
						|| !Buffer.from(snapshot).subarray(0, now.size).equals(readFileSync(path))) {
						throw new Error(`Changed snapshot retained: ${path}`);
					}
					unlinkSync(path);
				});
				writeFileSync(fd, snapshot);
			} finally { closeSync(fd); }
			if (id) {
				replace(planPath, plan, updated);
				undo.push(() => replace(planPath, updated, plan));
			}
			if (after !== graph) {
				replace(graphPath(root), graph, after);
				undo.push(() => replace(graphPath(root), after, graph));
			}
			owner.readPlan();
			if (id) plainDirectory(owner.dir, "reference");
			verify(path, snapshot);
			verify(planPath, updated);
			verify(graphPath(root), after);
			verify(source.path, source.text);
			unlinkSync(source.path);
		} catch (error) {
			const failures: string[] = [];
			for (const restore of undo.reverse()) {
				try { restore(); } catch (issue) { failures.push(String(issue)); }
			}
			if (failures.length) throw new Error(`${error}; review incomplete rollback: ${failures.join("; ")}`);
			throw error;
		} finally { release(); }
	}
	return { preview, publish };
}

export function registerAdoption(pi: ExtensionAPI, root: string,
	project: () => ReturnType<typeof openProject> | undefined, busy: () => boolean): void {
	let running = false;
	pi.registerCommand("adopt", {
		description: "Archive a proposal: /adopt [milestone|--origin] [proposal filename]",
		async handler(args, ctx) {
			if (running) return ctx.ui.notify("Adoption already in progress.", "warning");
			running = true;
			try {
				const owner = project();
				if (!owner) throw new Error("Bind an existing project before /adopt.");
				const leaf = ctx.sessionManager.getLeafId();
				function guard() {
					if (ctx.mode !== "tui" || busy() || project() !== owner || ctx.signal?.aborted || !ctx.isIdle()
						|| ctx.hasPendingMessages() || ctx.sessionManager.getLeafId() !== leaf) {
						throw new Error("Use /adopt in an unchanged, idle project terminal session.");
					}
				}
				guard();
				const plan = owner.readPlan()!;
				const items = parsePlan(plan).filter(item => !item.fields.Proxy);
				const [id, ...rest] = args.trim().split(/\s+/);
				if (!items.length && id !== "--origin") throw new Error("No local milestones.");
				const labels = items.map(item => `${item.id} - ${item.title}`);
				const selection = id || await ctx.ui.select("Adopt into which milestone?", labels);
				if (!selection) return;
				guard();
				const item = id ? items.find(entry => entry.id === id) : items[labels.indexOf(selection)];
				if (!item && id !== "--origin") throw new Error(`Expected a local milestone: ${selection}`);
				const catalog = proposals(root);
				const keys = [...catalog].filter(([, p]) => p.purpose && !p.promoted).map(([key]) => key);
				if (!keys.length) throw new Error("No eligible backlog proposals.");
				const key = rest.length ? proposalKey(args.trim().slice(id.length))
					: await ctx.ui.select("Adopt which proposal?", keys);
				if (!key) return;
				guard();
				const source = catalog.get(key);
				if (!source?.purpose || source.promoted) throw new Error(`Missing, incomplete or promoted: ${key}`);
				const action = prepareAdoption(root, owner, plan, item?.id, key, source);
				const destination = item ? `${owner.name}#${item.id}` : owner.name;
				if (!await ctx.ui.confirm(`Adopt ${key} into ${destination}?`, action.preview)) return;
				guard();
				action.publish();
				ctx.ui.notify(`Adopted ${key} into ${destination}.`, "info");
			} catch (error) { ctx.ui.notify(String(error), "error"); }
			finally { running = false; }
		},
	});
}
