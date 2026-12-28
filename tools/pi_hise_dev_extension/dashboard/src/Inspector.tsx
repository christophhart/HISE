import { useState } from "react";
import Markdown from "react-markdown";
import gfm from "remark-gfm";
import type { Dashboard } from "../snapshot";
import { Progress, projectOf } from "./Graph";

export type Selection = { key: string; path?: string };
type Props = { data: Dashboard; selection: Selection; close: () => void;
	select: (s: Selection) => void; enter: (name: string) => void };

export function Inspector({ data, selection, select, close, enter }: Props) {
	const { key, path } = selection;
	const name = projectOf(key);
	const project = data.projects.find(p => p.name === name);
	const item = project?.items.find(i => i.key === key);
	const idea = data.ideas.find(p => p.key === key);
	const docs = data.docs.filter(d => d.owners.includes(name) || d.path === key);
	const [tab, setTab] = useState(path || (!project && docs.length) ? "Documents" : "Overview");
	const [file, setFile] = useState(path);
	const [full, setFull] = useState(false);
	const [copy, setCopy] = useState("Copy /pickup");
	const doc = docs.find(d => d.path === file) ?? docs[0];
	const edges = data.edges.filter(e => [e.from, e.to].some(k => k === key || (project && !item && projectOf(k) === key)));
	const open = (key: string) => select({ key });
	const jump = (href: string) => {
		if (!doc || /^(?:[a-z]+:|\/\/)/i.test(href)) return;
		const url = new URL(href, new URL(doc.path, location.origin + "/"));
		const target = data.docs.find(d => `/${d.path}` === decodeURIComponent(url.pathname));
		if (target) select({ key: target.owners[0], path: target.path });
	};
	return <aside className={full ? "inspector full" : "inspector"}>
		<header><strong>{key}</strong><button onClick={() => setFull(!full)}>{full ? "Restore" : "Expand"}</button>
			<button onClick={close} aria-label="Close inspector">X</button></header>
		<nav>{["Overview", "Documents", "Links"].map(t => <button key={t} aria-pressed={tab === t}
			onClick={() => setTab(t)}>{t}</button>)}</nav>
		<section className="scroll" key={`${tab}:${file}`}>
			{tab === "Overview" && <>
				<h2>{item?.title ?? name}</h2>
				<p>{project?.purpose ?? idea?.purpose}</p>
				{project && <><Progress items={project.items} />
					<div className="actions"><button onClick={() => enter(name)}>Focus graph</button>
						<button onClick={() => navigator.clipboard.writeText(`/pickup ${name}`)
							.then(() => setCopy("Copied"), () => setCopy(`/pickup ${name}`))}>{copy}</button></div></>}
				{[...(project?.issues ?? []), ...(item?.issues ?? [])].map((s, i) => <p role="alert" key={i}>{s}</p>)}
				{item ? <><b>{item.state}</b>
					{item.owner && <p>Owner: <button onClick={() => open(item.owner!)}>{item.owner}</button></p>}
					{item.blocked.map(k => <p key={k}>Blocked by <button onClick={() => open(k)}>{k}</button></p>)}
					<button onClick={() => open(name)}>All milestones</button></> :
					project?.items.map(i => <button className="row" key={i.key} onClick={() => open(i.key)}>
						<small className={i.state}>{i.key.split("#")[1]} / {i.state}</small>{i.title}</button>)}
			</>}
			{tab === "Links" && <>{!edges.length && <p>No relationships.</p>}
				{edges.map((e, i) => <article key={i}>
					<button onClick={() => open(e.from)}>{e.from}</button> {e.type} <button onClick={() => open(e.to)}>{e.to}</button>
					{e.after && <p>After {e.after}, before {e.before}</p>}
					<p>{e.reason}</p>{e.description}</article>)}
			</>}
			{tab === "Documents" && (doc ? <>
				<select aria-label="Document" value={doc.path} onChange={e => setFile(e.target.value)}>
					{docs.map(d => <option key={d.path} value={d.path}>{d.path.endsWith("/HANDOFF.md") ?
						"HANDOFF.md (local continuation note)" : d.path}</option>)}
				</select>
				<div className="markdown"><Markdown remarkPlugins={[gfm]} skipHtml components={{
					img: ({ alt }) => <span>{alt}</span>,
					a: ({ href, children }) => <a href="#" title={href} onClick={e => {
						e.preventDefault(); if (href) jump(href);
					}}>{children}</a>,
				}}>{doc.text}</Markdown></div>
			</> : <p>No accessible Markdown.</p>)}
		</section>
	</aside>;
}
