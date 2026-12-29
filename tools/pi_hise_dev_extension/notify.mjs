// Manual Windows receiver. No startup task, LAN listener or Pi session needed.
import { createServer } from "node:http";
import { mkdirSync, writeFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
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

function start() {
	if (process.platform !== "win32") throw new Error("Run the receiver on the Windows workstation.");
	let key = readKey();
	if (!key) {
		mkdirSync(dirname(keyPath), { recursive: true, mode: 0o700 });
		key = randomBytes(32);
		writeFileSync(keyPath, key, { flag: "wx", mode: 0o600 });
		console.log(`Created ${keyPath}. Copy once to each trusted Mac as described in README.md.`);
	}
	const server = receiver(key, data => {
		sendWindowsToast(data, true, () => console.error("Windows toast failed."));
		console.log(`${new Date().toLocaleTimeString()} Remote notification received.`);
	});
	server.on("error", error => {
		console.error(`Cannot listen on ${address.host}:${address.port}: ${error.message}`);
		process.exitCode = 1;
	});
	server.listen(address, () => console.log(`HISE notifications on ${address.host}:${address.port}. Ctrl+C to stop.`));
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) start();
