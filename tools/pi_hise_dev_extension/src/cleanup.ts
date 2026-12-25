import type { ExtensionContext } from "@earendil-works/pi-coding-agent";
import { markdownLines, parsePlan, section, sectionRange } from "./documents";
import { progressFor } from "./interviewState";
import type { Docs } from "./sync";

type Repair = { label: string; apply: (docs: Docs) => void };

// Only repair facts already recorded in the project. A delivery is not sign-off.
export function documentRepairs(docs: Docs, dir: string, ctx: ExtensionContext) {
	const report: string[] = [];
	const repairs: Repair[] = [];
	const delivered = new Set<string>();
	for (const entry of ctx.sessionManager.getBranch()) {
		if (entry.type !== "custom" || entry.customType !== "hise-delivered") continue;
		const data = entry.data as { dir: string; id: string };
		if (data.dir === dir) delivered.add(data.id);
	}
	const plan = docs["PLAN.md"]!;
	const future = docs["FUTURE.md"]!;
	const history = docs["HISTORY.md"] ?? "";
	const lines = plan.split(/\r?\n/);
	const rows = new Map<number, string>();
	for (const { line, index } of markdownLines(lines)) {
		const id = /^- \[[ xX]\] (\S+) - /.exec(line)?.[1];
		if (id) rows.set(index, id);
	}
	function change(index: number, replacement: string, label: string) {
		repairs.push({ label, apply(after) {
			const text = after["PLAN.md"]!;
			const updated = text.split(/\r?\n/);
			if (updated[index] !== lines[index]) throw new Error("Conflicting plan repairs.");
			updated[index] = replacement;
			after["PLAN.md"] = updated.join(text.includes("\r\n") ? "\r\n" : "\n");
		} });
	}
	const items = new Map(parsePlan(plan).map(item => [item.id, item]));
	for (const [index, id] of rows) {
		const item = items.get(id)!;
		if (item.fields.Proxy) continue;
		const status = item.fields.Status?.toLowerCase();
		const retired = status === "abandoned" || status === "superseded";
		try {
			const scope = section(future, id);
			const archived = section(history, id);
			const progress = progressFor(future, id);
			const unresolved = progress?.pending || progress?.round || progress?.deferred.length;
			const lastEvent = archived?.split("\n").reverse().find(line => /^- (accepted|reopened|implemented|superseded|abandoned):/.test(line));
			if (!item.checked && status === "accepted" && !lastEvent?.startsWith("- reopened:")) {
				change(index, lines[index].replace("[ ]", "[x]"), `${id}: tick PLAN.md (Status: accepted)`);
			} else if (!item.checked && (lastEvent?.startsWith("- accepted:") || status === "accepted")) {
				report.push(`${id}: conflicting acceptance records; verify whether the milestone was reopened.`);
			} else if (item.checked && status && status !== "accepted" && !retired) {
				report.push(`${id}: checked but Status: ${status}; verify sign-off.`);
				continue;
			}
			if (item.checked || retired) {
				if (unresolved) report.push(`${id}: retired with unanswered interview questions; review before archiving.`);
				else if (scope && scope.includes("\n")) repairs.push({ label: `${id}: move remaining FUTURE.md section to HISTORY.md`, apply(after) {
					const text = after["FUTURE.md"]!;
					const range = sectionRange(text, id)!;
					const rest = text.split(/\r?\n/);
					const moved = rest.splice(range.start, range.end - range.start);
					after["FUTURE.md"] = rest.join(text.includes("\r\n") ? "\r\n" : "\n");
					const log = after["HISTORY.md"] ?? "# History\n";
					const target = sectionRange(log, id);
					const body = moved.slice(target ? 1 : 0).join("\n").trim();
					if (!body || (target && section(log, id)?.includes(body))) return;
					const output = log.split(/\r?\n/);
					output.splice(target?.end ?? output.length, 0, "", ...body.split("\n"), "");
					after["HISTORY.md"] = output.join(log.includes("\r\n") ? "\r\n" : "\n");
				} });
				else if (!archived) report.push(`${id}: no archived scope in HISTORY.md.`);
				continue;
			}
			if (!scope) report.push(`${id}: open milestone has no FUTURE.md section.`);
			if (status !== "accepted" && (delivered.has(id) || status === "implemented")) {
				report.push(`${id}: delivery or implementation recorded; check whether acceptance is outstanding.`);
			}
			if (progress?.review && !unresolved && ["pending", "in-progress"].includes(item.fields.Interview ?? "")) {
				for (let i = index + 1; i < lines.length && !/^\S/.test(lines[i]); i++) {
					if (/^\s+Interview:/.test(lines[i])) change(i, "  Interview: review", `${id}: align Interview with saved review`);
				}
			} else if (item.fields.Interview === "review" && (!progress?.review || unresolved)) {
				report.push(`${id}: interview marked reviewed but its summary is missing or questions remain.`);
			}
		} catch (error) { report.push(`${id}: ${error}`); }
	}
	for (const { line } of markdownLines(future.split(/\r?\n/))) {
		const id = /^## (\S+) - /.exec(line)?.[1];
		if (id && !items.has(id) && !["Follow-ups", "Intake", "Refinements"].includes(id)) {
			report.push(`${id}: FUTURE.md section without a matching plan entry.`);
		}
	}
	return { report, repairs };
}
