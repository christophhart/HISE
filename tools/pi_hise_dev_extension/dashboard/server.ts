import { createServer } from "node:http";
import { readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { randomUUID } from "node:crypto";
import open from "open";
import { snapshot } from "./snapshot";

const base = import.meta.dirname;
const args = process.argv.slice(2);
const index = args.indexOf("--root");
const root = resolve(index < 0 ? join(base, "../../..") : args[index + 1]);
const host = "127.0.0.1:41873";
const origin = `http://${host}`;
const marker = "hise-dashboard-v1";
const html = readFileSync(join(base, "dist/index.html"));
let cache: { input: string; version: string; value: ReturnType<typeof snapshot> } | undefined;
let lastUse = Date.now();
const server = createServer(async (req, res) => {
	res.setHeader("Cache-Control", "no-store");
	res.setHeader("X-Content-Type-Options", "nosniff");
	res.setHeader("Content-Security-Policy", "default-src 'self'; style-src 'self' 'unsafe-inline'; " +
		"img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'; object-src 'none'");
	if (req.headers.host !== host) return res.writeHead(403).end();
	const path = req.url ?? "";
	if (req.method === "GET") {
		if (path === "/health") return res.end(marker);
		if (path === "/") return res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" }).end(html);
		if (/^\/assets\/[\w.-]+\.(js|css)$/.test(path)) {
			try {
				const file = readFileSync(join(base, "dist", path));
				return res.writeHead(200, { "Content-Type": path.endsWith("js") ? "text/javascript" : "text/css" }).end(file);
			} catch { return res.writeHead(404).end(); }
		}
	}
	// Never expose a filesystem GET route or accept cross-origin requests for local data.
	if (req.method !== "POST" || path !== "/snapshot" || req.headers.origin !== origin ||
		req.headers["content-type"] !== "application/json") return res.writeHead(403).end();
	try {
		let body = "";
		req.setEncoding("utf8");
		for await (const chunk of req) {
			body += chunk;
			if (body.length > 8192) return res.writeHead(413).end();
		}
		lastUse = Date.now();
		const { input, version } = JSON.parse(body);
		if (!cache || cache.input !== input || cache.value.changed()) {
			cache = { input, version: randomUUID(), value: snapshot(input) };
		}
		if (cache.version === version) return res.writeHead(204).end();
		res.writeHead(200, { "Content-Type": "application/json" });
		res.end(JSON.stringify({ version: cache.version, data: cache.value.data }));
	} catch (error) {
		res.writeHead(400).end(error instanceof Error ? error.message : "Unable to read repository");
	}
});

async function launch() {
	try {
		await new Promise<void>((ready, reject) => {
			server.once("error", reject);
			server.listen(41873, "127.0.0.1", ready);
		});
	} catch (error) {
		if ((error as NodeJS.ErrnoException).code !== "EADDRINUSE") throw error;
		const response = await fetch(origin + "/health", { redirect: "error", signal: AbortSignal.timeout(2000) });
		if (await response.text() !== marker) throw new Error("Dashboard port already in use.");
	}
	const url = `${origin}/#${encodeURIComponent(root)}`;
	console.log(url);
	if (args.includes("--pi")) {
		setInterval(() => { if (Date.now() - lastUse > 1800000) server.close(); }, 60000).unref();
	}
	if (!args.includes("--no-open")) await open(url);
}

launch().catch(error => { console.error(error); server.close(); process.exitCode = 1; });
