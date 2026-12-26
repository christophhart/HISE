import type { ExtensionContext } from "@earendil-works/pi-coding-agent";
import type { AssistantMessage } from "@earendil-works/pi-ai";

export const checkpointType = "hise-compression-v1";
const tailBudget = 30000;
const minimumSaving = 100;

export function resultStub(name: string, id: string) {
	return `[Successful ${name} output archived in session entry ${id}]`;
}

export function argumentStub(id: string) {
	return `[Archived in session entry ${id}]`;
}

// Only the frozen prefix is durable. A reload may retry a pressure check, but
// cannot reopen a frozen prefix. Count growth rather than elapsed wall time.
export function createPressureGuard() {
	let last: { key: string; anchor: string; retryAt: number; warned: boolean } | undefined;

	return (ctx: ExtensionContext, anchor: string) => {
		const usage = ctx.getContextUsage();
		if (!ctx.model || !anchor || usage?.tokens == null || !Number.isFinite(usage.tokens)
			|| !Number.isFinite(usage.contextWindow) || usage.contextWindow <= 0) return;
		const { tokens: used, contextWindow: window } = usage;
		if (used < window * 0.8) return;
		const key = JSON.stringify([ctx.sessionManager.getSessionId(), ctx.model.provider, ctx.model.id, window]);
		const warn = (remaining: number) => {
			if (!last || last.warned || remaining < window * 0.85) return;
			last.warned = true;
			ctx.ui.notify(`Estimated context pressure: ${Math.round(100 * remaining / window)}%. `
				+ "Consider a handoff. Native compaction may still run.", "warning");
		};
		if (last?.key === key && used < last.retryAt) {
			// A sibling branch or a new compaction epoch must not inherit this cooldown.
			for (const entry of ctx.sessionManager.getBranch().reverse()) {
				if (entry.type === "compaction") break;
				if (entry.id === last.anchor) {
					warn(used);
					return;
				}
			}
		}

		const growth = Math.ceil(window * 0.03);
		last = { key, anchor, retryAt: used + growth, warned: false };
		try {
			const plan = planCompression(ctx);
			// A small rewrite invalidates the prompt cache for little headroom.
			if (!plan.through || !plan.edits.length || plan.saved < Math.ceil(window * 0.01)) {
				warn(used);
				return;
			}
			// Keep the full cooldown if a later handler drops the proposal.
			const attempt = last;
			return { ...plan, committed() {
				attempt.retryAt -= plan.saved;
				warn(used - plan.saved);
			} };
		} catch (error) {
			ctx.ui.notify(`Automatic compression skipped: ${String(error)}`, "warning");
		}
	};
}

type Edit = {
	type: "context_edit";
	targetId: string;
	replacement: { content: string | AssistantMessage["content"] } | null;
};

// Deliberately exclude signatures, usage records and result details from estimates.
export function tokens(value: unknown): number {
	return Math.ceil((typeof value === "string" ? value : JSON.stringify(value) ?? "").length / 4);
}

export const bashArchivePrefix = "[Successful bash output archived; recall entryId: ";

