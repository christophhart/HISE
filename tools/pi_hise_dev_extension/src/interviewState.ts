import { markdownLines, sectionRange } from "./documents";

// Read old embedded question prompts without importing the retired picker or exposing draft answers.
function legacyRound(text: string) {
	const round = JSON.parse(text);
	if (!Array.isArray(round?.items) || !round.items.length || round.items.length > 16
		|| !round.items.every((q: unknown) => q && typeof q === "object" && "prompt" in q
			&& typeof q.prompt === "string" && /^[ -~]{1,600}$/.test(q.prompt))) {
		throw new Error("Invalid legacy interview questions.");
	}
	return { items: round.items.map((q: { prompt: string }) => ({ prompt: q.prompt })) as { prompt: string }[] };
}

export function progressFor(future: string, id: string) {
	const range = sectionRange(future, id);
	if (!range) return;
	const heading = "### Interview progress";
	const footer = "<!-- end interview progress -->";
	const lines = future.split(/\r?\n/).slice(range.start, range.end);
	const markers = [...markdownLines(lines)].filter(({ line }) => line === heading || line === footer);
	if (!markers.length) return;
	if (markers.length !== 2 || markers[0].line !== heading || markers[1].line !== footer) {
		throw new Error(`Malformed interview block for ${id}`);
	}
	const block = lines.slice(markers[0].index + 1, markers[1].index);
	const values = (key: string) => block.filter(line => line.startsWith(`- ${key}: `))
		.map(line => line.slice(key.length + 4));
	const decisions = values("Decision"), deferred = values("Deferred");
	const pending = values("Pending")[0] ?? "", review = values("Review")[0] ?? "";
	const draft = values("Questionnaire")[0];
	const expected = [...decisions.map(text => `- Decision: ${text}`), ...deferred.map(text => `- Deferred: ${text}`),
		...(pending ? [`- Pending: ${pending}`] : []), ...(review ? [`- Review: ${review}`] : []),
		...(draft ? [`- Questionnaire: ${draft}`] : [])];
	if (expected.length !== block.length || expected.some((line, i) => line !== block[i])) {
		throw new Error(`Unexpected interview contents for ${id}`);
	}
	return { decisions, deferred, pending, review, round: draft ? legacyRound(draft) : undefined };
}
