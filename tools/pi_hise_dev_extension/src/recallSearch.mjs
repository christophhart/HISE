import { parentPort, workerData } from "node:worker_threads";

// A separate file works in both compiled Pi-Bolt and Node, without evaluating
// generated source. Preserve original line endings for filtered pagination.
try {
	const { text, pattern } = workerData;
	const re = new RegExp(pattern, "u");
	let result = "";
	for (let start = 0; start < text.length;) {
		const newline = text.indexOf("\n", start);
		const end = newline < 0 ? text.length : newline + 1;
		const line = text.slice(start, end);
		if (re.test(line.replace(/\r?\n$/, ""))) result += line;
		start = end;
	}
	parentPort.postMessage({ text: result });
} catch (error) {
	parentPort.postMessage({ error: String(error) });
}
