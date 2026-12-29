import { spawn } from "node:child_process";
import { createCipheriv, createDecipheriv, randomBytes } from "node:crypto";
import { lstatSync, readFileSync } from "node:fs";
import { request } from "node:http";
import { homedir, hostname } from "node:os";
import { basename, join } from "node:path";

export const address = { host: "127.0.0.1", port: 41874 };
export const keyPath = join(homedir(), ".pi", "hise-notify.key");
export type Notice = { title: string; project: string; summary: string };
export type Payload = { lines: string[]; folder: string; machine: string; time: number };

export function readKey(path = keyPath) {
	const stat = lstatSync(path, { throwIfNoEntry: false });
	if (!stat) return;
	if (!stat.isFile() || stat.size !== 32 || (process.platform !== "win32" && (stat.mode & 0o077))) {
		throw new Error("Expected a private 32-byte notification key.");
	}
	return readFileSync(path);
}

export function payload(notice: Notice, cwd: string): Payload {
	const machine = process.env.HISE_NOTIFY_HOST || hostname().split(".")[0];
	const lines = [notice.title, `${notice.project} on ${machine}`, notice.summary]
		.map(line => line.replace(/[\x00-\x1f\x7f-\x9f]/g, " ").trim().slice(0, 180));
	return { lines, folder: basename(cwd), machine, time: Date.now() };
}

export function sendWindowsToast(data: Payload, remote: boolean, failed: () => void) {
	const script = readFileSync(new URL("./zedToast.ps1", import.meta.url), "utf8");
	const exe = join(process.env.SystemRoot || "C:\\Windows", "System32", "WindowsPowerShell", "v1.0", "powershell.exe");
	// Never interpolate remote strings into PowerShell, paths or commands.
	const child = spawn(exe, ["-NoLogo", "-NoProfile", "-NonInteractive", "-Command", script], {
		windowsHide: true, stdio: "ignore",
		env: { ...process.env, HISE_TOAST_LINES: JSON.stringify(data.lines), HISE_TOAST_FOLDER: data.folder,
			HISE_TOAST_REMOTE: remote ? data.machine : "" },
	});
	child.once("error", failed);
	child.once("exit", code => { if (code) failed(); });
	child.unref();
	return child;
}

// The SSH forward may be down or occupied by a different service. Send neither
// a reusable credential nor plaintext project details to the loopback port.
export function forwardNotice(data: Payload, key: Buffer, done: (status: number) => void) {
	const nonce = randomBytes(12);
	const cipher = createCipheriv("aes-256-gcm", key, nonce);
	const body = Buffer.concat([nonce, cipher.update(JSON.stringify(data)), cipher.final(), cipher.getAuthTag()]);
	const req = request({ ...address, method: "POST", path: "/notify", agent: false,
		headers: { "Content-Type": "application/octet-stream", "Content-Length": body.length } });
	let finished = false;
	const finish = (status: number) => {
		if (finished) return;
		finished = true;
		clearTimeout(timer);
		req.destroy();
		done(status);
	};
	const timer = setTimeout(() => finish(0), 3000);
	req.once("error", () => finish(0));
	req.once("response", response => finish(response.statusCode ?? 0));
	req.end(body);
}

export function decodeNotice(body: Buffer, key: Buffer): Payload {
	const cipher = createDecipheriv("aes-256-gcm", key, body.subarray(0, 12));
	cipher.setAuthTag(body.subarray(-16));
	const data = JSON.parse(Buffer.concat([cipher.update(body.subarray(12, -16)), cipher.final()]).toString());
	if (!Number.isSafeInteger(data?.time) || Math.abs(Date.now() - data.time) > 60000
		|| !Array.isArray(data.lines) || data.lines.length !== 3
		|| !data.lines.every((s: unknown) => typeof s === "string" && s.length <= 180 && !/[\x00-\x1f\x7f-\x9f]/.test(s))
		|| typeof data.machine !== "string" || !/^[a-zA-Z0-9_-]{1,63}$/.test(data.machine)
		|| typeof data.folder !== "string" || !data.folder || data.folder.length > 255 || /[\x00-\x1f/\\]/.test(data.folder)) {
		throw new Error("Invalid or expired notification.");
	}
	return data;
}
