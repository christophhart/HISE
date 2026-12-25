import type { ExtensionContext } from "@earendil-works/pi-coding-agent";
import { Input, Key, matchesKey, truncateToWidth, wrapTextWithAnsi } from "@earendil-works/pi-tui";
import { Type, type Static } from "typebox";

const line = (maxLength: number) => Type.String({ minLength: 1, maxLength, pattern: "^[ -~]+$" });
export const questions = Type.Array(Type.Object({
	label: line(32), prompt: line(600), context: line(800), multiple: Type.Boolean(),
	example: Type.Optional(line(500)),
	consequences: Type.Optional(Type.Array(line(300), { minItems: 2, maxItems: 10,
		description: "One practical outcome or trade-off per option, in order." })),
	rationale: Type.Optional(line(500)),
	options: Type.Array(line(300), { minItems: 2, maxItems: 10 }),
	recommended: Type.Optional(Type.Array(Type.Integer({ minimum: 1, maximum: 10 }), {
		description: "Hidden until R. Use 1-based option numbers and provide rationale. At most one for single-choice questions.",
		maxItems: 10, uniqueItems: true,
	})),
}), { minItems: 1, maxItems: 16 });

type Question = Static<typeof questions>[number];
// Drafts saved before the context field was introduced can still be resumed.
type Answer = Omit<Question, "context"> & {
	context?: string; selected: number[]; comment: string; defer: boolean; cursor: number; findings?: string;
};
export type Round = { tab: number; items: Answer[]; informal?: boolean };

export function newRound(batch: Question[]): Round {
	return validateRound({ tab: 0, items: batch.map(({ label, prompt, context, example, consequences,
		multiple, options, recommended, rationale }) => ({
		label, prompt, context, example, consequences, multiple, options, recommended, rationale,
		selected: [], comment: "", defer: false, cursor: 0,
	})) });
}

export function validateRound(round: Round) {
	const valid = (s: string, max: number) => typeof s === "string" && !!s.trim() && s.length <= max && !/[^ -~]/.test(s);
	const index = (i: number, length: number) => Number.isInteger(i) && i >= 0 && i < length;
	if ((round?.informal !== undefined && typeof round.informal !== "boolean") || !Array.isArray(round?.items) || round.items.length > 16 || !index(round.tab, round.items.length)
		|| !round.items.every(q => q && valid(q.label, 32) && valid(q.prompt, 600)
			&& (q.context === undefined || valid(q.context, 800)) && typeof q.multiple === "boolean"
			&& Array.isArray(q.options) && q.options.length >= 2 && q.options.length <= 10
			&& new Set(q.options).size === q.options.length && q.options.every(s => valid(s, 300))
			&& (q.example === undefined || valid(q.example, 500))
			&& (q.rationale === undefined || valid(q.rationale, 500))
			&& (q.consequences === undefined || (Array.isArray(q.consequences)
				&& q.consequences.length === q.options.length && q.consequences.every(s => valid(s, 300))))
			&& (q.recommended === undefined || (Array.isArray(q.recommended)
				&& q.recommended.every(n => Number.isInteger(n) && n >= 1 && n <= q.options.length)
				&& new Set(q.recommended).size === q.recommended.length && (q.multiple || q.recommended.length <= 1)))
			&& (q.findings === undefined || valid(q.findings, 2000))
			&& typeof q.defer === "boolean" && index(q.cursor, q.options.length + 2)
			&& Array.isArray(q.selected) && q.selected.every(i => index(i, q.options.length))
			&& new Set(q.selected).size === q.selected.length && (q.multiple || q.selected.length <= 1)
			&& typeof q.comment === "string" && q.comment.length <= 2000 && !/[^ -~]/.test(q.comment))) {
		throw new Error("Invalid interview round. Check the questionnaire fields.");
	}
	return round;
}

export function answered(q: Answer) {
	return q.defer || q.selected.length > 0 || !!q.comment.trim();
}

export function submissions(round: Round) {
	const decisions: string[] = [];
	const deferred: string[] = [];
	for (const q of round.items) {
		if (q.defer || !answered(q)) deferred.push(q.prompt);
		else decisions.push(`${q.prompt} -> ${[...q.selected.map(i => q.options[i]), q.comment.trim()]
			.filter(Boolean).join("; ")}`);
	}
	return { decisions, deferred };
}

