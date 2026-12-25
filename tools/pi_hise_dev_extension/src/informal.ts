import { Type, type Static } from "typebox";
import { answered, submissions, type Round } from "./questionnaire";
import type { Progress } from "./interviewState";

const letter = (index: number) => String.fromCharCode(65 + index);
const letters = (values: number[]) => values.map(letter).join(", ");
export const updates = Type.Array(Type.Object({
	number: Type.Integer({ minimum: 1, maximum: 16 }),
	state: Type.Union([Type.Literal("answered"), Type.Literal("clarify"), Type.Literal("deferred")]),
	choices: Type.Optional(Type.String({ pattern: "^[A-J]+$", description: "Selected letters, e.g. AC" })),
	answer: Type.Optional(Type.String({ pattern: "^[ -~]+$", maxLength: 2000, description: "Confirmed custom answer or qualification only" })),
}), { maxItems: 16 });

export function tracker(round: Round) {
	return round.items.map((q, i) => `Q${i + 1} [${q.defer ? "-" : answered(q) ? "x" : " "}]`).join(" ");
}

export function listing(round: Round, remaining = false) {
	return round.items.flatMap((q, i) => {
		if (remaining && answered(q) && !q.defer) return [];
		return [[`${i + 1}. ${q.prompt}${q.multiple ? " (choose any)" : ""}${q.defer ? " [deferred]" : ""}`,
			q.context, q.example && `Example: ${q.example}`,
			...q.options.map((option, j) => `  ${letter(j)}. ${option}${q.consequences ? ` - ${q.consequences[j]}` : ""}`),
			q.recommended?.length && `Recommendation: ${letters(q.recommended.map(n => n - 1))}${q.rationale ? ` - ${q.rationale}` : ""}`,
		].filter(Boolean).join("\n")];
	}).join("\n\n");
}

export function updateInformal(progress: Progress, changes: Static<typeof updates>) {
	const round = structuredClone(progress.round!);
	const seen = new Set<number>();
	const decisions = [...progress.decisions];
	const deferred = [...progress.deferred];
	for (const change of changes) {
		const q = round.items[change.number - 1];
		if (!q || seen.has(change.number)) throw new Error("Use each existing question number at most once.");
		seen.add(change.number);
		const selected = [...(change.choices ?? "")].map(c => c.charCodeAt(0) - 65);
		const comment = change.answer?.trim() ?? "";
		if (selected.some(i => i < 0 || i >= q.options.length) || new Set(selected).size !== selected.length
			|| (!q.multiple && selected.length > 1) || (change.state === "answered") !== !!(selected.length || comment)) {
			throw new Error(`Invalid answer for Q${change.number}. Clarify without guessing.`);
		}
		if (change.state === "clarify") { round.tab = change.number - 1; continue; }
		if (answered(q) && !q.defer) throw new Error(`Q${change.number} already answered. Confirm a superseding decision in review.`);
		if (q.defer) {
			const index = deferred.lastIndexOf(q.prompt);
			if (index >= 0) deferred.splice(index, 1);
		}
		Object.assign(q, { selected, comment, defer: change.state === "deferred" });
		if (q.defer) deferred.push(q.prompt);
		else decisions.push(...submissions({ tab: 0, items: [q] }).decisions);
	}
	return { ...progress, decisions, deferred, round };
}
