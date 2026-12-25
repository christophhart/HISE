import type { ExtensionContext } from "@earendil-works/pi-coding-agent";
import { Key, matchesKey, truncateToWidth, wrapTextWithAnsi } from "@earendil-works/pi-tui";

interface Review { id: string; title: string; review: string }

// Stored reviews are single lines. Split only for display, keeping the complete text available.
function sections(review: string) {
	const labels = /(?:^|\s)(Scope|Decisions|Acceptance(?: criteria| checks)?|Remaining (?:issues?|checks|work)|Open questions|Verification|Risks):\s+/gi;
	const parts = review.split(labels);
	const result = [];
	if (parts[0]) result.push({ label: "Review", body: parts[0] });
	for (let i = 1; i < parts.length; i += 2) result.push({ label: parts[i], body: parts[i + 1] });
	return result;
}

export function confirmImplementation(ctx: ExtensionContext, project: string, items: Review[]) {
	const batch = items.length > 1;
	const title = batch ? `Approve and start all ${items.length} milestones?` : `Approve and start ${items[0].id}?`;
	if (ctx.mode !== "tui") {
		return ctx.ui.confirm(title, items.map(item => `${item.id} - ${item.title}\n\n${item.review}`).join("\n\n"));
	}
	return ctx.ui.custom<boolean>((tui, theme, keys, done) => {
		let selected = 0;
		let offset = 0;
		let page = 1;
		return {
			invalidate() {},
			handleInput(data: string) {
				if (matchesKey(data, Key.escape) || matchesKey(data, "n")) return done(false);
				if (matchesKey(data, "y")) return done(true);
				if (keys.matches(data, "tui.select.pageDown")) offset += page;
				else if (keys.matches(data, "tui.select.pageUp")) offset -= page;
				else if (matchesKey(data, Key.down)) offset++;
				else if (matchesKey(data, Key.up)) offset--;
				else if (batch && (matchesKey(data, Key.left) || matchesKey(data, Key.right))) {
					selected = (selected + (matchesKey(data, Key.left) ? -1 : 1) + items.length) % items.length;
					offset = 0;
				} else return;
				tui.requestRender();
			},
			render(width: number) {
				width = Math.max(1, width);
				const item = items[selected];
				const lines = [theme.bold(title), theme.fg("muted", project), ""];
				if (batch) lines.push(theme.fg("muted", `Batch: ${items.map(row => row.id).join(", ")}`),
					theme.fg("accent", `${selected + 1}/${items.length} | Left/Right browse milestones`));
				const detail = wrapTextWithAnsi(`${item.id} - ${item.title}`, width).map(line => theme.bold(line));
				for (const { label, body } of sections(item.review)) {
					detail.push("", theme.fg("accent", theme.bold(label)));
					for (const sentence of body.split(/(?<=[.!?])\s+(?=[A-Z])/)) {
						const wrapped = wrapTextWithAnsi(sentence, Math.max(1, Math.min(92, width - 4)));
						detail.push(...wrapped.map((line, i) => (i ? "    " : "  - ") + line));
					}
				}
				page = Math.max(1, Math.min(18, tui.terminal.rows - lines.length - 7));
				offset = Math.max(0, Math.min(offset, detail.length - page));
				lines.push(...detail.slice(offset, offset + page), "");
				if (detail.length > page) lines.push(theme.fg("dim",
					`Up/Down or PgUp/PgDn | ${offset + 1}-${offset + page} of ${detail.length}`));
				lines.push(theme.fg("accent", batch ? "[Y] Approve and start ALL" : "[Y] Approve and start")
					+ theme.fg("muted", "    [N/Esc] Stay in chat"));
				return lines.map(line => truncateToWidth(line, width));
			},
		};
	}, { blocked: { kind: "question", message: title } });
}
