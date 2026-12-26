import { open, type FileHandle } from "node:fs/promises";

const maxSeconds = 120;
const maxInputBytes = 128 * 1024 * 1024;
const maxOutputBytes = 48 * 1024 * 1024;
const maxClips = 32;

async function readAt(file: FileHandle, position: number, size: number): Promise<Buffer> {
	const buffer = Buffer.allocUnsafe(size);
	let offset = 0;
	while (offset < size) {
		const { bytesRead } = await file.read(buffer, offset, size - offset, position + offset);
		if (!bytesRead) throw new Error("Unexpected end of WAV file.");
		offset += bytesRead;
	}
	return buffer;
}

function parseFormat(fmt: Buffer, size: number) {
	if (size < 16) throw new Error("Truncated WAV format chunk.");
	let tag = fmt.readUInt16LE(0);
	const count = fmt.readUInt16LE(2);
	const rate = fmt.readUInt32LE(4);
	const stride = fmt.readUInt16LE(12);
	const bits = fmt.readUInt16LE(14);
	let validBits = bits;
	if (tag === 0xfffe) {
		if (size < 40 || fmt.readUInt16LE(16) < 22 || 18 + fmt.readUInt16LE(16) > size)
			throw new Error("Invalid extensible WAV format chunk.");
		if (fmt.toString("hex", 28, 40) !== "00001000800000aa00389b71")
			throw new Error("Unsupported extensible WAV subformat.");
		tag = fmt.readUInt32LE(24);
		validBits = fmt.readUInt16LE(18) || bits;
	}
	const floating = tag === 3;
	if (!(tag === 1 && [16, 24, 32].includes(bits)) && !(floating && [32, 64].includes(bits)))
		throw new Error("Expected 16/24/32-bit PCM or 32/64-bit IEEE float WAV.");
	if (!count || !rate || stride !== count * bits / 8 || fmt.readUInt32LE(8) !== rate * stride ||
		validBits > bits || (floating && validBits !== bits))
		throw new Error("Invalid WAV channel count, sample rate, byte rate, alignment or bit depth.");
	return { count, rate, stride, bits, validBits, floating };
}

async function readHeader(file: FileHandle) {
	const stat = await file.stat();
	if (!stat.isFile()) throw new Error("Expected a regular WAV file.");
	const header = await readAt(file, 0, 12);
	if (header.toString("latin1", 0, 4) !== "RIFF" || header.toString("latin1", 8) !== "WAVE")
		throw new Error("Expected a little-endian RIFF/WAVE file.");
	const end = header.readUInt32LE(4) + 8;
	if (end > stat.size) throw new Error("Truncated RIFF/WAVE file.");
	let format: ReturnType<typeof parseFormat> | undefined;
	let data: { position: number; size: number } | undefined;
	let chunks = 0;
	for (let offset = 12; offset + 8 <= end; ) {
		if (++chunks > 4096) throw new Error("Too many WAV chunks (limit 4096).");
		const chunk = await readAt(file, offset, 8);
		const id = chunk.toString("latin1", 0, 4);
		const size = chunk.readUInt32LE(4);
		const position = offset + 8;
		if (position + size > end) throw new Error("WAV chunk exceeds RIFF bounds.");
		if (id === "fmt ") {
			if (format) throw new Error("Duplicate WAV format chunk.");
			format = parseFormat(await readAt(file, position, Math.min(40, size)), size);
		} else if (id === "data") {
			if (data) throw new Error("Duplicate WAV data chunk.");
			data = { position, size };
		}
		if (format && data) {
			if (!data.size || data.size % format.stride) throw new Error("Empty or incomplete WAV frames.");
			return { ...format, position: data.position, frames: data.size / format.stride };
		}
		offset = position + size + (size & 1);
	}
	throw new Error("Missing WAV format or data chunk.");
}

function toFrames(text: string, rate: number, name: string): number {
	const match = /^(\d+(?:\.\d+)?|\.\d+)\s*(ms|s|samples?)$/i.exec(text.trim());
	if (!match) throw new Error(`Invalid ${name}. Use a nonnegative time such as 250ms, 1.5s or 1024 samples.`);
	const value = Number(match[1]);
	const unit = match[2].toLowerCase();
	const frames = unit === "ms" ? value * rate / 1000 : unit === "s" ? value * rate : value;
	if (name === "duration" && frames > rate * maxSeconds)
		throw new Error(`Specify a duration of at most ${maxSeconds}s.`);
	const rounded = unit.startsWith("sample") ? frames : Math.round(frames);
	if (!Number.isSafeInteger(rounded)) throw new Error(`Invalid ${name}: sample counts must be safe integers.`);
	return rounded;
}

type Selection = { label: string; index: number; mix?: 1 | -1 };

