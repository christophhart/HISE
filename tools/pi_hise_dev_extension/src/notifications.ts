import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { basename } from "node:path";
import { forwardNotice, payload, readKey, sendWindowsToast, type Notice } from "./notificationTransport";

const minimumRunMs = 60_000;
const sourceFile = /\.(?:[ch](?:pp|xx|\+\+)?|cc|hh|inl|inc|m|mm|swift|java|kt|cs|rs|go|[cm]?[jt]sx?|css|scss|html|py|lua|sh|ps1|dsp|snex|hsc)$/i;

export function registerNotifications(pi: ExtensionAPI, project: () => string | undefined) {
	let started: number | undefined;
	let finished = false;
	let delivery: Notice | undefined;
	const sources = new Set<string>();
	function reset() {
		started = undefined;
		finished = false;
		delivery = undefined;
		sources.clear();
	}
	function send(ctx: ExtensionContext, notice: Notice, test = false) {
		// Write from Pi itself so the bell reaches the originating tab, including over SSH.
		if (ctx.mode === "tui" && process.stdout.isTTY) process.stdout.write("\x07");
		const data = payload(notice, ctx.cwd);
		if (process.platform === "win32") {
			const failed = () => ctx.ui.notify("Windows notification failed. Check PowerShell and notification settings.", "warning");
			try { sendWindowsToast(data, false, failed); }
			catch { failed(); }
		} else if (process.platform === "darwin") {
			try {
				const key = readKey();
				if (!key) {
					if (test) ctx.ui.notify("Bell only. No ~/.pi/hise-notify.key configured.", "info");
					return;
				}
				forwardNotice(data, key, status => {
					if (!test) return;
					if (status === 204) ctx.ui.notify("Windows receiver accepted the notification.", "info");
					else if (status === 403) ctx.ui.notify("Check the notification key and both machines' clocks.", "warning");
					else ctx.ui.notify(`Check the Windows receiver and SSH reverse forward (${status || "offline"}).`, "warning");
				});
			} catch {
				if (test) ctx.ui.notify("Check ~/.pi/hise-notify.key and its permissions (chmod 600).", "warning");
			}
		}
	}
	pi.registerCommand("notify", {
		description: "Test the terminal bell and Windows notification after five seconds: /notify test",
		async handler(args, ctx) {
			if (args.trim() !== "test") return ctx.ui.notify("Usage: /notify test", "info");
			if (ctx.mode !== "tui") return ctx.ui.notify("Run /notify test in a terminal.", "info");
			ctx.ui.notify("Switch terminal tabs now. Test notification in 5 seconds.", "info");
			await new Promise(resolve => setTimeout(resolve, 5000));
			send(ctx, { title: "HISE notification test", project: project() ?? basename(ctx.cwd),
				summary: "Click to focus the existing Zed window." }, true);
		},
	});
	pi.on("session_tree", reset);
	pi.on("session_shutdown", reset);
	// Retries and queued continuations may start multiple runs before one final settlement.
	pi.on("agent_start", (_, ctx) => {
		if (ctx.mode !== "tui") return;
		started ??= Date.now();
		finished = false;
	});
	pi.on("tool_result", event => {
		if (started === undefined || event.isError) return;
		const input = event.input as Record<string, unknown>;
		if (event.toolName === "project_action" && input.action === "deliver") {
			const { project, label, summary } = (event.details ?? {}) as Partial<Notice> & { label?: string };
			if (project && label && summary) delivery = { title: "Implementation ready for review",
				project: `${project} #${label}`, summary };
		} else if ((event.toolName === "edit" || event.toolName === "write")
			&& typeof input.path === "string" && sourceFile.test(input.path)) sources.add(input.path);
	});
	pi.on("turn_end", event => {
		finished = event.message.role === "assistant" && event.message.stopReason === "stop";
	});
	pi.on("agent_settled", (event, ctx) => {
		if (started === undefined) return;
		let notice = delivery;
		if (!notice && !event.aborted && finished && sources.size && Date.now() - started >= minimumRunMs) {
			const first = basename([...sources][0]);
			notice = { title: "Source changes ready for review", project: project() ?? basename(ctx.cwd),
				summary: sources.size === 1 ? first : `${first} and ${sources.size - 1} more` };
		}
		reset();
		if (notice) send(ctx, notice);
	});
}
