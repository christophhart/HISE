import type { ExtensionContext } from "@earendil-works/pi-coding-agent";
import { Key, matchesKey, truncateToWidth, wrapTextWithAnsi } from "@earendil-works/pi-tui";
import { details, loadRoadmap, state, type Group, type Item } from "./roadmap";

type Row = { group: Group; depth: number; item?: Item; problem?: string; link?: string }; 

// Treat all document text as plain text, never terminal control sequences.
function plain(line: string) {
	return line.replace(/[\x00-\x1f\x7f-\x9f]/g, " ");
}

export async function browse(ctx: ExtensionContext, root: string, name: string, all = false) {
	const tree = loadRoadmap(root, name);
	const expanded = new Set([tree]);
	const proxies = new Set<Item>();
	await ctx.ui.custom<void>((tui, theme, keys, done) => {
		let rows: Row[] = [];
		let cursor = 0;
		let detail: string[][] | undefined;
		const labels = ["Overview", "Full spec", "Activity", "Relationships"];
		let tab = 0;
		let positions: number[] = [];
		let offset = 0;
		let page = 1;
		let limit = 0;
		let wrapped: string[] = [];
		let wrappedWidth = 0;

		function rebuild() {
			rows = [];
			function visit(group: Group, depth: number) {
				rows.push({ group, depth });
				if (!expanded.has(group)) return;
				for (const problem of group.issues) rows.push({ group, depth: depth + 1, problem });
				for (const link of group.links) rows.push({ group, depth: depth + 1, link });
				for (const item of group.items) {
					rows.push({ group, depth: depth + 1, item });
					if (item.delegate && proxies.has(item)) rows.push({ group, depth: depth + 2, item: item.delegate });
				}
				for (const child of group.children) {
					if (all || child.status === "Active") visit(child, depth + 1);
				}
			}
			visit(tree, 0);
		}
		rebuild();

		function rowText({ group, item, problem, link, depth }: Row, selected: boolean) {
			const prefix = (selected ? "> " : "  ") + "  ".repeat(depth);
			let text: string;
			if (item) {
				const marker = item.complete ? "[x]" : "[ ]";
				const warning = item.issues.length ? " !" : "";
				const status = item.complete ? "" : ` (${state(item)})`;
				const fold = item.delegate ? (proxies.has(item) ? "[-] " : "[+] ") : "";
				const id = item.project === group.name ? item.id : item.key;
				text = `${fold}${marker} ${id}${warning}${status} ${item.title}`;
			} else if (link) text = link.split("\n", 1)[0];
			else if (problem) text = `! ${problem}`;
			else {
				const label = group.name || (all ? "All projects" : "Active projects (--all to include inactive)");
				const status = group.status === "Active" ? "" : ` (${group.status})`;
				const count = group.items.filter(item => item.complete).length;
				const progress = group.items.length ? `  ${count}/${group.items.length}` : "";
				text = `${expanded.has(group) ? "[-]" : "[+]"} ${label}${status}${progress}${group.issues.length ? " !" : ""}`;
			}
			const color = selected ? "accent" : problem || item?.issues.length ? "error" : !item ? "muted"
				: item.complete ? "success" : item.blocked.length ? "warning" : "text";
			return theme.fg(color, plain(prefix + text));
		}

		function render(width: number) {
			if (width < 1) return [];
			page = Math.max(1, Math.min(24, tui.terminal.rows - 8));
			let body: string[];
			let title: string;
			let help: string;
			if (detail) {
				if (wrappedWidth !== width) {
					wrapped = detail[tab].flatMap(line => {
						if (!line) return [""];
						const text = plain(line);
						const styled = /^#{3,6} /.test(text) ? theme.fg("accent", text.replace(/^#+ /, ""))
							: text.startsWith("! ") ? theme.fg("warning", text) : text;
						return wrapTextWithAnsi(styled, width);
					});
					wrappedWidth = width;
				}
				limit = Math.max(0, wrapped.length - page);
				offset = Math.min(offset, limit);
				body = wrapped.slice(offset, offset + page);
				const item = rows[cursor].item;
				title = item ? plain(`${item.id} - ${item.title}`) : rows[cursor].link ? "Relationship" : "Roadmap issue";
				if (detail.length > 1) {
					const tabs = labels.map((label, i) => i === tab ? theme.fg("accent", `[${label}]`)
						: theme.fg("dim", label)).join("   ");
					body.unshift(tabs + (limit ? theme.fg("dim", `   ${offset + 1}-${offset + body.length}/${wrapped.length}`) : ""));
				}
				help = (detail.length > 1 ? "Tab/Shift+Tab switch | " : "") + "Esc back | Up/Down scroll | PgUp/PgDn page";
			} else {
				const start = Math.max(0, Math.min(cursor - Math.floor(page / 2), rows.length - page));
				body = rows.slice(start, start + page).map((row, i) => rowText(row, start + i === cursor));
				title = `${name ? "Roadmap" : "Project graph"}  ${cursor + 1}/${rows.length}  |  Read only`;
				help = "Enter open | Esc close | Up/Down move | Left/Right fold/expand";
			}
			return [theme.fg("accent", title), ...body, theme.fg("dim", help)]
				.map(line => truncateToWidth(line, width));
		}

		function handleInput(data: string) {
			const row = rows[cursor];
			const delta = keys.matches(data, "tui.select.up") ? -1 : keys.matches(data, "tui.select.down") ? 1
				: keys.matches(data, "tui.select.pageUp") ? -page : keys.matches(data, "tui.select.pageDown") ? page : 0;
			if (keys.matches(data, "tui.select.cancel")) {
				if (!detail) return done();
				detail = undefined;
			} else if (detail) {
				if (matchesKey(data, Key.left)) detail = undefined;
				else if (matchesKey(data, Key.tab) || matchesKey(data, Key.shift("tab"))) {
					positions[tab] = offset;
					tab = (tab + (matchesKey(data, Key.tab) ? 1 : -1) + detail.length) % detail.length;
					offset = positions[tab] ?? 0;
					wrappedWidth = 0;
				} else offset = Math.max(0, Math.min(limit, offset + delta));
			} else if (delta) cursor = Math.max(0, Math.min(rows.length - 1, cursor + delta));
			else if (matchesKey(data, Key.left)) {
				if (row.item && proxies.delete(row.item)) rebuild();
				else if (!row.item && !row.problem && !row.link && expanded.delete(row.group)) rebuild();
				else while (cursor > 0 && rows[cursor].depth >= row.depth) cursor--;
			} else if (keys.matches(data, "tui.select.confirm") || matchesKey(data, Key.right)) {
				if (row.item?.delegate && matchesKey(data, Key.right)) {
					if (proxies.has(row.item)) cursor++;
					else { proxies.add(row.item); rebuild(); }
				} else if (row.item || row.problem || row.link) {
					detail = row.item ? details(root, row.item) : [[row.group.name, ...(row.link ?? row.problem!).split("\n")]];
					if (row.item) {
						while (detail.length < 3) detail.push(["No local record."]);
						const links = [...row.item.links, ...row.item.requires.filter(dep => dep.project === row.item!.project)
							.map(dep => `Requires ${dep.id} (${state(dep)})`)];
						detail.push(links.length ? links.flatMap(link => link.split("\n")) : ["No relationships recorded."]);
					}
					positions = [];
					tab = offset = wrappedWidth = 0;
				} else {
					if (!expanded.has(row.group)) expanded.add(row.group);
					else if (matchesKey(data, Key.right)) {
						if (rows[cursor + 1]?.depth > row.depth) cursor++;
					} else expanded.delete(row.group);
					rebuild();
				}
			} else return;
			tui.requestRender();
		}

		return { render, handleInput, invalidate: () => { wrappedWidth = 0; } };
	});
}
