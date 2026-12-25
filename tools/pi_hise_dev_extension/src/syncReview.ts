import type { ExtensionContext } from "@earendil-works/pi-coding-agent";
import { Key, matchesKey, truncateToWidth, wrapTextWithAnsi } from "@earendil-works/pi-tui";

export type SyncChange = { id: string; kind: string; text: string; source?: string };

export function syncSummary(changes: SyncChange[]) {
	const count = new Set(changes.map(change => change.id)).size;
	return `${changes.length} change${changes.length === 1 ? "" : "s"} across ${count} milestone${count === 1 ? "" : "s"}`;
}

export function confirmSync(ctx: ExtensionContext, changes: SyncChange[]): Promise<boolean>;
export function confirmSync(ctx: ExtensionContext, changes: SyncChange[], meta: true): Promise<boolean | "discard">;
export async function confirmSync(ctx: ExtensionContext, changes: SyncChange[], meta = false) {
	const accepted = changes.filter(change => change.kind === "accepted").map(change => change.id);
	const summary = syncSummary(changes);
	const action = accepted.length ? `Apply all and accept ${accepted.join(", ")}?` : "Apply all changes?";
	if (ctx.mode !== "tui") {
		return ctx.ui.confirm(action, changes.map(change => `${change.id} | ${change.kind}\n${change.text}`
			+ (change.source ? `\nSource: ${change.source}` : "")).join("\n\n"));
	}
	const ordered = [...changes].sort((a, b) => a.id.localeCompare(b.id, "en", { numeric: true }));
	const apply = await ctx.ui.custom<boolean | "discard">((tui, theme, keys, done) => {
		let selected = 0;
		let offset = 0;
		let page = 1;
		return {
			invalidate() {},
			handleInput(data: string) {
				if (matchesKey(data, Key.escape)) return done(false);
				if (meta && matchesKey(data, "n")) return done("discard");
				if (meta ? matchesKey(data, "y") : matchesKey(data, Key.enter)) return done(true);
				if (keys.matches(data, "tui.select.pageDown")) offset += page;
				else if (keys.matches(data, "tui.select.pageUp")) offset -= page;
				else if (matchesKey(data, Key.up) || matchesKey(data, Key.down)) {
					selected = (selected + (matchesKey(data, Key.up) ? -1 : 1) + ordered.length) % ordered.length;
					offset = 0;
				} else return;
				tui.requestRender();
			},
			render(width: number) {
				width = Math.max(1, width);
				const rows = Math.max(1, tui.terminal.rows - 10);
				const size = Math.min(ordered.length, 8, Math.max(1, Math.floor(rows / 2)));
				const start = Math.max(0, Math.min(selected - Math.floor(size / 2), ordered.length - size));
				const current = ordered[selected];
				const lines = [theme.bold(meta ? "Apply changes discussed in Meta mode?" : `Sync | ${summary}`), ""];
				for (let i = start; i < start + size; i++) {
					const change = ordered[i];
					const label = `${change.id.padEnd(7)} ${change.kind.padEnd(11)}`;
					const color = i === selected ? "accent" : change.kind === "accepted" ? "warning" : "muted";
					lines.push(theme.fg(color, `${i === selected ? ">" : " "} ${label} ${change.text}`));
				}
				const detail = wrapTextWithAnsi(current.text, width);
				if (current.source) detail.push("", ...wrapTextWithAnsi(meta ? current.source : `Source: ${current.source}`, width)
					.map(line => theme.fg("muted", line)));
				page = Math.max(1, rows - size);
				offset = Math.max(0, Math.min(offset, detail.length - page));
				const more = detail.length > page ? ` | lines ${offset + 1}-${offset + page}/${detail.length}` : "";
				lines.push("", theme.bold(`${selected + 1}/${ordered.length} | ${current.id} | ${current.kind}${more}`),
					...detail.slice(offset, offset + page), "",
					theme.fg("dim", meta ? "Y apply and sync | N discard | Esc cancel | Up/Down browse | PgUp/PgDn diff"
						: "Up/Down browse | PgUp/PgDn details | Enter confirm all | Esc cancel"));
				return lines.map(line => truncateToWidth(line, width));
			},
		};
	}, { blocked: { kind: "question", message: "Review sync changes" } });
	if (meta) return apply;
	return apply === true && ctx.ui.confirm(action, summary);
}
