import { lazy, Suspense, useEffect, useMemo, useState } from "react";
import { createRoot } from "react-dom/client";
import { ReactFlowProvider } from "@xyflow/react";
import type { Dashboard } from "../snapshot";
import { Graph, Progress } from "./Graph";
import type { Selection } from "./Inspector";
import "@xyflow/react/dist/style.css";
import "./style.css";

const Inspector = lazy(() => import("./Inspector").then(m => ({ default: m.Inspector })));

function Search({ data, query, select }: { data: Dashboard; query: string; select: (s: Selection) => void }) {
	const groups = useMemo(() => {
		const results = new Map<string, { path: string; excerpt: string }[]>();
		for (const doc of data.docs) {
			const index = doc.text.toLowerCase().indexOf(query.toLowerCase());
			if (index < 0 && !doc.path.toLowerCase().includes(query.toLowerCase())) continue;
			for (const owner of doc.owners) {
				if (!results.has(owner)) results.set(owner, []);
				results.get(owner)!.push({ path: doc.path, excerpt: doc.text.slice(Math.max(0, index - 30), index + 90) });
			}
		}
		return results;
	}, [query, data]);
	return <>{!groups.size && <p>No matches</p>}{[...groups].map(([key, docs]) => <section key={key}>
		<h3>{key}</h3>{docs.map(({ path, excerpt }) => <button className="row" key={path}
			onClick={() => select({ key, path })}><b>{path.split("/").pop()}</b><small>{excerpt}</small></button>)}
	</section>)}</>;
}

function Workspace({ data }: { data: Dashboard }) {
	const [query, search] = useState("");
	const [scope, setScope] = useState("Active");
	const [focus, setFocus] = useState("");
	const [selection, select] = useState<Selection>();
	const [info, setInfo] = useState(false);
	const [overview, setOverview] = useState(false);
	const projects = useMemo(() => data.projects.filter(p => scope === "All" || p.status === scope ||
		p.items.some(i => scope === i.state)), [data, scope]);
	const owned = data.projects.flatMap(p => p.items.filter(i => !i.owner));
	const enter = (name: string) => { setFocus(name); select(undefined); setOverview(false); };
	return <main>
		<aside className="sidebar">
			<input type="search" value={query} onChange={e => search(e.target.value)} placeholder="Search all Markdown" />
			<div className="scroll">{query.trim() ? <Search {...{ data, query: query.trim(), select }} /> : <>
				<h3>Repository</h3><Progress items={owned} />
				<select aria-label="Project filter" value={scope} onChange={e => setScope(e.target.value)}>
					{["Active", "All", "Paused", "Completed", "Abandoned", "blocked", "implemented", "open"].map(s =>
						<option key={s} value={s}>{s === "implemented" ? "Awaiting acceptance" : s} projects</option>)}
				</select>
				{projects.map(p => <button key={p.name} className="row" aria-pressed={p.name === focus}
					onClick={() => select({ key: p.name })} onDoubleClick={() => enter(p.name)}>
					{p.name}<Progress items={p.items} /></button>)}
				<h3>Proposals</h3>{data.ideas.filter(p => !p.promoted).map(p => <button className="row" key={p.key}
					onClick={() => select({ key: p.key })}>{p.key.slice(9)}</button>)}
			</>}</div>
		</aside>
		<div className="center">
			<nav><button aria-pressed={!overview} onClick={() => setOverview(false)}>Graph</button>
				<button aria-pressed={overview} onClick={() => setOverview(true)}>Overview</button>
				{!overview && focus && <button onClick={() => enter("")}>Back / {focus}</button>}
				{!overview && <label><input type="checkbox" checked={info} onChange={e => setInfo(e.target.checked)} /> Informational links</label>}
			</nav>
			{data.errors.length > 0 && <details role="alert"><summary>{data.errors.length} roadmap issues</summary>
				{data.errors.map((e, i) => <p key={i}>{e}</p>)}</details>}
			{overview ? <div className="scroll overview">{projects.map(p => <button key={p.name} className="row"
				onClick={() => select({ key: p.name })}><strong>{p.name}</strong><p>{p.purpose}</p>
				<Progress items={p.items} /><small>{p.status} / {p.items.filter(i => i.blocked.length).length} blocked</small>
			</button>)}</div> : <div className="canvas"><ReactFlowProvider>
				<Graph {...{ data, projects, focus, info, enter }} selected={selection?.key ?? ""} select={key => select({ key })} />
			</ReactFlowProvider></div>}
			<footer>{projects.length} projects shown / {owned.length} owned milestones / Double-click a project to focus</footer>
		</div>
		{selection && <Suspense fallback={<p>Loading inspector...</p>}>
			<Inspector key={JSON.stringify(selection)} {...{ data, selection, select, enter }} close={() => select(undefined)} />
		</Suspense>}
	</main>;
}

function App() {
	const [recent, remember] = useState<string[]>(() => JSON.parse(localStorage.getItem("recent") ?? "[]"));
	const [root, setRoot] = useState(decodeURIComponent(location.hash.slice(1)) || recent[0] || "");
	const [input, edit] = useState(root);
	const [data, update] = useState<Dashboard>();
	const [error, fail] = useState("");
	useEffect(() => {
		if (!root) return;
		const controller = new AbortController();
		let version = "", timer: number;
		async function refresh() {
			try {
				const res = await fetch("/snapshot", { method: "POST", headers: { "Content-Type": "application/json" },
					body: JSON.stringify({ input: root, version }), signal: controller.signal });
				if (!res.ok) throw new Error(await res.text());
				if (res.status !== 204) {
					const snapshot = await res.json();
					if (controller.signal.aborted) return;
					update(snapshot.data);
					if (!version) remember(old => [root, ...old.filter(s => s !== root)].slice(0, 10));
					version = snapshot.version;
				}
				fail("");
			} catch (e) {
				if (!controller.signal.aborted) fail(String(e));
			} finally {
				if (!controller.signal.aborted) timer = window.setTimeout(refresh, 3000);
			}
		}
		void refresh();
		return () => { controller.abort(); clearTimeout(timer); };
	}, [root]);
	useEffect(() => localStorage.setItem("recent", JSON.stringify(recent)), [recent]);
	return <><header><b>HISE</b> PROJECTS
		<form onSubmit={e => {
			e.preventDefault();
			if (root === input.trim()) return;
			update(undefined); fail(""); setRoot(input.trim());
			history.replaceState(null, "", `/#${encodeURIComponent(input.trim())}`);
		}}><input list="roots" aria-label="Repository folder" value={input} placeholder="Absolute repository folder"
			onChange={e => edit(e.target.value)} /><datalist id="roots">{recent.map(r => <option key={r}>{r}</option>)}</datalist>
			<button>Open</button></form><small>READ ONLY</small></header>
		{error && <div role="alert">{data ? "Refresh failed. Showing last snapshot. " : ""}{error}</div>}
		{data && <Workspace key={data.root} data={data} />}</>;
}
createRoot(document.getElementById("root")!).render(<App />);
