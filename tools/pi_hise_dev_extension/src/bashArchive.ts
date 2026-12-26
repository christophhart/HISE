import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { closeSync, constants, fstatSync, lstatSync, openSync, readSync } from "node:fs";
import { tmpdir } from "node:os";
import { basename, dirname, join } from "node:path";
import { bashArchivePrefix, tokens } from "./compression";

const archiveType = "hise-bash-v1";
const maxBytes = 2 * 1024 * 1024;

type Archive = {
	callId: string;
	text: string;
	partial: boolean;
	path?: string;
};

// Only snapshot Pi's own spill file at tool completion. Never follow a path
// printed by the command, reopen a saved reference at recall, or delete Pi's file.
function snapshot(path: string, expectedBytes?: number) {
	const dir = dirname(path);
	if (path !== join(tmpdir(), basename(dir), basename(path))
		|| !new RegExp(`^pi-output-${process.pid}-[a-zA-Z0-9]{6}$`).test(basename(dir))
		|| !/^pi-bash-[0-9a-f]{16}\.log$/.test(basename(path))) return;
	try {
		const parent = lstatSync(dir);
		if (!parent.isDirectory() || (process.getuid && parent.uid !== process.getuid())) return;
		const before = lstatSync(path);
		if (!before.isFile() || before.nlink !== 1 || before.size > maxBytes || !before.size
			|| (process.getuid && before.uid !== process.getuid())
			|| (expectedBytes != null && before.size !== expectedBytes)) return;
		const fd = openSync(path, constants.O_RDONLY | constants.O_NOFOLLOW | constants.O_NONBLOCK);
		try {
			const file = fstatSync(fd);
			if (!file.isFile() || file.dev !== before.dev || file.ino !== before.ino || file.size !== before.size) return;
			const buffer = Buffer.alloc(file.size);
			let offset = 0;
			while (offset < buffer.length) {
				const n = readSync(fd, buffer, offset, buffer.length - offset, offset);
				if (!n) return;
				offset += n;
			}
			const after = fstatSync(fd);
			if (after.size !== file.size || after.mtimeMs !== file.mtimeMs) return;
			return new TextDecoder("utf-8", { fatal: true, ignoreBOM: true }).decode(buffer);
		} finally {
			closeSync(fd);
		}
	} catch {
		// Missing, unreadable or non-UTF8 output: preserve exactly what Pi returned.
		return;
	}
}

function preview(id: string, { text, partial, path }: Archive) {
	let lines = text.endsWith("\n") ? 0 : 1;
	for (let i = 0; i < text.length; i++) if (text[i] === "\n") lines++;
	const end = text.length - (text.endsWith("\n") ? 1 : 0);
	let start = Math.max(0, end - 800);
	if (start && (text.codePointAt(start - 1) ?? 0) > 0xffff) start++;
	const tail = text.slice(start, end).split("\n").slice(-5).join("\n");
	const note = partial ? `; partial (Pi excerpt only)${path ? `; temporary file: ${path}` : ""}` : "";
	return `${bashArchivePrefix}${id}; ~${tokens(text)} tokens, ${lines} lines${note}]\n${tail}`;
}

export function registerBashArchive(pi: ExtensionAPI) {
	pi.on("tool_result", (event, ctx) => {
		if (event.toolName !== "bash" || event.parentToolCallId != null || event.isError
			|| event.content.length !== 1 || event.content[0].type !== "text") return;
		const output = event.content[0].text;
		if (output.startsWith(bashArchivePrefix)) return;
		const details = event.details as {
			truncation?: { truncated: boolean; totalBytes?: number }; fullOutputPath?: string; fullOutputError?: string;
		} | undefined;
		const path = details?.fullOutputPath;
		const truncated = !!(details?.truncation?.truncated || path || details?.fullOutputError);
		const bytes = details?.truncation?.totalBytes;
		const full = truncated && path ? snapshot(path, bytes) : undefined;
		const text = full ?? output;
		const partial = truncated && full === undefined;
		if (tokens(text) < 1200 && !(partial && bytes && Math.ceil(bytes / 4) >= 1200)) return;
		const data: Archive = { callId: event.toolCallId, text, partial, path: partial ? path : undefined };
		// appendEntry is synchronous and returns void. Verify the actual session
		// entry before replacing content; never leave a dangling recall pointer.
		try {
			const previous = ctx.sessionManager.getLeafId();
			pi.appendEntry(archiveType, data);
			const leaf = ctx.sessionManager.getLeafEntry();
			if (leaf?.type !== "custom" || leaf.customType !== archiveType || leaf.id === previous) return;
			const saved = leaf.data as Archive;
			if (saved.callId !== data.callId || saved.text !== text) return;
			return { content: [{ type: "text" as const, text: preview(leaf.id, data) }] };
		} catch {
			return;
		}
	});
}

// Parallel results are committed in assistant order, not necessarily in the
// order of appendEntry. A fork may include the archive but not its result.
export function bashArchive(branch: ReturnType<ExtensionContext["sessionManager"]["getBranch"]>, id: string) {
	const index = branch.findIndex(entry => entry.id === id);
	const source = branch[index];
	if (source?.type !== "custom" || source.customType !== archiveType) return;
	const data = source.data as Archive;
	if (!data || typeof data.text !== "string" || typeof data.callId !== "string") return;
	const result = branch.find((entry, i) => i > index && entry.type === "message"
		&& entry.message.role === "toolResult" && entry.message.toolCallId === data.callId);
	if (result?.type !== "message" || branch.some(e => e.type === "context_edit" && e.targetId === result.id)) return;
	const msg = result.message;
	if (msg.role !== "toolResult" || msg.toolName !== "bash" || msg.isError || msg.content.length !== 1
		|| msg.content[0].type !== "text" || msg.content[0].text !== preview(id, data)) return;
	return data;
}
