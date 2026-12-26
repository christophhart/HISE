import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { createHash, randomUUID } from "node:crypto";
import { lstat, readFile, rename, rm, writeFile } from "node:fs/promises";
import { resolve, join } from "node:path";
import { promisify } from "node:util";
import { gzip, gunzip } from "node:zlib";
import { Type } from "typebox";
import { plainDirectory } from "./storage";
import { extractWav } from "./wav";

const pack = promisify(gzip);
const unpack = promisify(gunzip);
const cacheDir = ".pi/hise-state/audio";
const digest = (data: Buffer) => createHash("sha256").update(data).digest("hex");
// Responses limits include preceding tool results. Reserve room below the 64 MiB total
// and keep each base64 data URL below 50 MiB, including its prefix.
const batchLimit = 60 * 1024 * 1024;
const clipLimit = 37 * 1024 * 1024;
const unsupported = "Metadata only. No audio supplied. Use GPT-6.3 Astra on OpenAI or Codex for audio analysis.";
type Clip = { hash: string; label: string; bytes: number };
type Snapshot = { clips: Clip[]; seconds: number };
type Output = { type: string; call_id?: string; output?: unknown };

function supportsAudio(ctx: ExtensionContext) {
	return ctx.model?.id === "gpt-6.3-astra" && ["openai", "openai-codex"].includes(ctx.model.provider);
}

async function store(root: string, label: string, wav: Buffer): Promise<Clip> {
	const hash = digest(wav);
	const path = join(plainDirectory(root, cacheDir, true), `${hash}.wav.gz`);
	const temp = `${path}.${randomUUID()}`;
	const compressed = await pack(wav);
	await writeFile(temp, compressed, { flag: "wx", mode: 0o600 });
	try { await rename(temp, path); }
	finally { await rm(temp, { force: true }); }
	return { hash, label, bytes: wav.length };
}

async function load(root: string, clip: Clip) {
	if (!/^[a-f0-9]{64}$/.test(clip.hash)) throw new Error("Invalid audio reference");
	const path = join(plainDirectory(root, cacheDir), `${clip.hash}.wav.gz`);
	const stat = await lstat(path);
	if (!stat.isFile() || stat.nlink !== 1 || stat.size > clipLimit + 65536) throw new Error("Invalid audio file");
	const wav = await unpack(await readFile(path), { maxOutputLength: clip.bytes });
	if (wav.length !== clip.bytes || digest(wav) !== clip.hash) throw new Error("Invalid audio contents");
	return `data:audio/wav;base64,${wav.toString("base64")}`;
}

// Only enrich actual listen results present in this request, not arbitrary text or
// historical entries removed by compaction. Never re-read the mutable source file.
async function attach(ctx: ExtensionContext, input: Output[]) {
	const snapshots = new Map<string, Snapshot>();
	for (const entry of ctx.sessionManager.getBranch()) {
		if (entry.type !== "message" || entry.message.role !== "toolResult") continue;
		const msg = entry.message;
		if (msg.toolName !== "listen" || msg.isError) continue;
		const saved = (msg.details as { audio?: Snapshot } | undefined)?.audio;
		if (saved?.clips?.length) snapshots.set(msg.toolCallId.split("|")[0], saved);
	}
	if (!snapshots.size) return;
	let remaining = batchLimit;
	const result = input.slice();
	for (let i = input.length - 1; i >= 0; --i) {
		const item = input[i];
		if (item.type !== "function_call_output" || !item.call_id) continue;
		const audio = snapshots.get(item.call_id);
		if (!audio || typeof item.output !== "string") continue;
		const omit = (reason: string) => { result[i] = { ...item, output: `${item.output}\n${reason}` }; };
		if (!supportsAudio(ctx)) { omit(unsupported); continue; }
		try {
			const bytes = audio.clips.reduce((total, c) => total + c.bytes, 0);
			if (bytes > remaining || !audio.clips.every(c =>
				Number.isSafeInteger(c.bytes) && c.bytes > 0 && c.bytes <= clipLimit)) {
				omit("Metadata only. Audio omitted to fit request limits; listen to a shorter region.");
				continue;
			}
			const output: unknown[] = [{ type: "input_text", text: item.output }];
			for (const clip of audio.clips) {
				output.push({ type: "input_text", text: clip.label },
					{ type: "input_audio", audio_url: await load(ctx.cwd, clip) });
			}
			result[i] = { ...item, output };
			remaining -= bytes;
		} catch {
			omit("Metadata only. Cached recording missing or invalid. Use listen again for the current file.");
		}
	}
	return result;
}

export function registerListen(pi: ExtensionAPI) {
	pi.registerTool({
		name: "listen", label: "Listen",
		description: "Hear a WAV recording (up to 120s) with GPT-6.3 Astra. Sends audio to the provider. "
			+ "Specify start/duration as 200ms, 1.5s or 4096samples. Mono or stereo LR by default. "
			+ "Choose LR, MS, L, R, M, S or comma-separated 1-based channel numbers for multichannel audio.",
		parameters: Type.Object({ path: Type.String({ minLength: 1 }), start: Type.Optional(Type.String()),
			duration: Type.Optional(Type.String()), channels: Type.Optional(Type.String()) }),
		async execute(_id, args, signal, _update, ctx) {
			if (!ctx.isProjectTrusted()) throw new Error("Listening requires a trusted workspace.");
			const { metadata, clips, seconds } = await extractWav(resolve(ctx.cwd, args.path),
				args.start, args.duration, args.channels);
			const text = `${args.path}\n${metadata}`;
			if (!supportsAudio(ctx)) return { content: [{ type: "text" as const, text: `${text}\n${unsupported}` }], details: {} };
			if (clips.some(c => c.wav.length > clipLimit) || clips.reduce((n, c) => n + c.wav.length, 0) > batchLimit) {
				throw new Error("Audio exceeds inline limit. Choose fewer channels or a shorter region.");
			}
			const audio: Snapshot = { seconds, clips: [] };
			for (const clip of clips) {
				if (signal?.aborted) throw new Error("Listen cancelled.");
				audio.clips.push(await store(ctx.cwd, clip.label, clip.wav));
			}
			return { content: [{ type: "text" as const, text }], details: { audio } };
		},
	});
	pi.on("before_provider_request", async (event, ctx) => {
		const body = event.payload as { input?: Output[] };
		if (!ctx.isProjectTrusted() || !Array.isArray(body?.input)
			|| !body.input.some(item => item.type === "function_call_output")) return;
		const input = await attach(ctx, body.input);
		if (input) return { ...body, input };
	});
}
