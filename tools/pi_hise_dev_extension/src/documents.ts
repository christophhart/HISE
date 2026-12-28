import { readFileSync } from "node:fs";
import { join } from "node:path";
import type { Draft } from "./projects";

const idPattern = /^[A-Za-z0-9][A-Za-z0-9_.-]*$/;

export interface Milestone {
	id: string;
	title: string;
	checked: boolean;
	fields: Partial<Record<"Interview" | "Status" | "Proxy" | "Requires" | "See", string>>;
}

// Keep line offsets for section extraction while ignoring fenced examples.
export function* markdownLines(lines: string[]) {
	let fence = "";
	for (const [index, line] of lines.entries()) {
		const marker = /^ {0,3}(`{3,}|~{3,})/.exec(line)?.[1];
		if (fence) {
			if (marker?.startsWith(fence) && line.trim() === marker) fence = "";
			continue;
		}
		if (marker) { fence = marker; continue; }
		yield { line, index };
	}
}

export function sectionRange(markdown: string, id: string) {
	const lines = markdown.split(/\r?\n/);
	let start: number | undefined;
	let end = lines.length;
	for (const { line, index } of markdownLines(lines)) {
		if (!/^#{1,2}\s/.test(line)) continue;
		if (start !== undefined && end === lines.length) end = index;
		if (/^##\s+(\S+)(?:\s|$)/.exec(line)?.[1] !== id) continue;
		if (start !== undefined) throw new Error(`Duplicate section: ${id}`);
		start = index;
	}
	return start === undefined ? undefined : { start, end };
}

export function section(markdown: string, id: string): string | undefined {
	const range = sectionRange(markdown, id);
	return range && markdown.split(/\r?\n/).slice(range.start, range.end).join("\n").trim();
}

export function parsePlan(plan: string): Milestone[] {
	const items = new Map<string, Milestone>();
	let current: Milestone | undefined;
	for (const { line, index } of markdownLines(plan.split(/\r?\n/))) {
		const field = /^\s+(Interview|Status|Project|Proxy|Requires|See):\s*(.*?)\s*$/.exec(line);
		if (current && field) {
			if (field[1] === "Project") throw new Error("Use Proxy: true and a graph binding instead of Project:");
			const key = field[1] as keyof Milestone["fields"];
			if (!field[2] || current.fields[key]) throw new Error(`Empty or repeated ${key} on line ${index + 1}`);
			current.fields[key] = field[2];
			continue;
		}
		if (/^\S/.test(line)) current = undefined;
		if (!/^- \[[ xX]\]/.test(line)) continue;
		const match = /^- \[([ xX])\] (\S+) - (.+)$/.exec(line);
		if (!match || !idPattern.test(match[2]) || !match[3].trim()) {
			throw new Error(`Expected '- [ ] M1 - Title' on line ${index + 1}`);
		}
		if (items.has(match[2])) throw new Error(`Duplicate milestone ${match[2]} on line ${index + 1}`);
		current = { id: match[2], title: match[3].trim(), checked: match[1] !== " ", fields: {} };
		items.set(current.id, current);
	}
	return [...items.values()];
}

export function needsFutureSection(item: Milestone) {
	return !item.checked && !item.fields.Proxy && !/^(abandoned|superseded)$/i.test(item.fields.Status ?? "");
}

/** Match open local rows by exact ID. Never infer which child owns an old section's contents. */
export function futureIssues(items: Milestone[], future: string) {
	const ids = new Set(items.map(item => item.id));
	const headings = new Set<string>();
	const orphans = new Set<string>();
	for (const { line } of markdownLines(future.split(/\r?\n/))) {
		const match = /^##\s+(\S+)(.*)$/.exec(line);
		if (!match) continue;
		const [, id, tail] = match;
		headings.add(id);
		if (!ids.has(id) && idPattern.test(id) && /^\s+-\s+/.test(tail)
			&& !["Follow-ups", "Intake", "Refinements"].includes(id)) orphans.add(id);
	}
	const missing = items.filter(item => needsFutureSection(item) && !headings.has(item.id));
	return [
		...missing.map(({ id }) => `${id}: missing FUTURE.md section for open PLAN.md milestone (expected '## ${id} - Title').`),
		...[...orphans].map(id => `${id}: orphan FUTURE.md section without a matching PLAN.md milestone.`),
	];
}

export function roadmap(plan: string): string {
	return parsePlan(plan).map(item => `[${item.checked ? "x" : " "}] ${item.id} - ${item.title}`
		.replace(/[\x00-\x1f\x7f-\x9f]/g, " ")).join("\n") || "No milestones yet. Add them to PLAN.md.";
}

function text(value: unknown, singleLine = false): string {
	if (typeof value !== "string" || !value.trim() || /[^\t\n\r -~]/.test(value)
		|| (singleLine && /[\r\n\t]/.test(value))) throw new Error("Expected non-empty ASCII draft fields.");
	return value.trim();
}

function draftBody(value: unknown, field: string) {
	const body = text(value).replace(/\r\n?/g, "\n");
	const lines = body.split("\n");
	// The extra line is visible only if the field ends outside a fenced example.
	// Use the same scanner as sectionRange so code cannot hide the next milestone.
	for (const { line, index } of markdownLines([...lines, ""])) {
		if (index === lines.length) return body;
		if (/^ {0,3}(?:#{1,2}(?:\s|$)|### (?:Interview progress|Acceptance)\s*$|- \[[ xX]\]|<!-- end interview progress -->)/.test(line)) {
			throw new Error(`${field}, line ${index + 1}: reserved document structure: ${line.slice(0, 100)}`);
		}
	}
	throw new Error(`${field}: unclosed code fence at end of field (line ${lines.length}).`);
}

function checkFields(value: unknown, keys: string[], location = "project draft") {
	if (!value || typeof value !== "object" || Array.isArray(value)) {
		throw new Error(`Expected a JSON object at ${location}.`);
	}
	const extra = Object.keys(value).filter(key => !keys.includes(key));
	if (extra.length) {
		const names = extra.slice(0, 5).map(key => JSON.stringify(key.slice(0, 64))).join(", ");
		throw new Error(`Unexpected fields at ${location}: ${names}. Allowed: ${keys.join(", ")}.`);
	}
}

// Match an entire affirmative status clause. Do not treat lists of implemented items as completed.
function completedGroup(quote: string, id: string) {
	const list = /^(?:Status:\s*)?(.+?)\s+(?:(?:are|were) )?(?:complete|completed|accepted)[.!]?$/i.exec(quote)?.[1];
	if (!list) return false;
	const labels = list.split(/,\s*(?:and\s+)?|\s+and\s+/i);
	if (!labels.every(label => idPattern.test(label))) return false;
	return labels.some(label => {
		if (label === id) return true;
		const range = /^([a-zA-Z]+)(\d+)-([a-zA-Z]+)(\d+)$/.exec(label);
		const target = /^([a-zA-Z]+)(\d+)$/.exec(id);
		return range && target && range[1] === range[3] && range[1] === target[1]
			&& Number(range[2]) <= Number(target[2]) && Number(target[2]) <= Number(range[4]);
	});
}

// A quote must identify the milestone in a user source, not just repeat a model-generated claim.
function completionEvidence(sources: string[], quote: string, id: string, phase: number | undefined,
	phases: number[]) {
	const counts = "zero one two three four five six seven eight nine ten eleven twelve".split(" ");
	const all = /^All (\w+) phases (?:are )?(?:complete|completed|done)[.!]?$/i.exec(quote);
	const label = phase === undefined ? id : `Phase ${phase}`;
	const statement = quote.replace(/^[-*] /, "");
	const single = statement.startsWith(label) && /^(?:\s*[:\-]\s*|\s+)(?:is |was )?(?:complete|completed|done|accepted)[.!]?$/i
		.test(statement.slice(label.length));
	const checked = statement.startsWith(`[x] ${label} - `) || statement.startsWith(`[X] ${label} - `);
	const marked = statement.startsWith(`${label} (complete):`) || statement.startsWith(`${label} (completed):`);
	const group = phase === undefined && completedGroup(quote, id);
	if (!all && !single && !checked && !marked && !group) return false;
	return sources.some(source => {
		const lines = [...markdownLines(source.split(/\r?\n/))].map(({ line }) => line.trim());
		if (!lines.some(line => line === quote || ((/[.!]$/.test(quote) || (marked && quote.endsWith(":")))
			&& line.startsWith(`${quote} `)))) return false;
		if (!all) return true;
		const count = /^\d+$/.test(all[1]) ? Number(all[1]) : counts.indexOf(all[1].toLowerCase());
		const listed = new Set(lines.map(line => /^(?:#+ |[-*] )?Phase (\d+)\b/i.exec(line)?.[1]).filter(Boolean));
		return phase !== undefined && count === phases.length && listed.size === count
			&& phases.every(n => listed.has(String(n)));
	});
}

function reservedNumbers(sources: string[]) {
	const reserved = new Set<string>();
	for (const source of sources) {
		for (const { line } of markdownLines(source.split(/\r?\n/))) {
			for (const match of line.matchAll(/\b(?:milestone\s+|phase\s+|M)(\d+(?:\.\d+)*)\b/gi)) {
				reserved.add(`M${match[1]}`);
			}
		}
	}
	return reserved;
}

function validateRequirements(graph: Map<string, string[]>) {
	const visiting = new Set<string>();
	const done = new Set<string>();
	function visit(id: string) {
		if (done.has(id)) return;
		if (visiting.has(id)) throw new Error(`Cyclic local prerequisites at ${id}.`);
		visiting.add(id);
		for (const target of graph.get(id)!) {
			if (!graph.has(target)) throw new Error(`${id}: unknown local prerequisite ${target}.`);
			visit(target);
		}
		visiting.delete(id);
		done.add(id);
	}
	for (const id of graph.keys()) visit(id);
}

export function documents(base: string, project: string, response: string, sources: string[] = []): Draft {
	const data = JSON.parse(response.trim().replace(/^```(?:json)?\s*\n([\s\S]+)\n```$/i, "$1"));
	checkFields(data, ["objective", "milestones", "contracts", "proposed", "history", "followUp", "review"]);
	const empty = Object.keys(data).length === 0;
	const milestones: string[] = [];
	const sections = new Map<string, string>();
	const history = new Map<string, string>();
	if (!empty) {
		if (!Array.isArray(data.milestones) || (!data.milestones.length && data.history === undefined)) {
			throw new Error("Missing draft milestones or historical material.");
		}
		const phases = data.milestones.flatMap((m: { phase?: number }) => m?.phase === undefined ? [] : [m.phase]);
		const reserved = reservedNumbers(sources);
		const graph = new Map<string, string[]>();
		for (const [index, item] of data.milestones.entries()) {
			checkFields(item, ["id", "generatedId", "phase", "title", "work", "acceptance", "state", "evidence",
				"requires", "history"], `milestones[${index}]`);
			if ([item.id, item.generatedId, item.phase].filter(v => v !== undefined).length !== 1) {
				throw new Error("Expected exactly one milestone identity.");
			}
			if (item.phase !== undefined && (!Number.isSafeInteger(item.phase) || item.phase < 0)) {
				throw new Error("Expected a non-negative phase number.");
			}
			const id = item.phase === undefined ? text(item.id ?? item.generatedId, true) : `M${item.phase}`;
			if (!idPattern.test(id) || graph.has(id)) throw new Error(`Invalid or duplicate milestone ID: ${id}`);
			if (item.generatedId !== undefined && reserved.has(id.toUpperCase())) {
				throw new Error(`Generated ID ${id} conflicts with source terminology. Use a distinct ID.`);
			}
			const refs = item.requires === undefined ? [] : item.requires;
			if (!Array.isArray(refs) || refs.some(ref => typeof ref !== "string" || !idPattern.test(ref))
				|| new Set(refs).size !== refs.length) throw new Error(`${id}: invalid or duplicate prerequisites.`);
			graph.set(id, refs);
			const requires = refs.length ? `\n  Requires: ${refs.map(ref => `#${ref}`).join(", ")}` : "";
			const heading = `${id} - ${text(item.title, true)}`;
			const state = item.state === undefined ? "open" : text(item.state, true);
			if (!["open", "implemented", "completed", "superseded", "abandoned"].includes(state)) {
				throw new Error(`Unknown draft state for ${id}`);
			}
			const work = draftBody(item.work, `${id}.work`);
			const body = `## ${heading}\n\n${work}`;
			if (state !== "completed" && item.evidence !== undefined) throw new Error(`Unexpected evidence for ${id}`);
			if (state === "open" || state === "implemented") {
				const status = state === "implemented" ? "\n  Status: implemented" : "";
				milestones.push(`- [ ] ${heading}${status}${requires}\n  Interview: pending`);
				if (item.history !== undefined) history.set(id, `## ${heading}\n\n${draftBody(item.history, `${id}.history`)}`);
				const checks = item.acceptance === undefined ? "" : `\n\n### Acceptance\n\n${draftBody(item.acceptance, `${id}.acceptance`)}`;
				sections.set(id, body + checks);
				continue;
			}
			if (item.history !== undefined) throw new Error(`Archived ${id} must put its history in work.`);
			if (item.acceptance !== undefined) throw new Error(`Unexpected pending checks on archived ${id}`);
			if (state === "completed") {
				const quote = item.evidence === undefined ? "" : text(item.evidence, true);
				if (!completionEvidence(sources, quote, id, item.phase, phases)) {
					milestones.push(`- [ ] ${heading}${requires}\n  Interview: pending`);
					sections.set(id, `## ${heading}\n\nReview required: historical completion could not be confirmed.`
						+ `\n\n${work}`);
					continue;
				}
				milestones.push(`- [x] ${heading}${requires}`);
				history.set(id, `${body}\n\nSource completion: ${quote}`);
			} else {
				milestones.push(`- [ ] ${heading}\n  Status: ${state}${requires}`);
				history.set(id, `${body}\n\nSource disposition: ${state}`);
			}
		}
		validateRequirements(graph);
	}
	const fields: Record<string, string> = {
		project, objective: empty ? "<!-- Objective -->" : text(data.objective, true),
		milestones: milestones.join("\n") || "<!-- - [ ] M1 - Title -->",
		sections: [data.review === undefined ? "" : `### Initialization review\n\n${draftBody(data.review, "review")}`,
			data.followUp === undefined ? "" : `### Outstanding notes\n\n${draftBody(data.followUp, "followUp")}`,
			...sections.values()].filter(Boolean).join("\n\n") || (empty
				? "<!-- Add milestone steps and acceptance criteria here. -->" : "No outstanding milestones."),
		contracts: [
			data.contracts === undefined ? "" : `## Established requirements\n\n${draftBody(data.contracts, "contracts")}`,
			data.proposed === undefined ? "" : `## Proposed requirements (not approved)\n\n${draftBody(data.proposed, "proposed")}`,
		].filter(Boolean).join("\n\n"),
	};
	function render(file: string) {
		return readFileSync(join(base, "templates", file), "utf8")
			.replace(/\{\{(\w+)\}\}/g, (_, key) => fields[key]);
	}
	const draft: Draft = { "PLAN.md": render("PLAN.md"), "FUTURE.md": render("FUTURE.md") };
	if (fields.contracts) draft["SPEC.md"] = render("SPEC.md");
	if (data.history !== undefined || history.size) {
		const extra = data.history === undefined ? "" : `### Source-reported history\n\n${draftBody(data.history, "history")}`;
		draft["HISTORY.md"] = [`# History - ${project}`, extra, ...history.values()].filter(Boolean).join("\n\n") + "\n";
	}
	const parsed = parsePlan(draft["PLAN.md"]);
	if (parsed.length !== milestones.length || parsed.some(({ id }) =>
		section(draft["FUTURE.md"], id) !== sections.get(id)
		|| section(draft["HISTORY.md"] ?? "", id) !== history.get(id))) {
		throw new Error("Draft milestone sections do not match.");
	}
	return draft;
}
