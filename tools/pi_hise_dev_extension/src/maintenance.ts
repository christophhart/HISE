import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { randomUUID } from "node:crypto";
import { documentStamp } from "./pickup";
import { readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { readGraph } from "./graph";
import { recoveryPending, snapshot } from "./sync";
import { openWorkflow, type WorkflowDraft } from "./workflow";
import { checkpointType, planCompression, createPressureGuard } from "./compression";
import type { openProject } from "./projects";

type Project = ReturnType<typeof openProject>;
const maintenance = "hise-maintenance-v1";
type Operation = {
	id: string;
	leaf: string | null;
	session: string;
	started: boolean;
	timer?: ReturnType<typeof setTimeout>;
	failure?: string;
	answerId?: string;
	summary?: string;
	finishFile?: (committed: boolean) => void;
} & ({ kind: "compress"; plan: ReturnType<typeof planCompression> }
	| { kind: "handoff"; project: Project; synced: boolean; stamp: string;
		draft: WorkflowDraft; input: string; unchanged: () => boolean;
		publish: ReturnType<Project["prepareHandoff"]> });

// A failed maintenance turn adds a private prompt and its answer, not new discussion.
function discussionLeaf(ctx: ExtensionContext) {
	const branch = ctx.sessionManager.getBranch().filter(entry => entry.type !== "model_change"
		&& entry.type !== "thinking_level_change" && !(entry.type === "message" && entry.message.role === "system"));
	while (branch.length) {
		const answer = branch[branch.length - 1];
		const prompt = branch[branch.length - 2];
		if (prompt?.type !== "custom_message" || prompt.customType !== maintenance
			|| answer.type !== "message" || answer.message.role !== "assistant"
			|| answer.message.content.some(block => block.type === "toolCall")) return answer.id;
		branch.length -= 2;
	}
	return null;
}

function summaryFor({ name, dir }: Project, text: string, synced: boolean, stamp: string) {
	const body = text.trim().replace(/\r\n/g, "\n");
	const sections = body.split(/^## (?:Current position|Next action|Working context) *$/m);
	if (body.length > 12000 || /[^\t\n -~]/.test(body) || sections.length !== 4 || sections[0]
		|| sections.slice(1).some(part => !part.trim())
		|| !/^## Current position *\n[\s\S]+\n## Next action *\n[\s\S]+\n## Working context *\n/.test(body)) {
		throw new Error("Expected a complete ASCII handoff with all three sections. Context not reset.");
	}
	const status = synced ? "synced" : "not synced";
	return `# ${name} - Session handoff\n\nProject: ${dir}/ (${status})\nDocuments: ${stamp}\n\n${body}\n`;
}

export function registerMaintenance(pi: ExtensionAPI, base: string, project: () => Project | undefined,
	initializing: () => boolean, sync: (ctx: ExtensionContext) => Promise<void>) {
	let current: Operation | undefined;
	const checkPressure = createPressureGuard();
	let pendingAuto: { id: string; report: string; committed: () => void } | undefined;

	function verifyAuto(ctx: ExtensionContext) {
		if (!pendingAuto) return;
		const { id, report, committed: onCommit } = pendingAuto;
		pendingAuto = undefined;
		const committed = ctx.sessionManager.getBranch().some(entry => entry.type === "custom"
			&& entry.customType === checkpointType && (entry.data as { id?: string })?.id === id);
		if (committed) {
			ctx.ui.notify(`Automatic compression committed.\n${report}`, "info");
			onCommit();
		} else ctx.ui.notify("Automatic compression checkpoint not found.", "warning");
	}
	pi.on("turn_start", (_, ctx) => verifyAuto(ctx));

	function finish(ctx: ExtensionContext, op: Operation) {
		clearTimeout(op.timer);
		current = undefined;
		const branch = ctx.sessionManager.getBranch();
		const committed = branch.some(entry => {
			if (op.kind === "compress") {
				return entry.type === "custom" && entry.customType === checkpointType
					&& (entry.data as { id?: string })?.id === op.id;
			}
			return entry.type === "compaction" && entry.id === entry.firstKeptEntryId
				&& (entry.details as { id?: string })?.id === op.id && entry.summary === op.summary;
		});
		try {
			op.finishFile?.(committed);
			if (committed && op.kind === "handoff" && op.finishFile) op.draft.finish();
		}
		catch (error) { ctx.ui.notify(`Handoff recovery needed: ${String(error)}`, "error"); }
		if (!committed) {
			const prefix = op.kind === "handoff" && op.synced ? "Sync retained. " : "";
			ctx.ui.notify(prefix + (op.failure ?? "Maintenance ended without a verified checkpoint."), "warning");
		} else if (op.kind === "compress") {
			ctx.ui.notify(`Compression committed.\n${op.plan.report}`, "info");
		} else {
			const status = op.synced ? "Synced." : "No sync.";
			ctx.ui.notify(`Saved ${op.project.local}/HANDOFF.md and reset context. ${status}`, "info");
		}
	}

	async function start(kind: Operation["kind"], ctx: ExtensionContext, synced: boolean) {
		if (current || initializing() || !ctx.isIdle() || ctx.hasPendingMessages()) {
			throw new Error("Wait until Pi is idle and the queue is empty.");
		}
		const owner = project();
		if (kind === "handoff" && !owner) throw new Error("Bind a named project with /project <name> first.");
		const plan = kind === "compress" ? planCompression(ctx) : undefined;
		if (plan && (!plan.edits.length || !plan.through)) {
			ctx.ui.notify(`Nothing eligible to compress.\n${plan.report}`, "info");
			return;
		}
		const usage = ctx.getContextUsage();
		if (!ctx.model || usage?.tokens == null || usage.contextWindow - usage.tokens < (plan ? 2048 : 8192)) {
			throw new Error("Unknown or insufficient context headroom for a maintenance turn.");
		}
		const info = { id: randomUUID(), session: ctx.sessionManager.getSessionId(),
			leaf: ctx.sessionManager.getLeafId(), started: false };
		let op: Operation;
		let content = "Context maintenance only. Call no tools. Reply with exactly OK and nothing else.";
		if (plan) op = { ...info, kind: "compress", plan };
		else {
			if (!owner) throw new Error("Project changed. Retry /handoff.");
			const publish = owner.prepareHandoff();
			const root = resolve(base, "../..");
			const prompt = `Project: ${owner.name}\nPlans: ${synced ? "sync completed" : "NOT synced"}.\n`
				+ readFileSync(join(base, "prompts/handoff.md"), "utf8");
			const saved = () => JSON.stringify([snapshot(owner), readGraph(root)]);
			const fingerprint = () => JSON.stringify([prompt, discussionLeaf(ctx), saved()]);
			let input = fingerprint();
			const check = () => {
				if (owner !== project() || current || initializing() || !ctx.isIdle() || ctx.hasPendingMessages()
					|| info.session !== ctx.sessionManager.getSessionId() || info.leaf !== ctx.sessionManager.getLeafId()
					|| fingerprint() !== input) throw new Error("Session or documents changed. Retry /handoff.");
			};
			const draft = await openWorkflow(ctx, root, "handoff", owner.name, input);
			if (!draft) return;
			check();
			// Sync is already published, never replay a pending preview or approval.
			if (synced && (recoveryPending(owner)
				|| await draft.step<boolean | undefined>("synced", input, async () => undefined) !== true)) {
				check();
				await sync(ctx);
				info.leaf = ctx.sessionManager.getLeafId();
				input = fingerprint();
				check();
				draft.set("synced", true, input);
			}
			const stamp = documentStamp(owner);
			let raw = await draft.step<string | undefined>("summary", input, async () => undefined);
			let summary: string | undefined;
			if (raw === undefined) content = prompt;
			else {
				// Pi still needs a fresh verified turn to commit a compaction.
				while (true) {
					try { summary = summaryFor(owner, raw, synced, stamp); break; }
					catch (error) {
						raw = await draft.repair(ctx, "summary", raw, error);
						if (raw === undefined) return;
					}
				}
			}
			check();
			const before = saved();
			op = { ...info, kind: "handoff", project: owner, publish, synced, stamp, draft, input, summary,
				unchanged: () => saved() === before && (!synced || !recoveryPending(owner)) };
		}
		current = op;
		op.timer = setTimeout(() => {
			if (current !== op) return;
			op.failure = "Maintenance timed out.";
			if (op.started && !ctx.isIdle()) ctx.abort();
			else finish(ctx, op);
		}, plan ? 30000 : 90000);
		try {
			pi.sendMessage({ customType: maintenance, content, display: false, details: { id: op.id } },
				{ triggerTurn: true });
		} catch (error) {
			clearTimeout(op.timer);
			current = undefined;
			throw error;
		}
	}

	for (const command of ["compress-status", "compress", "handoff"] as const) {
		pi.registerCommand(command, {
			description: command === "compress-status" ? "Estimate local pruning savings without a model call"
				: command === "compress" ? "Prune old tool data using one maintenance turn"
				: "Sync, save HANDOFF.md and reset context: /handoff [--no-sync]",
			handler: async (args, ctx) => {
				if (!ctx.hasUI) throw new Error("Maintenance requires an interactive session.");
				try {
					if (args.trim() && (command !== "handoff" || args.trim() !== "--no-sync")) {
						throw new Error(`Usage: /${command}${command === "handoff" ? " [--no-sync]" : ""}`);
					}
					if (command === "compress-status") ctx.ui.notify(planCompression(ctx).report, "info");
					else await start(command, ctx, command === "handoff" && !args.trim());
				} catch (error) { ctx.ui.notify(String(error), "error"); }
			},
		});
	}

	pi.on("session_before_compact", event => {
		if (!current) return;
		if (event.reason === "threshold" && !current.failure) return { cancel: true };
		current.failure = "Native compaction intervened. Maintenance cancelled.";
	});
	pi.on("before_agent_start", event => {
		if (!current) return;
		if (event.messageType === "custom" && event.message.customType === maintenance
			&& (event.message.details as { id?: string })?.id === current.id) current.started = true;
		else {
			clearTimeout(current.timer);
			current = undefined;
		}
	});
	pi.on("tool_call", () => {
		if (!current?.started) return;
		current.failure = "Unexpected tool call during maintenance.";
		return { block: true, reason: current.failure, terminate: true };
	});

	pi.on("turn_end", (event, ctx) => {
		const op = current;
		if (!op) {
			// The planner reads persisted history, not another handler's provisional projection.
			if (initializing() || ctx.signal?.aborted || event.message.role !== "assistant"
				|| !["stop", "toolUse"].includes(event.message.stopReason)
				|| event.entries.some(entry => entry.type !== "custom" || entry.customType === checkpointType)) return;
			const results = event.toolResultEntryIds;
			const plan = checkPressure(ctx, results[results.length - 1] ?? event.messageEntryId);
			if (!plan) return;
			const id = randomUUID();
			pendingAuto = { id, report: plan.report, committed: plan.committed };
			return { entries: [
				...event.entries, ...plan.edits,
				{ type: "custom" as const, customType: checkpointType,
					data: { id, through: plan.through, epoch: plan.epoch, saved: plan.saved, automatic: true } },
			] };
		}
		if (!op.started || op.failure || op.answerId) return;
		const msg = event.message;
		const branch = ctx.sessionManager.getBranch();
		const start = op.leaf === null ? -1 : branch.findIndex(entry => entry.id === op.leaf);
		const added = branch.slice(start + 1).filter(entry => entry.type !== "model_change"
			&& entry.type !== "thinking_level_change" && !(entry.type === "message" && entry.message.role === "system"));
		const [prompt, answer] = added;
		if (op.session !== ctx.sessionManager.getSessionId() || (op.leaf !== null && start < 0)
			|| added.length !== 2 || prompt?.type !== "custom_message" || prompt.customType !== maintenance
			|| (prompt.details as { id?: string })?.id !== op.id || answer?.id !== event.messageEntryId
			|| answer.type !== "message" || answer.message.role !== "assistant" || msg.role !== "assistant"
			|| msg.stopReason !== "stop" || msg.content.some(block => block.type === "toolCall")
			|| event.context.pendingMessages.length || event.entries.length || event.continue || ctx.signal?.aborted) {
			op.failure = "Unexpected or interrupted maintenance turn. No reset requested.";
			return;
		}
		const text = msg.content.map(block => block.type === "text" ? block.text : "").join("").trim();
		op.answerId = answer.id;
		if (op.kind === "handoff") {
			if (op.summary) {
				if (text !== "OK") op.failure = "Unexpected maintenance response. No reset requested.";
				return;
			}
			try {
				op.draft.set("summary", text, op.input);
				op.summary = summaryFor(op.project, text, op.synced, op.stamp);
			}
			catch (error) { op.failure = String(error); }
			return;
		}
		if (text !== "OK") {
			op.failure = "Unexpected maintenance response. No compression requested.";
			return;
		}
		return { entries: [
			...op.plan.edits,
			{ type: "context_edit" as const, targetId: prompt.id, replacement: null },
			{ type: "context_edit" as const, targetId: answer.id, replacement: null },
			{ type: "custom" as const, customType: checkpointType,
				data: { id: op.id, through: op.plan.through, epoch: op.plan.epoch, saved: op.plan.saved } },
		] };
	});

	pi.on("agent_before_settle", (event, ctx) => {
		const op = current;
		if (op?.kind !== "handoff" || !op.summary || op.failure || op.finishFile) return;
		if (!op.answerId || project() !== op.project || ctx.sessionManager.getLeafId() !== op.answerId || ctx.hasPendingMessages()
			|| event.entries.length || event.continue || event.context.pendingMessages.length || ctx.signal?.aborted) {
			op.failure = "Session changed. Handoff cancelled.";
			return;
		}
		try {
			if (documentStamp(op.project) !== op.stamp || !op.unchanged()) throw new Error("Plans changed. Retry handoff.");
			op.draft.save();
			op.finishFile = op.publish(op.summary);
		}
		catch (error) { op.failure = String(error); return; }
		// With no firstKeptEntryId Pi uses this compaction's own ID (retain none).
		return { entries: [{ type: "compaction" as const, summary: op.summary, details: { id: op.id } }] };
	});
	pi.on("agent_settled", (_, ctx) => {
		verifyAuto(ctx);
		if (current) finish(ctx, current);
	});
	pi.on("session_shutdown", (_, ctx) => {
		pendingAuto = undefined;
		if (current) finish(ctx, current);
	});
	return () => current !== undefined;
}
