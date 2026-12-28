import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { createHash, randomUUID } from "node:crypto";
import { lstatSync, readFileSync, readdirSync, renameSync, unlinkSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { plainDirectory, runtime } from "./storage";

interface State {
	version: 1;
	command: string;
	scope: string;
	input: string;
	updated: string;
	revision: string;
	steps: Record<string, { fingerprint: string; value: unknown }>;
}

const digest = (input: unknown) => createHash("sha256").update(JSON.stringify([input])).digest("hex");
const directory = (root: string) => plainDirectory(runtime(root), "workflows", true);
const filename = (command: string, scope: string) => `${digest([command, scope])}.json`;
const label = (state: State) => `/${state.command} ${state.scope || "(unbound)"} | ${state.updated} | `
	+ (Object.keys(state.steps).at(-1) || "started");

function read(path: string) {
	const stat = lstatSync(path, { throwIfNoEntry: false });
	if (!stat) return;
	if (!stat.isFile() || stat.nlink !== 1) throw new Error("Unsafe workflow draft.");
	const raw = readFileSync(path, "utf8");
	const state: State = JSON.parse(raw);
	if (state.version !== 1 || typeof state.command !== "string" || typeof state.scope !== "string"
		|| !state.steps || !path.endsWith(filename(state.command, state.scope))) throw new Error("Invalid workflow draft.");
	return { raw, state };
}

// A revision check prevents a suspended terminal from overwriting a newer or discarded draft.
export class WorkflowDraft {
	constructor(private root: string, private path: string, private state: State, private previous?: string,
		private signal?: AbortSignal) {}

	private verify() {
		if (this.signal?.aborted || join(directory(this.root), filename(this.state.command, this.state.scope)) !== this.path
			|| read(this.path)?.raw !== this.previous) throw new Error("Workflow changed or cancelled. Resume the command.");
	}

	save() {
		this.verify();
		this.state.updated = new Date().toISOString();
		this.state.revision = randomUUID();
		const raw = JSON.stringify(this.state);
		const temp = `${this.path}.${randomUUID()}`;
		writeFileSync(temp, raw, { flag: "wx", mode: 0o600 });
		try {
			this.verify();
			renameSync(temp, this.path);
			this.previous = raw;
		} finally { if (lstatSync(temp, { throwIfNoEntry: false })) unlinkSync(temp); }
	}

	get<T>(key: string) { return this.state.steps[key]?.value as T | undefined; }
	set(key: string, value: unknown, input?: unknown) {
		this.state.steps[key] = { fingerprint: digest(input), value };
		this.save();
	}
	forget(key: string) {
		delete this.state.steps[key];
		this.save();
	}
	async step<T>(key: string, input: unknown, run: () => Promise<T>): Promise<T> {
		this.verify();
		const cached = this.state.steps[key];
		if (cached && cached.fingerprint === digest(input)) return cached.value as T;
		const value = await run();
		if (value !== undefined) this.set(key, value, input);
		return value;
	}
	// Discussion-based commands can resume in a new session without pasting the source again.
	async source<T extends object>(ctx: ExtensionContext, current: T): Promise<T | undefined> {
		const saved = this.get<T>("source");
		if (saved && digest(saved) !== digest(current)) {
			const choices = ["Use saved discussion", "Use current discussion"];
			const choice = await ctx.ui.select("Discussion changed. Which source should be used?", choices);
			if (!choice) return;
			if (choice === choices[0]) return saved;
		}
		if (!saved || digest(saved) !== digest(current)) this.set("source", current);
		return current;
	}
	async repair(ctx: ExtensionContext, key: string, raw: string, error: unknown) {
		const choices = ["Edit saved response", "Regenerate this step on next run", "Keep draft and stop"];
		const choice = await ctx.ui.select(`Cannot validate ${key}: ${String(error).slice(0, 300)}`, choices);
		if (choice === choices[1]) this.forget(key);
		if (choice !== choices[0]) return;
		const edited = await ctx.ui.editor(`Repair ${key} (Escape keeps previous draft)`, raw);
		if (edited === undefined) return;
		this.state.steps[key].value = edited;
		this.save();
		return edited;
	}
	finish() {
		this.verify();
		unlinkSync(this.path);
	}
}

export async function openWorkflow(ctx: ExtensionContext, root: string, command: string, scope: string,
	input: unknown, signal?: AbortSignal) {
	const path = join(directory(root), filename(command, scope));
	const existing = read(path);
	const fingerprint = digest(input);
	let state: State = { version: 1, command, scope, revision: "", updated: "", input: fingerprint, steps: {} };
	if (existing) {
		const saved = existing.state;
		const changed = saved.input !== fingerprint;
		const choices = [changed ? "Refresh changed inputs; keep matching steps" : "Resume", "Start over", "Discard draft"];
		const choice = await ctx.ui.select(`${label(saved)}${changed ? " (inputs changed)" : ""}`, choices);
		if (!choice || signal?.aborted) return;
		if (choice === choices[0]) state = { ...saved, input: fingerprint };
		else {
			if (!await ctx.ui.confirm(`${choice}?`, "Saved responses and manual edits will be lost.")) return;
			if (choice === choices[2]) {
				new WorkflowDraft(root, path, saved, existing.raw, signal).finish();
				return;
			}
		}
	}
	const draft = new WorkflowDraft(root, path, state, existing?.raw, signal);
	draft.save();
	return draft;
}

export function registerDrafts(pi: ExtensionAPI, root: string, check: (ctx: ExtensionContext) => void) {
	pi.registerCommand("drafts", {
		description: "Inspect suspended project workflows or discard a draft. Rerun its command to resume.",
		async handler(_args, ctx) {
			try {
				check(ctx);
				const dir = directory(root);
				const drafts = readdirSync(dir).filter(name => /^[a-f0-9]{64}\.json$/.test(name)).map(name => {
					const path = join(dir, name);
					return { path, ...read(path)! };
				});
				if (!drafts.length) return ctx.ui.notify("No suspended workflows.", "info");
				const labels = drafts.map(d => label(d.state));
				const choice = await ctx.ui.select("Workflow drafts (rerun the original command to resume)", labels);
				if (!choice) return;
				const { path, state, raw } = drafts[labels.indexOf(choice)];
				const steps = Object.keys(state.steps).join(", ");
				if (await ctx.ui.confirm("Discard this workflow?", `${choice}\nSaved steps: ${steps || "none"}`)) {
					check(ctx);
					new WorkflowDraft(root, path, state, raw).finish();
				}
			} catch (error) { ctx.ui.notify(String(error), "error"); }
		},
	});
}