export function planCompression(ctx: ExtensionContext) {
	const { entries } = ctx.sessionManager.buildSessionProjection();
	const edits: Edit[] = [];
	let resultSavings = 0;
	let argumentSavings = 0;
	let frozen = -1;
	let frozenId: string | undefined;
	const epoch = entries.find(e => e.sourceEntry.type === "compaction")?.sourceEntry.id;
	for (const entry of ctx.sessionManager.getBranch().reverse()) {
		if (entry.type === "compaction") break;
		if (entry.type !== "custom" || entry.customType !== checkpointType) continue;
		const data = entry.data as { through?: string; epoch?: string } | undefined;
		if (data?.epoch !== epoch) continue;
		frozen = entries.findIndex(e => e.sourceEntry.id === data?.through);
		if (frozen < 0) throw new Error("Cannot locate the frozen compression boundary.");
		frozenId = entries[frozen].sourceEntry.id;
		break;
	}

	let protectedTokens = 0;
	let end = entries.length;
	while (end > frozen + 1 && protectedTokens < tailBudget) {
		for (const msg of entries[--end].messages) {
			if (msg.role === "system") continue;
			if (msg.role === "assistant") {
				for (const block of msg.content) {
					if (block.type === "toolCall") protectedTokens += tokens(block.arguments);
					else protectedTokens += tokens(block.type === "text" ? block.text : block.thinking);
				}
			} else if ("content" in msg) {
				// Provider injection happens after Pi computes the local projection.
				if (msg.role === "toolResult" && msg.toolName === "listen") {
					const audio = (msg.details as { audio?: { seconds: number; clips: unknown[] } })?.audio;
					if (audio && Number.isFinite(audio.seconds) && Array.isArray(audio.clips)) {
						protectedTokens += Math.ceil(audio.seconds * audio.clips.length * 10);
					}
				}
				if (typeof msg.content === "string") protectedTokens += tokens(msg.content);
				else if (Array.isArray(msg.content)) {
					for (const b of msg.content) protectedTokens += b.type === "text" ? tokens(b.text) : 1200;
				}
			} else if ("summary" in msg) protectedTokens += tokens(msg.summary);
		}
	}
	// Never split a parallel tool batch at the protected boundary. Only prune
	// adjacent, complete call/result groups; unexpected layouts stay verbatim.
	let through = frozenId;
	for (let i = frozen + 1; i < end; i++) {
		const entry = entries[i];
		const message = entry.messages[0];
		if (entry.sourceEntry.type !== "message" || message?.role !== "assistant"
			|| message.stopReason !== "toolUse") continue;
		const calls = message.content.filter(block => block.type === "toolCall");
		if (!calls.length || i + calls.length >= end) continue;
		const results = entries.slice(i + 1, i + 1 + calls.length);
		if (!results.every((result, j) => {
			const msg = result.messages[0];
			return result.sourceEntry.type === "message" && msg?.role === "toolResult"
				&& msg.toolCallId === calls[j].id && msg.toolName === calls[j].name;
		})) continue;
		through = results[results.length - 1].sourceEntry.id;
		let callIndex = 0;
		let changed = false;
		const content = message.content.map(block => {
			if (block.type !== "toolCall") return block;
			const result = results[callIndex++];
			const msg = result.messages[0];
			if (msg.role !== "toolResult" || msg.isError) return block;
			// Proactive bash previews can exceed minimumSaving. Keep the original recall ID.
			if (block.name === "bash" && msg.content[0]?.type === "text"
				&& msg.content[0].text.startsWith(bashArchivePrefix)) return block;
			const id = result.sourceEntry.id;
			if (["read", "bash", "ffgrep", "fffind", "grep", "find", "ls", "edit", "write"].includes(block.name)
				&& msg.content.every(b => b.type === "text")) {
				const stub = resultStub(block.name, id);
				const size = msg.content.reduce((n, b) => n + (b.type === "text" ? tokens(b.text) : 0), 0);
				if (size - tokens(stub) >= minimumSaving) {
					edits.push({ type: "context_edit", targetId: id, replacement: { content: stub } });
					resultSavings += size - tokens(stub);
				}
			}
			if (block.name !== "edit" && block.name !== "write") return block;
			const args = { ...block.arguments };
			const note = argumentStub(entry.sourceEntry.id);
			if (block.name === "write" && typeof args.content === "string") args.content = note;
			else if (block.name === "edit" && Array.isArray(args.edits)) {
				args.edits = [{ oldText: note, newText: `[${args.edits.length} edits applied]` }];
			} else return block;
			const saved = tokens(block.arguments) - tokens(args);
			if (saved < minimumSaving) return block;
			argumentSavings += saved;
			changed = true;
			// Codex prefers rawArguments when present. Do not replay the old JSON.
			return { ...block, arguments: args, rawArguments: JSON.stringify(args) };
		});
		if (changed) edits.push({ type: "context_edit", targetId: entry.sourceEntry.id, replacement: { content } });
		i += calls.length;
	}
	const usage = ctx.getContextUsage();
	const saved = resultSavings + argumentSavings;
	const before = usage?.tokens;
	const estimate = before == null ? "Current usage unknown" :
		`Context: ${before} / ${usage?.contextWindow} -> ~${Math.max(0, before - saved)}`;
	const report = [estimate, `Estimated savings: ${saved} tokens across ${edits.length} entries`,
		`Results: ${resultSavings} | Arguments: ${argumentSavings}`,
		`Protected tail: ~${protectedTokens} | Frozen through: ${frozenId ?? "none"}`].join("\n");
	return { edits, through, frozenId, epoch, saved, report };
}