export function questionnaire(ctx: ExtensionContext, id: string, round: Round, changed: () => void,
	transient = false) {
	return ctx.ui.custom<boolean | "discuss">((tui, theme, keys, done) => {
		let reveal = false;
		let overview = true;
		const input = new Input();
		let editing = false;
		let focused = false;
		let warning = "";
		let scroll: number | undefined;
		let page = 1;
		const items = round.items;
		function edit(value: boolean) {
			editing = value;
			input.focused = focused && editing;
			if (editing) input.setValue(items[round.tab].comment);
		}
		function handleInput(data: string) {
			const q = items[round.tab];
			const count = q.options.length;
			warning = "";
			if (matchesKey(data, Key.escape)) return done(false);
			if (matchesKey(data, Key.tab) || matchesKey(data, Key.shift("tab"))) {
				edit(false);
				reveal = false;
				overview = true;
				round.tab = (round.tab + (matchesKey(data, Key.tab) ? 1 : -1) + items.length) % items.length;
			} else if (editing) {
				if (matchesKey(data, Key.enter)) edit(false);
				else {
					input.handleInput(data);
					const text = input.getValue();
					if (/[^ -~]/.test(text) || text.length > 2000) {
						input.setValue(q.comment);
						warning = "Use up to 2000 printable ASCII characters.";
					} else if (text !== q.comment) {
						q.comment = text;
						q.defer = false;
					}
				}
			} else if (!transient && data.toLowerCase() === "d") {
				return done("discuss");
			} else if (data.toLowerCase() === "r") {
				reveal = !reveal;
				overview = false;
				scroll = undefined;
				tui.requestRender();
				return;
			} else if (keys.matches(data, "tui.select.pageUp") || keys.matches(data, "tui.select.pageDown")) {
				scroll = (scroll ?? 0) + (keys.matches(data, "tui.select.pageUp") ? -page : page);
				tui.requestRender();
				return;
			} else if (matchesKey(data, Key.up) || matchesKey(data, Key.down)) {
				overview = reveal = false;
				q.cursor = (q.cursor + (matchesKey(data, Key.up) ? -1 : 1) + count + 2) % (count + 2);
			} else if (matchesKey(data, Key.space) || data === " ") {
				overview = reveal = false;
				if (q.cursor === count) edit(true);
				else if (q.cursor === count + 1) q.defer = !q.defer;
				else {
					q.defer = false;
					if (q.selected.includes(q.cursor)) q.selected = q.selected.filter(i => i !== q.cursor);
					else q.selected = q.multiple ? [...q.selected, q.cursor] : [q.cursor];
				}
			} else if (matchesKey(data, Key.enter)) {
				const missing = items.findIndex(item => !answered(item));
				if (missing < 0) return done(true);
				reveal = false;
				overview = true;
				round.tab = missing;
				warning = "Answer or defer this question before submitting.";
			}
			scroll = undefined;
			changed();
			tui.requestRender();
		}
		return {
			get focused() { return focused; },
			set focused(value: boolean) { focused = value; input.focused = value && editing; },
			invalidate() { input.invalidate(); scroll = undefined; },
			handleInput,
			render(width: number) {
				width = Math.max(1, width);
				const q = items[round.tab];
				const tabs = items.map((item, i) => {
					const mark = item.defer ? "D" : answered(item) ? "x" : "-";
					const text = `[${mark} ${item.label}]`;
					return theme.fg(i === round.tab ? "accent" : item.defer ? "warning" : "muted", text);
				});
				const title = theme.bold(`${id} | ${round.tab + 1}/${items.length} ${q.label}`);
				const lines = wrapTextWithAnsi(tabs.join(" "), width);
				const add = (text: string) => lines.push(...wrapTextWithAnsi(text, width));
				lines.push("");
				if (q.context) {
					add(theme.bold("Background"));
					add(q.context);
					lines.push("");
				}
				if (q.example) {
					add(theme.bold("Example"));
					add(q.example);
					lines.push("");
				}
				if (q.findings) {
					add(theme.fg("success", `Research: ${q.findings}`));
					lines.push("");
				}
				add(theme.bold(q.prompt) + theme.fg("muted", q.multiple ? " (select any)" : " (select one)"));
				lines.push("");
				let target = 0;
				const options = [...q.options, `Custom / comment: ${q.comment}`, "Defer"];
				options.forEach((text, i) => {
					const here = i === q.cursor;
					if (here) target = lines.length;
					const checked = q.defer ? i === options.length - 1
						: i === q.options.length ? !!q.comment.trim() : q.selected.includes(i);
					const prefix = `${here ? ">" : " "} [${checked ? "x" : " "}] `;
					if (editing && here) lines.push(...input.render(width));
					else add(theme.fg(here ? "accent" : "text", prefix + text));
					if (q.consequences?.[i]) {
						for (const part of wrapTextWithAnsi(q.consequences[i], Math.max(1, width - 6))) {
							lines.push(theme.fg("muted", "      " + part));
						}
						lines.push("");
					}
				});
				if (reveal) {
					target = lines.length;
					const picks = q.recommended?.map(n => q.options[n - 1]).join("; ");
					add(theme.fg("accent", picks ? `Recommendation: ${picks}` : "No recommendation."));
					if (picks && q.rationale) add(q.rationale);
				}
				const help = editing ? "Enter finish text | Tab next | Esc " + (transient ? "cancel" : "save")
					: `R ${reveal ? "hide" : "show"} recommendation | ${transient ? "" : "D discuss | "}`
						+ `Tab switch | Up/Down move | Space toggle/edit | Enter submit | Esc ${transient ? "cancel" : "save"} | PgUp/PgDn scroll`;
				const footer = wrapTextWithAnsi(theme.fg(warning ? "warning" : "dim", warning || help), width);
				page = Math.max(1, tui.terminal.rows - footer.length - 5);
				scroll = Math.max(0, Math.min(scroll ?? (overview ? 0 : target - Math.floor(page / 3)), lines.length - page));
				return [title, ...lines.slice(scroll, scroll + page), ...footer].map(s => truncateToWidth(s, width));
			},
		};
	}, { blocked: { kind: "question", message: `Interview ${id}` } });
}
