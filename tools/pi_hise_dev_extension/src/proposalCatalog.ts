import { lstatSync, readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { markdownLines } from "./documents";
import { plainDirectory, storage } from "./storage";

export const proposalPrefix = "proposal:";
export const isProposal = (key: string) => key.startsWith(proposalPrefix);
export function proposalKey(name: string) {
	const file = name.trim().replace(/^proposal:/, "").trim();
	const key = proposalPrefix + (/\.md$/i.test(file) ? file : `${file}.md`);
	proposalFile(key);
	return key;
}

export function proposalFile(key: string) {
	const file = key.slice(proposalPrefix.length);
	if (!isProposal(key) || !/^[^./\\:#?\x00-\x1f][^/\\:#?\x00-\x1f]*\.md$/i.test(file)) {
		throw new Error(`Expected proposal:filename.md, got ${key}`);
	}
	return file;
}

export function northStar(plan: string) {
	for (const { line } of markdownLines(plan.split(/\r?\n/))) {
		if (line.startsWith("North Star: ")) return line.slice(12).trim();
	}
	return "";
}

export function firstSentence(text: string) {
	let prose = "";
	let comment = false;
	for (const { line } of markdownLines(text.split(/\r?\n/))) {
		if (line.trimStart().startsWith("<!--")) comment = true;
		if (comment) { comment = !line.includes("-->"); continue; }
		if (!line.trim() || /^(?:    |\s*(?:#|>|\||[-*+] |\d+[.)] |!\[|\[[^\]]+\]:|---))/.test(line)) {
			if (prose) break;
			continue;
		}
		prose += (prose ? " " : "") + line.trim();
		const end = /[.!?](?=\s|$)/.exec(prose);
		if (end) return prose.slice(0, end.index + 1);
	}
	return prose;
}

export function proposals(root: string) {
	const { proposalRoot } = storage(root);
	const result = new Map<string, { path: string; text: string; purpose: string; promoted?: string }>();
	if (!lstatSync(join(root, proposalRoot), { throwIfNoEntry: false })) return result;
	const dir = plainDirectory(root, proposalRoot);
	for (const file of readdirSync(dir).sort()) {
		if (!/\.md$/i.test(file) || file.startsWith(".")) continue;
		const key = proposalPrefix + file;
		try { proposalFile(key); } catch { continue; }
		const path = join(dir, file);
		const stat = lstatSync(path);
		if (!stat.isFile() || stat.nlink !== 1) continue;
		const text = readFileSync(path, "utf8");
		const promoted = /^<!-- hise-promoted: ([a-z0-9_-]+) -->$/m.exec(text)?.[1];
		result.set(key, { path, text, purpose: northStar(text) || firstSentence(text), promoted });
	}
	return result;
}
