// Manual Windows receiver. No startup task, LAN listener or Pi session needed.
import { createServer } from "node:http";
import { spawn } from "node:child_process";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { randomBytes } from "node:crypto";
import { address, decodeNotice, keyPath, readKey, sendWindowsToast } from "./src/notificationTransport.ts";

export function receiver(key, display) {
	const recent = new Map();
	const server = createServer({ headersTimeout: 5000, requestTimeout: 5000 }, async (req, res) => {
		const end = status => res.writeHead(status, { Connection: "close" }).end();
		if (req.method !== "POST" || req.url !== "/notify" || req.headers.origin
			|| req.headers["content-type"] !== "application/octet-stream") return end(400);
		const size = Number(req.headers["content-length"]);
		if (!Number.isInteger(size) || size < 29 || size > 4096) return end(413);
		let data;
		try {
			const chunks = [];
			for await (const chunk of req) chunks.push(chunk);
			const body = Buffer.concat(chunks);
			data = decodeNotice(body, key);
			const id = body.subarray(0, 12).toString("hex");
			const now = Date.now();
			for (const [nonce, time] of recent) if (now - time > 120000) recent.delete(nonce);
			if (recent.has(id)) return end(409);
			if (recent.size >= 12) return end(429);
			recent.set(id, now);
		} catch { return end(403); }
		try {
			display(data);
			end(204);
		} catch { end(500); }
	});
	server.maxConnections = 16;
	server.setTimeout(5000, socket => socket.destroy());
	return server;
}

const hostsPath = join(dirname(keyPath), "hise-notify.json");

export function destinations(path = hostsPath) {
	if (!existsSync(path)) return [];
	const config = JSON.parse(readFileSync(path, "utf8"));
	if (!config || typeof config !== "object" || Array.isArray(config)) throw new Error(`Expected host map in ${path}`);
	const seen = new Set();
	const machines = new Set();
	return Object.entries(config).map(([label, entry]) => {
		const target = typeof entry === "string" ? entry : entry?.target;
		if (!/^[\w-]{1,63}$/.test(label) || typeof target !== "string"
			|| !/^(?:[\w][\w.-]*@)?[\w][\w.-]*$/.test(target) || seen.has(target.toLowerCase())) {
			throw new Error(`Expected unique SSH destinations (host or user@host) in ${path}`);
		}
		seen.add(target.toLowerCase());
		const machine = entry.machine ?? target.split("@").pop().split(".")[0];
		if (typeof machine !== "string" || !/^[\w-]{1,63}$/.test(machine) || machines.has(machine.toLowerCase())) {
			throw new Error(`Expected unique short machine names in ${path}`);
		}
		machines.add(machine.toLowerCase());
		return [label, target, machine.toLowerCase()];
	});
}

export function tunnel(label, target, launch = spawn) {
	// Use the same Windows agent as Zed, even when just runs from Git Bash.
	const ssh = join(process.env.SystemRoot || "C:\\Windows", "System32", "OpenSSH", "ssh.exe");
	const endpoint = `${address.host}:${address.port}`;
	let child, retry;
	let stopped = false;
	let delay = 5000;
	function connect() {
		if (stopped) return;
		const started = Date.now();
		console.log(`${label}: starting notification tunnel.`);
		child = launch(ssh, ["-N", "-T", "-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=yes",
			"-o", "ExitOnForwardFailure=yes", "-o", "ConnectTimeout=8", "-o", "ServerAliveInterval=15",
			"-o", "ServerAliveCountMax=3", "-R", `${endpoint}:${endpoint}`, target],
			{ windowsHide: true, stdio: ["ignore", "ignore", "pipe"] });
		child.stderr?.on("data", chunk => {
			if (!stopped) console.error(`${label}: ${chunk.toString().trim()}`);
		});
		child.once("error", error => { if (!stopped) console.error(`${label}: ${error.message}`); });
		child.once("close", () => {
			child = undefined;
			if (stopped) return;
			if (Date.now() - started >= 60000) delay = 5000;
			console.warn(`${label}: tunnel closed. Retrying in ${delay / 1000}s.`);
			retry = setTimeout(connect, delay);
			delay = Math.min(delay * 2, 60000);
		});
	}
	connect();
	return () => {
		stopped = true;
		clearTimeout(retry);
		child?.kill();
	};
}

function start() {
	if (process.platform !== "win32") throw new Error("Run the receiver on the Windows workstation.");
	const hosts = destinations();
	let key = readKey();
	if (!key) {
		mkdirSync(dirname(keyPath), { recursive: true, mode: 0o700 });
		key = randomBytes(32);
		writeFileSync(keyPath, key, { flag: "wx", mode: 0o600 });
		console.log(`Created ${keyPath}. Copy once to each trusted Mac as described in README.md.`);
	}
	const server = receiver(key, data => {
		// Zed prefixes remote window titles with its nickname, not the Mac's hostname.
		const host = hosts.find(([, , machine]) => machine === data.machine.toLowerCase());
		if (host) data.machine = host[0];
		sendWindowsToast(data, true, () => console.error("Windows toast failed."));
		console.log(`${new Date().toLocaleTimeString()} Remote notification received.`);
	});
	server.on("error", error => {
		console.error(`Cannot listen on ${address.host}:${address.port}: ${error.message}`);
		process.exitCode = 1;
	});
	server.listen(address, () => {
		console.log(`HISE notifications on ${address.host}:${address.port}. Ctrl+C to stop.`);
		if (!hosts.length) console.log(`Receiver only. Configure SSH destinations in ${hostsPath}.`);
		const stops = hosts.map(([label, target]) => tunnel(label, target));
		function stop() {
			for (const close of stops) close();
			server.close();
			server.closeAllConnections();
		}
		process.once("SIGINT", stop);
		process.once("SIGTERM", stop);
		process.once("SIGHUP", stop);
	});
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) start();
