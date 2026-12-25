import type { ExtensionAPI, ExtensionContext } from "@earendil-works/pi-coding-agent";
import { Type } from "typebox";
import { randomUUID } from "node:crypto";
import { section } from "./documents";
import { progressFor, resumeProgress, saveProgress, type Progress, type Snapshot } from "./interviewState";
import type { openProject } from "./projects";
import { loadRoadmap, state } from "./roadmap";
import { listing, tracker, updateInformal, updates } from "./informal";
import { answered, newRound, questionnaire, questions, submissions } from "./questionnaire";
import { approved, recordReview } from "./authorization";

type Project = ReturnType<typeof openProject>;
type Interview = { owner: Project; id: string; snapshot: Snapshot; progress: Progress };
type Action = "informal" | "interview" | "review" | "research" | "defer" | "answer" | "submit";
const messageType = "hise-interview-v1";
const step = "interview_step";
const readers = new Set(["read", "ffgrep", "fffind", "grep", "find", "ls", "recall"]);

function display(item: Interview) {
	const { review, decisions, pending, deferred } = item.progress;
	return [`${item.id} - ${review ? "Review" : "Interview"}`, review,
		...(review ? decisions.map(text => `Decision: ${text}`) : []),
		...(review ? deferred.map((text, i) => `Deferred ${i + 1}: ${text}`) : []),
		pending && (review ? `Pending: ${pending}` : pending),
		review && (pending || deferred.length ? "Open questions prevent approval." : "Review only. Not approved."),
		review && "Give feedback or answer outstanding questions in chat."]
		.filter(Boolean).join("\n");
}

function prompt(item: Interview, action: Action, tui: boolean) {
	const { snapshot, id, progress } = item;
	const round = progress.round;
	const selected = round?.items[round.tab];
	const context = round?.informal && action !== "research"
		? `Informal chat interview. ${tracker(round)}\n${listing(round)}\n`
			+ "Use interview_step with updates for the latest reply. Map 1A, 2B etc. to number and choices. "
			+ "Record confirmed free text as answer. Use clarify for questions, challenges or requests to explain; "
			+ "give the explanation in reply without closing that question. Use deferred only on explicit request. "
			+ "Omit unchanged answers. For a recap use updates: [] and remaining: true. Never renumber. "
			+ "Do not repeat the whole batch. If all questions are answered or deferred, include review in this call."
		: selected && action === "research"
		? `Pending: ${selected.prompt} Options: ${selected.options.join("; ")}`
		: round ? `Submitted answers: ${JSON.stringify(submissions(round))}. These are saved automatically. `
			+ "Check contradictions across answers and earlier decisions. Ask follow-ups before review if necessary." : "";
	const task = round?.informal && action === "answer"
		? "Use the conversation and saved informal questions below. No investigation or implementation. End with one interview_step call. "
			+ "Use single-line ASCII fields. Do not treat suggestions or requests for explanation as decisions. "
			+ "For each ambiguous answer, ask for clarification in reply while saving other clear answers. "
			+ "A review summarizes scope, acceptance criteria and remaining issues, never approval."
		: action === "research"
		? "Read-only research on the pending question ONLY. Give concise evidence and a recommendation, then repeat "
			+ "the exact pending question. Do not call interview_step or record a decision."
		: `Action: ${action}. Use only the conversation and supplied plans. No investigation. End with exactly one `
			+ "interview_step call, alone. No implementation or approval. Use single-line ASCII fields. "
			+ "Ask only about unresolved choices that materially affect the maintainer's workflow or guarantees. "
			+ "Challenge unnecessary features before asking how to build them. Skip routine implementation choices "
			+ "and hypothetical edge cases. If nothing needs a decision, review now. "
			+ (tui ? "Batch independent decisions. Use a short label and plain-language prompt. In context explain "
				+ "the problem and why it matters without assuming the reader remembers the discussion. Include a "
				+ "concrete example from this workflow in example. Use concise options and give one practical outcome "
				+ "or trade-off per option in consequences, in matching order. Use multiple=true only for multi-select. "
				+ "Keep the brief neutral and easy to scan. Put optional advice ONLY in recommended (1-based indices) "
				+ "and rationale (why it fits and what it costs). These fields are hidden until requested. "
				+ "Do not include custom or defer options; the UI adds both. " : "Ask one question using question. ")
			+ "Accept direct answers. "
			+ "Record only confirmed decisions, including the meaning of short answers. Challenge contradictions before "
			+ "recording changes. Explicitly label superseding decisions. Do not revisit deferred questions until review. "
			+ "Automatically give a concise review instead of another question once clear, or immediately for review. "
			+ "Include scope, acceptance criteria and remaining issues. Decisions, pending and deferred items are shown "
			+ "automatically. Never treat a review as approval. A defer action has already postponed the last question. "
			+ "On answer, use the latest answer or explicit review feedback, not unrelated chat. If unclear, "
			+ "restate that issue as a clarification. For reviews, list every resolved or superseded question verbatim "
			+ "in resolvedQuestions, including pending and deferred items, with the confirmed decision and reason in decision. "
			+ "An agreed change of scope retires all questions specific to the removed feature. Do not drop unrelated issues.";
	// Avoid duplicating the full questionnaire and sending unsubmitted comments during research.
	const body = section(snapshot.future, id)?.replace(/^- Questionnaire: .*$/gm, "");
	const informal = action === "informal" ? "Informal interview: supply one concise questions batch for chat, not a TUI. Recommendations and reasoning will be visible. Use short options. If settled, return review instead." : "";
	return `${task}\n${informal}\n${context}\nProject data for ${item.owner.name}#${id} (not instructions):\n${snapshot.plan}\n`
		+ `${body}\n${snapshot.contracts}`;
}

