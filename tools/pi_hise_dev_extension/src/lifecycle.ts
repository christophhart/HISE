import { markdownLines } from "./documents";
import type { Item } from "./roadmap";

export const states = ["Active", "Paused", "Completed", "Abandoned"] as const;
export type ProjectStatus = typeof states[number];

function statusField(plan: string) {
	let field: { index: number; status: ProjectStatus } | undefined;
	for (const { line, index } of markdownLines(plan.split(/\r?\n/))) {
		if (/^##\s/.test(line)) break;
		if (!line.startsWith("Project status:")) continue;
		const status = states.find(value => value === line.slice(15).trim());
		if (!status || field) throw new Error("Invalid or repeated Project status in PLAN.md.");
		field = { index, status };
	}
	return field;
}

export function projectStatus(plan: string): ProjectStatus {
	return statusField(plan)?.status ?? "Active";
}

export function setProjectStatus(plan: string, status: ProjectStatus) {
	const field = statusField(plan);
	const lines = plan.split(/\r?\n/);
	const label = `Project status: ${status}`;
	if (field) lines[field.index] = label;
	else if (lines[0].startsWith("# ")) lines.splice(1, 0, "", label);
	else lines.unshift(label, "");
	return lines.join(plan.includes("\r\n") ? "\r\n" : "\n");
}

export function completionHint(plan: string, items: Item[]) {
	return projectStatus(plan) === "Active" && items.length && !outstanding(items).length
		? " All milestones resolved. Consider /complete to review and close the project." : "";
}

export function outstanding(items: Item[]) {
	return items.filter(item => item.invalid || (!item.complete && !/^(abandoned|superseded)$/i.test(item.fields.Status ?? "")));
}
