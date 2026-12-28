import { sectionRange } from "./documents";

export const categories = ["Friction", "Dogfooding friction", "Deviations", "Dead ends", "Discoveries",
	"Follow-ups"] as const;
export type Reflection = { id: string; category: string; text: string; source?: string };

export const reflectionInstruction = `Optionally include a top-level reflections array alongside changes:
[{"id":"<reflectionIds entry>","category":"Friction","text":"...","source":"discussion entry ID"}].
Use only reflectionIds (including accepted milestones) with clear local attribution. Capture new observations
from informal friction discussions, delivery and refinement even without status changes. Categories exactly:
${categories.join(", ")}. Record unexpected obstacles under Friction, reusable insights under Discoveries.
Explain why an approach changed. Do not assess complexity or estimate effort.
Review HISE tools separately: a confusing CLI, rejected valid input or forced workaround is Dogfooding friction
even if the task succeeded. Describe tool, intent, obstacle, fallback and impact when known. An intentional
alternative alone is not friction. Distinguish suspected causes from observations. Skip examples, hypothetical
issues, private logs, secrets, duplicates and empty categories. Use concise printable ASCII (max 800 characters).
Never turn observations into decisions, tasks or proposals. Do not repeat them in changes or summary.`;

const heading = "### Implementation reflection";
const end = "<!-- end implementation reflection -->";

// Keep the block immediately below the milestone heading. Ordinary archive appends stay outside it.
function block(lines: string[], id: string) {
	const range = sectionRange(lines.join("\n"), id);
	if (!range) return;
	let start = range.start + 1;
	while (start < range.end && !lines[start].trim()) start++;
	if (lines[start] !== heading) return { start, stop: start };
	const stop = lines.indexOf(end, start + 1);
	if (stop < 0 || stop >= range.end) throw new Error(`Unclosed reflection for ${id}.`);
	return { start, stop: stop + 1 };
}

// Reopening without a session snapshot must not turn observations into outstanding work.
export function withoutReflection(scope: string | undefined, id: string) {
	if (!scope) return scope;
	const lines = scope.split(/\r?\n/);
	const range = block(lines, id);
	if (range) lines.splice(range.start, range.stop - range.start);
	return lines.join("\n");
}

export function recordReflection(history: string, title: string, entry: Reflection) {
	const { id, category, text } = entry;
	if (!categories.some(label => label === category) || typeof text !== "string" || !text.trim()
		|| /[^ -~]/.test(text) || text.length > 800 || text.includes("<!--")) {
		throw new Error(`Invalid reflection for ${id}. Use a known category and 1-800 printable ASCII characters.`);
	}
	const lines = history.split(/\r?\n/);
	const range = block(lines, id);
	if (!range) lines.push("", `## ${id} - ${title}`, "");
	const start = range?.start ?? lines.length;
	const count = range ? range.stop - range.start : 0;
	const content = lines.slice(start, start + count);
	const bullet = `- ${text.trim().replace(/ +/g, " ")}`;
	const key = (s: string) => s.trim().replace(/ +/g, " ").replace(/\.$/, "").toLowerCase();
	if (content.some(line => key(line) === key(bullet))) return history;
	const label = `#### ${category}`;
	if (!content.length) content.push(heading, "", end);
	const index = content.indexOf(label);
	if (index < 0) content.splice(-1, 0, label, "", bullet, "");
	else {
		let at = index + 1;
		while (at < content.length - 1 && !content[at].startsWith("#### ")) at++;
		while (at > index + 1 && !content[at - 1].trim()) at--;
		content.splice(at, 0, bullet);
	}
	if (!count) content.push("");
	lines.splice(start, count, ...content);
	return lines.join(history.includes("\r\n") ? "\r\n" : "\n");
}