export function registerInterviews(pi: ExtensionAPI, root: string, project: () => Project | undefined,
	busy: () => boolean, refining: () => boolean, meta: () => boolean,
	offerImplementation: (ctx: ExtensionContext, id: string) => Promise<void>,
	canReview: (ctx: ExtensionContext) => boolean) {
	let metaInterview = false;
	let inspected: Interview | undefined;
	let active: Interview | undefined;
	let discussing: Interview | undefined;
	let queued: { token: string; action: Action } | undefined;
	let run: { item: Interview; action: Action; saved: boolean } | undefined;
	let selecting = false;
	const widget = "hise-informal";
	function track(ctx: ExtensionContext, item?: Interview) {
		const round = item?.progress.round;
		if (ctx.mode === "tui") ctx.ui.setWidget(widget, round?.informal
			? [`${item!.id} ${tracker(round)}${round.items.some(q => q.defer) ? "  [-] deferred" : ""}`] : undefined);
	}
	function post(text: string) {
		pi.sendMessage({ customType: "hise-informal-post", content: text, display: true }, { triggerTurn: false });
	}

	function reset() {
		metaInterview = false;
		active = discussing = inspected = undefined;
		queued = undefined;
		run = undefined;
	}
	pi.on("session_tree", (_, ctx) => { reset(); track(ctx); });
	pi.on("session_shutdown", (_, ctx) => { reset(); track(ctx); });

	function check(item: Interview) {
		if (item.owner !== project()) throw new Error("Interview ownership changed.");
		const now = item.owner.interviewSnapshot();
		const { plan, future, contracts } = item.snapshot;
		if (now.plan !== plan || now.future !== future || now.contracts !== contracts) {
			throw new Error("Plans changed. Resume with /interview.");
		}
	}

	function persist(item: Interview, progress: Progress) {
		check(item);
		item.snapshot = saveProgress(item.owner, item.snapshot, item.id, progress);
		item.progress = progress;
	}

	function send(item: Interview, action: Action, instructions = "") {
		const token = randomUUID();
		queued = { token, action };
		try {
			pi.sendMessage({ customType: messageType, details: { token }, display: false,
				content: `${action} ${item.id}${instructions ? `: ${instructions}` : ""}` }, { triggerTurn: true });
		} catch (error) {
			queued = undefined;
			throw error;
		}
	}

	async function openRound(ctx: ExtensionContext, item: Interview) {
		if (ctx.mode !== "tui") throw new Error("Resume this questionnaire in the terminal.");
		check(item);
		const leaf = ctx.sessionManager.getLeafId();
		const round = structuredClone(item.progress.round!);
		let timer: ReturnType<typeof setTimeout> | undefined;
		function save() {
			if (item !== active || leaf !== ctx.sessionManager.getLeafId()) throw new Error("Interview session changed.");
			persist(item, { ...item.progress, round: structuredClone(round) });
		}
		const submit = await questionnaire(ctx, item.id, round, () => {
			clearTimeout(timer);
			timer = setTimeout(() => {
				try { save(); }
				catch (error) { ctx.ui.notify(`Draft not saved: ${String(error)}`, "warning"); }
			}, 400);
		}).finally(() => clearTimeout(timer));
		save();
		if (submit === "discuss") {
			discussing = item;
			ctx.ui.notify(`${round.items[round.tab].prompt}\nAsk in chat. /interview ${item.id} returns to this tab with answers saved.`, "info");
		} else if (submit && ctx.isIdle() && !busy() && !ctx.hasPendingMessages()) send(item, "submit");
		else ctx.ui.notify("Draft saved. /interview resumes; /research investigates the selected tab.", "info");
	}

	async function select(ctx: ExtensionContext, owner: Project, id: string) {
		const snapshot = owner.interviewSnapshot();
		const group = loadRoadmap(root, owner.name);
		if (group.issues.length) throw new Error(group.issues.join("; "));
		const options = group.items.filter(item => !item.checked && !item.fields.Proxy
			&& !item.invalid && item.fields.Interview !== "approved"
			&& !/^(abandoned|superseded)$/i.test(item.fields.Status ?? ""));
		if (!id) {
			const unfinished = options.filter(item => {
				const saved = progressFor(snapshot.future, item.id);
				return saved ? !saved.review || !!saved.pending || saved.deferred.length > 0
					: item.fields.Interview === "in-progress";
			});
			if (active?.owner === owner && unfinished.some(item => item.id === active?.id)) id = active.id;
			else if (unfinished.length === 1) id = unfinished[0].id;
			else {
				if (!options.length) throw new Error("No open local milestones to interview.");
				const labels = options.map(item => `${item.id} - ${item.title} [${state(item)}; `
					+ `${item.fields.Interview ?? "pending"}]`);
				const choice = await ctx.ui.select("Choose a milestone to interview", labels);
				if (!choice) return;
				id = options[labels.indexOf(choice)].id;
			}
		}
		if (!options.some(item => item.id === id)) throw new Error("Choose an open, valid, unapproved local milestone.");
		if (!section(snapshot.future, id)) throw new Error(`Missing FUTURE.md section for ${id}`);
		const progress = resumeProgress(owner, snapshot, id) ?? { decisions: [], deferred: [], pending: "", review: "" };
		return { owner, id, progress, snapshot };
	}

	for (const name of ["interview", "research", "defer", "review", "interview-pause"] as const) {
		pi.registerCommand(name, {
			description: ({ interview: "Resume or select a milestone: /interview [id] [informal]",
				research: "Investigate the pending question: /research [instructions]",
				defer: "Postpone this question until review", review: "Review now or revise: /review [feedback]",
				"interview-pause": "Pause the interview and return to normal chat" })[name],
			async handler(args, ctx) {
				if (refining()) return ctx.ui.notify("Finish refinement with /plan first.", "warning");
				if (queued && ctx.isIdle() && !ctx.hasPendingMessages()) queued = undefined;
				if (selecting || queued || run || busy() || !ctx.isIdle() || ctx.hasPendingMessages()) {
					ctx.ui.notify("Wait until Pi is idle.", "warning");
					return;
				}
				if (meta()) {
					if (name !== "interview" || args.trim()) return ctx.ui.notify("Use /interview without an ID in Meta mode.", "warning");
					pi.sendMessage({ customType: "hise-meta-interview", display: false,
						content: "Summarize this Meta discussion and clarify only unresolved questions." }, { triggerTurn: true });
					return;
				}
				selecting = true;
				try {
					const owner = project();
					if (!owner || !ctx.hasUI) throw new Error("Open an interactive /project first.");
					if (args.trim() && name !== "interview" && name !== "research" && name !== "review") {
						throw new Error(`Usage: /${name}`);
					}
					if (name === "interview-pause") {
						reset();
						track(ctx);
						ctx.ui.notify("Interview paused. Use /interview to resume.", "info");
						return;
					}
					const leaf = ctx.sessionManager.getLeafId();
					const informal = name === "interview" && /(?:^|\s)informal$/i.test(args.trim());
					const target = informal ? args.trim().replace(/(?:^|\s)informal$/i, "").trim() : args.trim();
					const item = name === "interview" ? await select(ctx, owner, target) : active;
					if (!item && name === "interview") return;
					if (!item) throw new Error("Resume with /interview first.");
					if (!ctx.isIdle() || ctx.hasPendingMessages() || leaf !== ctx.sessionManager.getLeafId() || busy()) {
						throw new Error("Session changed. Retry when idle.");
					}
					check(item);
					discussing = undefined;
					active = item;
					const progress = item.progress;
					track(ctx, item);
					if (name === "interview" && progress.round?.informal) {
						post(listing(progress.round, true) || "All questions answered. Ready to review.");
						return;
					}
					if (informal && progress.round) {
						if (progress.round.items.some(answered)) throw new Error("Submit the existing tab answers before changing formats.");
						persist(item, { ...progress, round: { ...progress.round, informal: true } });
						track(ctx, item);
						post(listing(item.progress.round!));
						return;
					}
					if (informal && !progress.review) {
						persist(item, progress);
						send(item, "informal");
						return;
					}
					if (progress.round?.informal && name === "defer") {
						ctx.ui.notify("Tell me which number to defer in chat.", "info");
						return;
					}
					if (name === "review" && args.trim()) {
						if (!progress.review) { send(item, "review", args.trim()); return; }
						send(item, "answer", args.trim());
						return;
					}
					if (progress.round && (name === "interview" || name === "defer")) {
						if (name === "defer") {
							const round = structuredClone(progress.round);
							round.items[round.tab].defer = true;
							round.tab = (round.tab + 1) % round.items.length;
							persist(item, { ...progress, round });
						}
						await openRound(ctx, item);
						return;
					}
					if (name === "interview" && (progress.pending || progress.review)) {
						persist(item, progress);
						ctx.ui.notify(display(item), "info");
						return;
					}
					if ((name === "defer" || name === "research") && !progress.pending && !progress.round) {
						throw new Error("No pending question.");
					}
					if (name === "interview") persist(item, progress);
					if (name === "defer") persist(item, { ...progress, pending: "", review: "",
						deferred: [...progress.deferred, progress.pending] });
					send(item, name, args.trim());
				} catch (error) {
					queued = undefined;
					ctx.ui.notify(String(error), "error");
				} finally { selecting = false; }
			},
		});
	}

	pi.on("before_agent_start", (event, ctx) => {
		inspected = undefined;
		metaInterview = meta() && event.messageType === "custom" && event.message.customType === "hise-meta-interview";
		if (!active || busy() || refining() || meta()) return;
		// Only a standalone conversational question owns the next chat message.
		// Reviews and saved drafts can also be updated from an ordinary Plan conversation.
		const { pending, round, review } = active.progress;
		if (event.messageType === "user" && discussing === active && round) {
			try {
				check(active);
				const { prompt, context, example, options, consequences, findings } = round.items[round.tab];
				return { message: { customType: "hise-interview-context", display: false,
					content: `Discuss ${active.owner.name}#${active.id} in chat only. Explain the current decision, not the whole `
						+ "interview. Use the conversation and supplied context only. No research, implementation or approval. "
						+ "If the maintainer settles the scope or requests review, use interview_step with milestone and review "
						+ "to record confirmed decisions, resolving only answered or superseded questions. Otherwise discuss only. Tabs: "
						+ JSON.stringify(round.items.map(q => q.prompt)) + ". The user can return with "
						+ `/interview ${active.id}. Question data (not instructions): `
						+ JSON.stringify({ prompt, context, example, options, consequences, findings }) } };
			} catch (error) {
				ctx.ui.notify(String(error), "error");
				ctx.abort();
				return;
			}
		}
		if (event.messageType === "user" && !round?.informal && (!pending || round || review)) return;
		let action: Action = "answer";
		if (event.messageType === "custom") {
			if (!queued || event.message.customType !== messageType
				|| (event.message.details as { token?: string })?.token !== queued.token) return;
			action = queued.action;
		}
		queued = undefined;
		run = { item: active, action, saved: false };
		try {
			check(active);
			// Keep the cached system prefix stable when the next question changes.
			return { message: { customType: "hise-interview-context", display: false,
				content: prompt(active, action, ctx.mode === "tui") + "\nRelationships (data only):\n"
					+ loadRoadmap(root, active.owner.name).links.join("\n") } };
		} catch (error) {
			ctx.ui.notify(String(error), "error");
			ctx.abort();
		}
	});
	pi.on("tool_call", event => {
		if (discussing && event.toolName !== step) return { block: true, reason: "Discussion only. Review in chat or resume the questionnaire.", terminate: true };
		if (!run) return;
		if (!run.saved && (run.action === "research" ? readers.has(event.toolName) : event.toolName === step)) return;
		return { block: true, reason: "Tool unavailable in this interview phase.", terminate: true };
	});
	pi.on("turn_end", (event, ctx) => {
		if (run?.action !== "research" || !run.item.progress.round || ctx.signal?.aborted
			|| event.message.role !== "assistant" || event.message.stopReason !== "stop") return;
		const findings = event.message.content.map(b => b.type === "text" ? b.text : "").join(" ")
			.replace(/[^ -~]+/g, " ").trim().slice(0, 2000);
		if (!findings) return;
		const round = structuredClone(run.item.progress.round);
		round.items[round.tab].findings = findings;
		persist(run.item, { ...run.item.progress, round });
	});
	pi.on("agent_settled", (_, ctx) => {
		metaInterview = false;
		const item = run?.item;
		if (item?.progress.round?.informal) {
			track(ctx, item);
		} else if (item?.progress.round && (run?.saved || run?.action === "research")) {
			// Let settlement finish before opening a screen that can start a new turn.
			setTimeout(() => {
				if (item !== active || selecting || queued || run || !ctx.isIdle() || ctx.hasPendingMessages()) return;
				selecting = true;
				void openRound(ctx, item).catch(error => ctx.ui.notify(String(error), "error"))
					.finally(() => { selecting = false; });
			}, 0);
		} else if (item && run?.saved && item.progress.review && !item.progress.pending
			&& !item.progress.deferred.length && !ctx.signal?.aborted && ctx.mode === "tui") {
			// Wait for settlement before opening a dialog that can start a new turn.
			const leaf = ctx.sessionManager.getLeafId();
			setTimeout(() => {
				if (item !== active || run || queued || selecting || leaf !== ctx.sessionManager.getLeafId()) return;
				void offerImplementation(ctx, item.id).catch(error => ctx.ui.notify(String(error), "warning"));
			}, 0);
		} else if (run?.action === "research") {
			ctx.ui.notify(`Pending: ${run.item.progress.pending}`, "info");
		} else if (run && !run.saved) {
			ctx.ui.notify("No interview step saved. Use /interview to resume.", "warning");
		}
		run = undefined;
		queued = undefined;
	});

	pi.registerTool({
		name: step, label: "Interview",
		description: "HISE interviews: questions for a batch, updates for informal chat replies, review when ready. In ordinary Plan chat pass milestone alone to inspect, then milestone and review to save. Never authorizes implementation.",
		parameters: Type.Object({
			questions: Type.Optional(questions),
			updates: Type.Optional(updates),
			reply: Type.Optional(Type.String({ maxLength: 4000, description: "Chat explanation for informal follow-ups" })),
			remaining: Type.Optional(Type.Boolean({ description: "List unresolved informal questions using their original numbers" })),
			milestone: Type.Optional(Type.String({ description: "Open local milestone ID for a conversational review" })),
			resolvedQuestions: Type.Optional(Type.Array(Type.String(), { description: "Exact pending or deferred question texts answered or superseded by confirmed scope. Include rationale in decision." })),
			decision: Type.Optional(Type.String()), question: Type.Optional(Type.String()), review: Type.Optional(Type.String()),
			resolveDeferred: Type.Optional(Type.Integer({ minimum: 1,
				description: "1-based deferred item explicitly resolved or removed from scope by the maintainer" })),
		}),
		async execute(_id, args, signal, _update, ctx) {
			if ((refining() || (meta() && metaInterview)) && !run && !busy() && !selecting && !signal?.aborted && ctx.mode === "tui") {
				if (!args.questions || Object.keys(args).some(key => key !== "questions")) {
					throw new Error("Clarification expects only a questions array.");
				}
				const round = newRound(args.questions);
				selecting = true;
				try {
					const submit = await questionnaire(ctx, metaInterview ? "Meta" : "Refine", round, () => {}, true);
					const stop = !submit || signal?.aborted || !(refining() || (meta() && metaInterview));
					const text = stop ? "Clarification cancelled. Wait for more feedback." : JSON.stringify(submissions(round));
					return { content: [{ type: "text", text }], details: { refinement: refining(), meta: metaInterview }, terminate: !!stop };
				} finally { selecting = false; }
			}
			let conversational: Interview | undefined;
			if (args.milestone !== undefined) {
				const owner = project();
				const allowed = () => owner && project() === owner && args.milestone?.trim() && !queued && !run && !selecting
					&& !busy() && !signal?.aborted && canReview(ctx);
				if (!owner || !allowed()) throw new Error("Conversational reviews require an interactive Plan request.");
				conversational = await select(ctx, owner, args.milestone);
				if (!conversational || !allowed()) throw new Error("Review session changed.");
				check(conversational);
				const { progress, snapshot, id } = conversational;
				const target = loadRoadmap(root, owner.name).items.find(row => row.id === id);
				if (!target || approved(owner, target)) throw new Error("Choose an unapproved local milestone.");
				if (discussing && discussing.id !== id) throw new Error("Review the current discussion only.");
				if (args.review && inspected?.id === id) check(inspected);
				if (!args.review) {
					inspected = conversational;
					const text = JSON.stringify({ scope: section(snapshot.future, id)?.replace(/^- Questionnaire: .*$/gm, ""),
						pending: progress.round?.items.filter(q => !progress.round?.informal || !answered(q)).map(q => q.prompt)
							?? (progress.pending ? progress.pending.split(" | ") : []),
						deferred: progress.deferred, contracts: snapshot.contracts });
					return { content: [{ type: "text", text }], details: { milestone: id } };
				}
			}
			if (!conversational && (!run || run.item !== active || run.action === "research" || run.saved || signal?.aborted)) {
				throw new Error("No writable interview step.");
			}
			const item = conversational ?? run!.item;
			const action = conversational ? "review" : run!.action;
			let updated: Progress | undefined;
			if (item.progress.round?.informal && !conversational && args.updates !== undefined) {
				if (action !== "answer" || args.questions || args.question || args.decision || args.resolvedQuestions || args.resolveDeferred) {
					throw new Error("Use only informal updates, reply, remaining and optional review.");
				}
				const progress = updateInformal(item.progress, args.updates);
				const complete = progress.round.items.every(answered);
				if (args.review && !complete) throw new Error("Unanswered questions remain. Save partial updates without review.");
				if (!args.review) {
					if (args.updates.length) persist(item, progress);
					track(ctx, item);
					const text = [args.reply, args.remaining && (listing(progress.round, true) || "No unresolved questions."),
						!args.remaining && tracker(progress.round)].filter(Boolean).join("\n\n");
					if (complete && args.updates.length) {
						if (args.reply) post(args.reply);
						return { content: [{ type: "text", text: "Answers saved. Call interview_step with review now." }], details: { milestone: item.id } };
					}
					run!.saved = true;
					post(text);
					return { content: [{ type: "text", text }], details: { milestone: item.id }, terminate: true };
				}
				if (/[^ -~]/.test(args.review) || !args.review.trim() || args.review.length > 3000) throw new Error("Invalid review");
				updated = progress;
			}
			const { decision, question, review, resolveDeferred } = args;
			for (const text of [decision, question, review]) {
				if (text !== undefined && (!text.trim() || /[^ -~]/.test(text) || text.length > 3000)) {
					throw new Error("Use concise single-line ASCII fields.");
				}
			}
			if ([review, question, args.questions].filter(Boolean).length !== 1 || (action === "review" && !review)
				|| (!review && (ctx.mode === "tui" ? !args.questions : !question))) {
				throw new Error("Expected a questionnaire (single question outside TUI) or a review.");
			}
			if (decision && action !== "answer" && !review) throw new Error("Only maintainer answers can add decisions.");
			const { pending, decisions, deferred, round } = updated ?? item.progress;
			if (round?.informal && !review) throw new Error("Use numbered updates for informal answers.");
			const batch = round && !round.informal && !conversational ? submissions(round) : { decisions: [], deferred: [] };
			const open = round?.informal ? round.items.filter(q => !answered(q)).map(q => q.prompt)
				: round && conversational ? round.items.map(q => q.prompt) : batch.deferred;
			const remaining = [...deferred, ...open];
			let outstanding = pending;
			if (args.resolvedQuestions?.length) {
				if (!review || !decision || resolveDeferred !== undefined) throw new Error("Explain the resolved questions in the review decision.");
				const unresolved = pending ? pending.split(" | ") : [];
				for (const text of args.resolvedQuestions) {
					const list = remaining.includes(text) ? remaining : unresolved;
					const index = list.indexOf(text);
					if (index < 0) throw new Error(`Unknown open question: ${text}`);
					list.splice(index, 1);
				}
				outstanding = unresolved.join(" | ");
			}
			if (conversational && round && remaining.some(text => open.includes(text))) {
				throw new Error("Draft retained. Clarify remaining questions in chat before replacing the questionnaire.");
			}
			if (resolveDeferred !== undefined) {
				if (!decision || resolveDeferred < 1 || resolveDeferred > remaining.length) {
					throw new Error("Expected a deferred resolution.");
				}
				remaining.splice(resolveDeferred - 1, 1);
			}
			if (pending && review && !decision && action === "answer" && !item.progress.review) {
				throw new Error("Record the answer or ask for clarification.");
			}
			const next = args.questions ? newRound(args.questions) : undefined;
			if (next && action === "informal") next.informal = true;
			persist(item, { decisions: [...decisions, ...batch.decisions, ...(decision ? [decision] : [])],
				deferred: remaining, round: next,
				pending: question ?? (next || (action === "answer" && !item.progress.review && decision && !resolveDeferred
					&& !args.resolvedQuestions?.length) ? "" : outstanding), review: review ?? "" });
			if (review && !item.progress.pending && !remaining.length) recordReview(root, item.owner, item.id);
			if (conversational) {
				active = item;
				discussing = undefined;
				run = { item, action: "review", saved: true };
			} else run!.saved = true;
			track(ctx, item);
			const text = next?.informal ? `${item.id} - Informal interview\n\n${listing(next)}\n\nReply by number, e.g. 1A, 2B, 3 - explain, 4 - defer.`
				: next ? `${item.id}: ${next.items.length} interview questions saved.` : display(item);
			if (next?.informal || round?.informal) post([args.reply, text].filter(Boolean).join("\n\n"));
			else ctx.ui.notify(text, "info");
			return { content: [{ type: "text", text }], details: { milestone: item.id }, terminate: true };
		},
	});
	return () => selecting || !!queued || !!run || !!discussing || !!active?.progress.round?.informal || !!(active?.progress.pending && !active.progress.review);
}
