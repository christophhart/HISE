import { BorderedLoader, type ExtensionContext } from "@earendil-works/pi-coding-agent";

import { truncateToWidth } from "@earendil-works/pi-tui";

export interface Progress {
	advance: (stage: number) => Promise<void>;
	detail: string;
	input: number;
	output: number;
	limit: number;
}

// The loader's animation drives repaints even while the provider has not emitted any text.
export async function withProgress<T>(ctx: ExtensionContext, controller: AbortController, title: string,
	stages: string[], request: (progress: Progress) => Promise<T>): Promise<T> {
	let stage = 0;
	let repaint: (() => void) | undefined;
	const progress: Progress = {
		detail: "", input: 0, output: 0, limit: 0,
		async advance(index) {
			stage = index;
			if (repaint) {
				repaint();
				await new Promise<void>(resolve => setTimeout(resolve, 0));
			}
			if (controller.signal.aborted) throw new Error("Cancelled.");
		},
	};
	if (ctx.mode !== "tui") {
		ctx.ui.notify(title, "info");
		return request(progress);
	}
	const start = Date.now();
	const result = await ctx.ui.custom<{ value: T } | { error: unknown }>((tui, theme, _keys, done) => {
		const loader = new BorderedLoader(tui, theme, title);
		loader.onAbort = () => controller.abort();
		repaint = () => tui.requestRender();
		const render = loader.render.bind(loader);
		loader.render = width => {
			const elapsed = Math.floor((Date.now() - start) / 1000);
			const time = [Math.floor(elapsed / 60), elapsed % 60].map(n => String(n).padStart(2, "0")).join(":");
			const rows = stages.map((label, i) => {
				const active = i === stage;
				const marker = active ? "[>]" : i < stage ? "[x]" : "[ ]";
				return theme.fg(active ? "accent" : "muted", `  ${marker} ${label}`);
			});
			const tokens = progress.limit ? ` | ~${progress.input} in | ~${progress.output} out (limit ${progress.limit})` : "";
			rows.push(`  ${time}${tokens}`, `  ${controller.signal.aborted ? "Cancelling..." : progress.detail}`);
			const lines = render(width).slice();
			lines.splice(1, 0, ...rows.map(row => truncateToWidth(row, width)));
			return lines;
		};
		void Promise.resolve().then(() => request(progress)).then(value => done({ value }), error => done({ error }));
		return loader;
	});
	if ("error" in result) throw result.error;
	return result.value;
}

// Commands run outside an agent turn, so the streaming Working row is not active.
export async function withWorking<T>(ctx: ExtensionContext, controller: AbortController, message: string,
	request: () => Promise<T>): Promise<T> {
	if (ctx.mode !== "tui") {
		ctx.ui.notify(message, "info");
		return request();
	}
	const result = await ctx.ui.custom<{ value: T } | { error: unknown }>((tui, theme, _keys, done) => {
		const loader = new BorderedLoader(tui, theme, message);
		loader.onAbort = () => controller.abort();
		void Promise.resolve().then(request).then(value => done({ value }), error => done({ error }));
		return loader;
	});
	if ("error" in result) throw result.error;
	return result.value;
}
