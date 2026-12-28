import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { Type } from "typebox";
import { randomUUID } from "node:crypto";
import { lstatSync, readFileSync, realpathSync, renameSync, writeFileSync } from "node:fs";
import { join, relative, resolve, sep } from "node:path";
import { deliverReflections, pendingRefinement, prepareMilestoneAction, refinementStart, type registerSync } from "./sync";
import { categories } from "./reflections";
import { completionHint } from "./lifecycle";
import { dependencyAdvice, registerDependencies } from "./dependencies";
import { activeBatch, checkpointSubject } from "./staging";
import { projectPath, type openProject } from "./projects";
import { futureIssues, parsePlan } from "./documents";
import { loadRoadmap, type Item } from "./roadmap";
import { configFile, storage } from "./storage";

type Project = ReturnType<typeof openProject>;

function selection(items: Item[], input: string) {
	const ids = new Set<string>();
	for (const token of input.split(/[,\s]+/).filter(s => s && s !== "and")) {
		if (items.some(item => item.id === token)) ids.add(token);
		else {
			const match = /^([\w.]+)-([\w.]+)$/.exec(token);
			const first = items.findIndex(i => i.id === match?.[1]);
			const last = items.findIndex(i => i.id === match?.[2]);
			if (first < 0 || last < first) throw new Error(`Unknown milestone: ${token}`);
			items.slice(first, last + 1).forEach(i => ids.add(i.id));
		}
	}
	return items.filter(item => ids.has(item.id));
}

