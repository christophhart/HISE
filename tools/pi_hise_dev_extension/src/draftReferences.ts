import { posix } from "node:path";
import { markdownLines } from "./documents";
import type { Draft } from "./projects";

// Only relocate literal destinations with a known source directory. Never guess from a basename.
export function mapDestinations(markdown: string, map: (target: string) => string) {
	const lines = markdown.split("\n");
	const destination = /(`+).*?\1|(\]\(\s*|^ {0,3}\[[^\]]+\]:\s*)(?:<([^>]+)>|([^\s)]+))/g;
	for (const { line, index } of markdownLines(lines)) {
		lines[index] = line.replace(destination, (raw, code, prefix, angle, plain) => {
			if (code) return raw;
			const target = map(angle ?? plain);
			return prefix + (angle ? `<${target}>` : target);
		});
	}
	return lines.join("\n");
}

export function relocateLinks(project: string, sources: string[], draft: Draft) {
	const targets = new Map<string, string>();
	const ambiguous = new Set<string>();
	for (const source of sources) {
		const file = /^Source: ([^\r\n]+)$/m.exec(source)?.[1].trim().replace(/\\/g, "/");
		if (!file || /^(?:\/|\w+:|\.\.\/)/.test(file)) continue;
		mapDestinations(source, target => {
			if (/^(?:[a-z][\w+.-]*:|[/?#])/i.test(target)) return target;
			const [path] = target.split(/[?#]/, 1);
			const location = posix.join(posix.dirname(file), path);
			if (location === ".." || location.startsWith("../")) return target;
			const relative = posix.relative(`/${project}`, `/${location}`);
			const moved = relative.replace(/ /g, "%20") + target.slice(path.length);
			if (targets.has(target) && targets.get(target) !== moved) ambiguous.add(target);
			targets.set(target, moved);
			return target;
		});
	}
	if (targets.size) {
		for (const key of Object.keys(draft) as (keyof Draft)[]) {
			draft[key] = mapDestinations(draft[key]!, target => ambiguous.has(target) ? target : targets.get(target) ?? target);
		}
	}
	return [...ambiguous];
}

// A bare dotted expression may be a property access. Directory-qualified files need no suffix allowlist.
const fileExtensions = new Set(("c cc cpp cxx h hh hpp hxx inl inc ipp m mm rs go java js jsx ts tsx py rb sh bat "
	+ "cmd ps1 cmake jucer snex snob mir md txt rst json jsonl xml yaml yml toml ini css html csv wav aiff flac "
	+ "png jpg jpeg svg pdf dll dylib so exe zip").split(" "));

// Compare literal references, not prose. A difference is a review hint, not proof of lost meaning.
function references(source: string) {
	const paths = new Set<string>();
	const symbols = new Set<string>();
	const links = new Set<string>();
	for (const line of source.split("\n")) {
		for (const match of line.matchAll(/\]\(<?([^\s)>]+)>?(?:\s+"[^"]*")?\)/g)) links.add(match[1]);
		const definition = /^\s*\[[^\]]+\]:\s*<?([^\s>]+)/.exec(line);
		if (definition) links.add(definition[1]);
		for (const match of line.matchAll(/https?:\/\/[^\s<>`)\]]+/g)) links.add(match[0].replace(/[.,;]+$/, ""));
		const path = /(?:^|[\s`'"(<])((?:[\w.-]+\/)*[\w.-]+\.(?:[a-zA-Z]\w*|\{[\w,]+\}))(?=$|[\s`'")>,;:.])/g;
		for (const match of line.matchAll(path)) {
			const name = match[1];
			const suffix = name.slice(name.lastIndexOf(".") + 1).toLowerCase();
			if (name.includes("/") || suffix.startsWith("{") || fileExtensions.has(suffix)) paths.add(name);
		}
		for (const match of line.matchAll(/`([a-zA-Z_]\w*(?:::\w+)*(?:\(\))?)`/g)) symbols.add(match[1]);
		for (const match of line.matchAll(/\b[a-zA-Z_]\w*(?:(?:::\w+)+(?:\(\))?|\(\))/g)) symbols.add(match[0]);
	}
	return { paths, symbols, links };
}

export function referenceWarnings(source: string, draft: Draft) {
	const output = Object.values(draft).join("\n");
	const warnings: string[] = [];
	for (const [kind, refs] of Object.entries(references(source))) {
		const missing = [...refs].filter(ref => !output.includes(ref));
		if (!missing.length) continue;
		const sample = missing.slice(0, 12).map(ref => ref.replace(/\?.*$/, "?...")
			.replace(/(https?:\/\/)[^/]*@/i, "$1").replace(/[^ -~]/g, "").slice(0, 120));
		warnings.push(`${kind} (${missing.length}): ${sample.join(", ")}${missing.length > sample.length ? ", ..." : ""}`);
	}
	return warnings;
}