function selectChannels(count: number, channels?: string): Selection[] {
	if (channels === undefined) {
		if (count > 2) throw new Error(`WAV has ${count} channels. Select channels explicitly, e.g. 1,3.`);
		if (count === 1) return [{ label: "Mono", index: 0 }];
		channels = "LR";
	}
	const spec = channels.trim().toUpperCase();
	if (/^(L|R|M|S|LR|MS)$/.test(spec)) {
		if (count === 1) {
			if (spec === "L" || spec === "M") return [{ label: "Mono", index: 0 }];
			throw new Error("Mono WAV has no right or side channel. Select 1 or omit channels.");
		}
		return [...spec].map((label): Selection => {
			if (label === "M" || label === "S") return { label, index: 0, mix: label === "M" ? 1 : -1 };
			return { label, index: label === "L" ? 0 : 1 };
		});
	}
	const parts = spec.split(",", maxClips + 1);
	if (parts.length > maxClips) throw new Error(`Select at most ${maxClips} channels.`);
	const seen = new Set<number>();
	return parts.map(part => {
		const number = Number(part);
		if (!/^\d+$/.test(part.trim()) || number < 1 || number > count)
			throw new Error(`Use L, R, M, S, LR, MS or comma-separated channel numbers from 1 to ${count}.`);
		if (seen.has(number)) throw new Error(`Duplicate channel ${number}.`);
		seen.add(number);
		return { label: `Channel ${number}`, index: number - 1 };
	});
}

function monoWav(rate: number, frames: number): Buffer {
	const wav = Buffer.allocUnsafe(44 + frames * 2);
	wav.write("RIFF", 0);
	wav.writeUInt32LE(wav.length - 8, 4);
	wav.write("WAVEfmt ", 8);
	wav.writeUInt32LE(16, 16);
	wav.writeUInt16LE(1, 20);
	wav.writeUInt16LE(1, 22);
	wav.writeUInt32LE(rate, 24);
	wav.writeUInt32LE(rate * 2, 28);
	wav.writeUInt16LE(2, 32);
	wav.writeUInt16LE(16, 34);
	wav.write("data", 36);
	wav.writeUInt32LE(frames * 2, 40);
	return wav;
}

export async function extractWav(path: string, start?: string, duration?: string, channels?: string): Promise<{
	metadata: string; clips: { label: string; wav: Buffer }[]; seconds: number;
}> {
	const file = await open(path, "r");
	try {
		const { count, rate, stride, bits, validBits, floating, position, frames } = await readHeader(file);
		const first = start === undefined ? 0 : toFrames(start, rate, "start");
		if (first >= frames) throw new Error(`Start must be before the end of the WAV (${frames} frames).`);
		const length = duration === undefined ? frames - first : toFrames(duration, rate, "duration");
		if (length > maxSeconds * rate) throw new Error(`Region exceeds ${maxSeconds}s. Specify a shorter duration.`);
		if (!length) throw new Error("Duration must cover at least one sample frame.");
		if (length > frames - first) throw new Error(`Duration exceeds the remaining ${frames - first} frames.`);
		const selected = selectChannels(count, channels);
		if (length * stride > maxInputBytes || (44 + length * 2) * selected.length > maxOutputBytes)
			throw new Error("Region exceeds 128 MiB input or 48 MiB output. Shorten duration or select fewer channels.");
		const data = await readAt(file, position + first * stride, length * stride);
		const width = bits / 8;
		// Extensible PCM valid bits are left-aligned in the container.
		const scale = 2 ** (1 - bits);
		const sample = (offset: number) => floating
			? (bits === 32 ? data.readFloatLE(offset) : data.readDoubleLE(offset))
			: data.readIntLE(offset, width) * scale;
		const value = (offset: number, channel: Selection) => channel.mix
			? sample(offset) * 0.5 + channel.mix * sample(offset + width) * 0.5
			: sample(offset + channel.index * width);

		// Only float input can exceed full scale. Use one attenuation for the entire selection.
		let peak = 1;
		if (floating) {
			for (const channel of selected) {
				for (let offset = 0; offset < data.length; offset += stride) {
					const v = value(offset, channel);
					if (!Number.isFinite(v)) throw new Error(`Non-finite WAV sample at frame ${first + offset / stride}.`);
					peak = Math.max(peak, Math.abs(v));
				}
			}
		}
		const clips = selected.map(channel => {
			const wav = monoWav(rate, length);
			for (let i = 0; i < length; ++i) {
				const pcm = Math.round(value(i * stride, channel) / peak * 32768);
				wav.writeInt16LE(Math.min(32767, Math.max(-32768, pcm)), 44 + i * 2);
			}
			return { label: channel.label, wav };
		});
		const ms = (n: number) => (n * 1000 / rate).toFixed(6).replace(/\.?0+$/, "");
		const depth = validBits === bits ? `${bits}-bit` : `${validBits}-bit in ${bits}-bit`;
		const metadata = [
			`WAV: ${rate} Hz, ${depth} ${floating ? "float" : "PCM"}, ${count} channel(s), ${frames} frames.`,
			`Region [${first}, ${first + length}) sample frames, [${ms(first)}, ${ms(first + length)}) ms; ` +
				`duration ${length} samples (${ms(length)} ms).`,
			`Mono PCM16 clips: ${clips.map(clip => clip.label).join(", ")}.`,
			...(peak > 1 ? [`Selected peak ${peak}; shared gain ${1 / peak} to avoid clipping.`] : []),
		].join("\n");
		return { metadata, clips, seconds: length / rate };
	} finally {
		await file.close();
	}
}