/** Project bookkeeping only. Never intercept execution or request permission for a tool call. */
export function registerTracking(pi: ExtensionAPI, root: string, project: () => Project | undefined,
	bound: (ctx: ExtensionContext) => string | undefined, status: (ctx: ExtensionContext) => void,
	stage: ReturnType<typeof registerSync>["stage"]) {
	let active: string[] = [];
	let slice: string = randomUUID();
	let recorded = false;
	function ownerFor(ctx: ExtensionContext) {
		const owner = project();
		if (!owner || !ctx.isProjectTrusted() || realpathSync(ctx.cwd) !== root || owner.name !== bound(ctx)) {
			throw new Error("No attached project in this repository.");
		}
		owner.readPlan();
		return owner;
	}
	function save(owner: Project) {
		const data = { project: owner.name, ids: active, slice };
		pi.appendEntry("hise-active-batch", data);
		recorded = true;
		const path = join(owner.local, "implementation.json");
		const temp = `${path}.${randomUUID()}`;
		writeFileSync(temp, JSON.stringify(data), { flag: "wx", mode: 0o600 });
		renameSync(temp, path);
	}
	function restore(ctx: ExtensionContext) {
		const owner = project();
		active = [];
		recorded = false;
		slice = randomUUID();
		if (!owner) return;
		const data = activeBatch(ctx, owner);
		if (data) {
			active = data.ids ?? [];
			slice = data.slice || slice;
			recorded = !!data.slice;
		}
	}
	function pickup(owner: Project) {
		const path = join(owner.local, "implementation.json");
		if (!lstatSync(path, { throwIfNoEntry: false })?.isFile()) return "";
		const data = JSON.parse(readFileSync(path, "utf8"));
		if (!Array.isArray(data.ids) || !data.ids.every((id: unknown) => typeof id === "string")
			|| !/^[a-f0-9-]{36}$/.test(data.slice)) return "";
		const paths = stage.paths(owner, data.slice);
		stage.restore(owner, data.slice);
		active = data.ids;
		slice = data.slice;
		recorded = true;
		pi.appendEntry("hise-active-batch", { project: owner.name, ids: active, slice });
		return paths.length ? `\nUncheckpointed edits: ${paths.join(", ")}` : "";
	}
	pi.on("session_start", (_, ctx) => restore(ctx));
	pi.on("session_tree", (_, ctx) => restore(ctx));
	pi.registerCommand("refine", {
		description: "Start a scoped project update: /refine [feedback]",
		async handler(args, ctx) {
			const owner = ownerFor(ctx);
			if (!pendingRefinement(ctx, owner.name)) pi.appendEntry(refinementStart, { project: owner.name });
			status(ctx);
			if (args.trim()) pi.sendUserMessage(args.trim());
		},
	});
	pi.on("before_agent_start", (event, ctx) => {
		const owner = project();
		if (!owner || event.messageType !== "user") return;
		const refining = pendingRefinement(ctx, owner.name);
		return { systemPrompt: event.systemPrompt + "\nProject tracking is optional. Follow direct requests without "
			+ "requiring an interview, review, approval or tracking action. Dependencies are advisory. "
			+ "Use project_action deliver at completed milestone checkpoints for staging. Include new, concise reflections "
			+ "there and briefly in the delivery summary, or on acceptance for outstanding observations. During work "
			+ "and refinement mention material friction in chat for /sync, naming the milestone. Separately assess HISE "
			+ "tool usability: report confusing syntax, rejected valid inputs and forced fallbacks (e.g. hise-cli to curl) "
			+ "even if successful. Give intent, obstacle, workaround and impact, not raw logs. Skip deliberate alternatives, "
			+ "duplicates and empty categories. Observations are not decisions. Only accept or reopen on "
			+ "maintainer instruction. When splitting or renaming milestones, update PLAN.md and FUTURE.md together. "
			+ "Redistribute scope, criteria and interview records without loss; verify exact IDs before finishing. "
			+ (refining ? "Refinement is being recorded for the next /sync. " : "")
			+ dependencyAdvice };
	});
	// Observe parent edits for attributable staging. Failure to capture evidence never blocks the edit.
	pi.on("tool_call", (event, ctx) => {
		if (!project() || (event.toolName !== "edit" && event.toolName !== "write")) return;
		try {
			const owner = ownerFor(ctx);
			const input = event.input as Record<string, unknown>;
			if (typeof input.path !== "string") return;
			const path = resolve(root, input.path);
			const name = relative(root, path).split(sep).join("/");
			if (name.startsWith(".") || [configFile, ...Object.values(storage(root))]
				.some(p => name === p || name.startsWith(p + "/"))) return;
			const refinement = pendingRefinement(ctx, owner.name);
			if (!refinement && !recorded) save(owner);
			stage.watch(owner, refinement?.id ?? slice, event.toolCallId, path, event.toolName, input);
		} catch (error) { ctx.ui.notify(`No staging evidence: ${error}`, "warning"); }
	});
	// A split can require two ordinary edits. Flag the intermediate mismatch to the agent
	// without blocking the second edit or inventing a mapping for the old scope.
	pi.on("tool_result", event => {
		if (event.isError || (event.toolName !== "edit" && event.toolName !== "write")) return;
		const { path } = event.input as Record<string, unknown>;
		if (typeof path !== "string" || !/(?:^|[\\/])(?:PLAN|FUTURE)\.md$/.test(path)) return;
		try {
			const parts = relative(projectPath(root, ""), resolve(root, path)).split(sep);
			if (parts.length !== 2) return;
			const dir = projectPath(root, parts[0]);
			const plan = join(dir, "PLAN.md"), future = join(dir, "FUTURE.md");
			if (![plan, future].every(file => lstatSync(file, { throwIfNoEntry: false })?.isFile())) return;
			const issues = futureIssues(parsePlan(readFileSync(plan, "utf8")), readFileSync(future, "utf8"));
			if (!issues.length) return;
			const text = [`${parts[0]}: milestone IDs currently disagree. Check both files before finishing.`,
				...issues, "Preserve existing scope and interview records. Ask if the mapping is unclear."].join("\n");
			return { content: [...event.content, { type: "text" as const, text }], structuredContent: event.structuredContent };
		} catch { /* Optional check only; never turn a successful edit into a failed tool call. */ }
	});
	registerDependencies(pi, root, ownerFor);
	pi.registerTool({
		name: "project_action", label: "Project action",
		description: "Optional milestone tracking. Inspect, track work, deliver for staging, accept or reopen on request.",
		parameters: Type.Object({
			action: Type.Union([Type.Literal("inspect"), Type.Literal("start"), Type.Literal("deliver"), Type.Literal("accept"),
				Type.Literal("reopen"), Type.Literal("suggest_transition")]),
			id: Type.Optional(Type.String()), uncertain: Type.Optional(Type.Boolean()),
			note: Type.Optional(Type.String({ maxLength: 1000, pattern: "^[ -~]+$" })),
			reflections: Type.Optional(Type.Array(Type.Object({
				id: Type.String({ description: "Selected local milestone ID" }),
				category: Type.Union(categories.map(label => Type.Literal(label))),
				text: Type.String({ minLength: 1, maxLength: 800, pattern: "^[ -~]+$" }),
			}), { maxItems: 30, description: "New observations only, for deliver or accept. No estimates or approvals." })),
		}),
		async execute(_id, args, signal, _update, ctx) {
			const owner = ownerFor(ctx);
			const { items, links, issues } = loadRoadmap(root, owner.name);
			const reply = (text: string) => ({ content: [{ type: "text" as const, text }], details: { action: args.action } });
			if (args.action === "inspect" || args.action === "suggest_transition") {
				return reply([`Tracking: ${active.join(", ") || "none"}`, ...issues, ...links,
					...items.filter(i => !i.complete).map(i => `${i.id} ${i.title}: ${i.fields.Status ?? "open"}`
						+ (i.blocked.length ? `; prerequisites: ${i.blocked.join(", ")}` : ""))].join("\n"));
			}
			const targets = selection(items, args.id?.trim() || active.join(","));
			const ids = targets.map(i => i.id);
			if (!ids.length) throw new Error("No milestone selected for this record.");
			const label = ids.join(", ");
			if (args.action === "start") {
				active = ids;
				save(owner);
				return reply(`Tracking ${label}.`);
			}
			if (args.action === "deliver") {
				const title = checkpointSubject("Implemented", owner.name, ids, args.note || targets[0].title);
				const docs = deliverReflections(pi, root, owner, targets, args.reflections ?? []);
				stage.finish(ctx, owner, slice, title, docs, true);
				for (const id of ids) pi.appendEntry("hise-delivered", { dir: owner.dir, id });
				return reply(`${label}: delivery checkpoint. Not accepted.`);
			}
			const entry = ctx.sessionManager.getBranch().reverse().find(e => e.type === "message" && e.message.role === "user");
			if (!entry || entry.type !== "message" || entry.message.role !== "user") throw new Error("Missing request.");
			const content = entry.message.content;
			const user = typeof content === "string" ? content : content.map(b => b.type === "text" ? b.text : "").join("");
			const reopen = args.action === "reopen";
			const note = args.note || targets.map(i => i.title).join(", ");
			const apply = prepareMilestoneAction(pi, ctx, root, owner, ids, reopen ? "reopened" : "accepted",
				note, user, entry.id, args.reflections);
			if ((args.uncertain || ids.length > 1 || reopen) && !await ctx.ui.confirm(
				`${reopen ? "Reopen" : "Accept and archive"} ${label}?`, note)) return reply("No changes applied.");
			if (signal?.aborted || owner !== ownerFor(ctx)) throw new Error("Session changed.");
			const docs = apply();
			if (!reopen) stage.finish(ctx, owner, "", checkpointSubject("Implemented", owner.name, ids, note), docs);
			active = active.filter(id => !ids.includes(id));
			save(owner);
			const hint = reopen ? "" : completionHint(owner.readPlan()!, loadRoadmap(root, owner.name).items);
			return reply(`${label} ${reopen ? "reopened" : "accepted and archived"}.${hint}`);
		},
	});
	return pickup;
}
