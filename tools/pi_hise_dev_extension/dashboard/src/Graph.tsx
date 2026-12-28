import { useEffect, useMemo, useState } from "react";
import { Background, Controls, Handle, MarkerType, Position, ReactFlow, useReactFlow,
	type Edge, type Node, type NodeProps } from "@xyflow/react";
import ELK from "elkjs/lib/elk-api";
import workerUrl from "elkjs/lib/elk-worker.min.js?url";
import type { Dashboard, Milestone, Project } from "../snapshot";

const elk = new ELK({ workerUrl });
const width = 228, height = 94;
export const projectOf = (key: string) => key.split("#")[0];

export function Progress({ items }: { items: Milestone[] }) {
	const count = (state: string) => items.filter(i => i.state === state).length;
	const fraction = (n: number) => `${100 * n / (items.length || 1)}%`;
	return <div className="progress">
		<div className="track"><i style={{ width: fraction(count("complete")) }} />
			<i className="implemented" style={{ width: fraction(count("implemented")) }} /></div>
		<small>{count("complete")}/{items.length} accepted / {count("implemented")} built</small>
	</div>;
}

type Card = Node<{ label: string; sub: string; project?: Project; status: string }, "card">;
function CardView({ data, selected }: NodeProps<Card>) {
	return <div className={`card ${selected ? "selected" : ""} ${data.status}`}>
		<Handle type="target" position={Position.Left} />
		<small>{data.sub}</small><strong title={data.label}>{data.label}</strong>
		{data.project && <Progress items={data.project.items} />}
		<Handle type="source" position={Position.Right} />
	</div>;
}
const nodeTypes = { card: CardView };
const colors = { requires: "#90ffb1", delegates: "#8cc6ff", related: "#bbb", extends: "#ffba00",
	maintains: "#dbb1fc", references: "#bababa" };

type Props = { data: Dashboard; projects: Project[]; focus: string; selected: string; info: boolean;
	select: (key: string) => void; enter: (name: string) => void };

function graph({ data, projects, focus, info }: Pick<Props, "data" | "projects" | "focus" | "info">) {
	const cards = new Map<string, Card>();
	const lines = new Map<string, Edge>();
	const items = new Map(data.projects.flatMap(p => p.items.map(i => [i.key, i] as const)));
	function add(key: string) {
		if (cards.has(key)) return;
		const project = data.projects.find(p => p.name === key);
		const item = items.get(key);
		const blocked = project?.items.filter(i => i.blocked.length).length;
		const status = item?.state ?? (blocked ? "blocked" : project?.status ?? "reference");
		const sub = project ? `${project.status} / ${blocked} blocked` : item ? `${key} / ${status}` :
			key.startsWith("proposal:") ? "Proposal" : "Reference";
		cards.set(key, { id: key, type: "card", position: { x: 0, y: 0 }, width, height,
			data: { label: item?.title ?? key.replace(/^proposal:/, ""), sub, project, status } });
	}
	if (focus) data.projects.find(p => p.name === focus)?.items.forEach(i => add(i.key));
	else {
		projects.forEach(p => add(p.name));
		data.ideas.filter(p => !p.promoted).forEach(p => add(p.key));
	}
	for (const { from, to, type } of data.edges) {
		if (!info && type !== "requires" && type !== "delegates") continue;
		const doc = type === "references" || type === "maintains";
		if (focus && projectOf(from) !== focus && (doc || projectOf(to) !== focus)) continue;
		const source = focus || doc ? to : projectOf(to);
		const target = focus ? from : projectOf(from);
		if (source === target || (!focus && (!cards.has(target) || (!doc && !cards.has(source))))) continue;
		add(source);
		add(target);
		const id = JSON.stringify([source, target, type]);
		const color = colors[type];
		lines.set(id, { id, source, target, type: "default", label: type,
			style: { stroke: color, strokeWidth: 1.6, strokeDasharray: type === "requires" ? undefined : "6 4" },
			labelStyle: { fill: color, fontSize: 11 }, labelBgStyle: { fill: "#232323" },
			markerEnd: { type: MarkerType.ArrowClosed, color } });
	}
	return { nodes: [...cards.values()], edges: [...lines.values()] };
}

export function Graph(props: Props) {
	const { data, projects, focus, info, select, enter, selected } = props;
	const model = useMemo(() => graph({ data, projects, focus, info }),
		[data, projects, focus, info]);
	const [layout, setLayout] = useState<{ nodes: Card[]; edges: Edge[] }>();
	const [error, setError] = useState("");
	const { fitView } = useReactFlow();
	useEffect(() => {
		let active = true;
		setError("");
		elk.layout({ id: "@root",  layoutOptions: { "elk.algorithm": "layered", "elk.direction": "RIGHT",
			"elk.layered.spacing.nodeNodeBetweenLayers": "125", "elk.spacing.nodeNode": "22" },
			children: model.nodes.map(({ id }) => ({ id, width, height })),
			edges: model.edges.map(e => ({ id: e.id, sources: [e.source], targets: [e.target] })),
		}).then(result => {
			if (!active) return;
			const coords = new Map(result.children?.map(n => [n.id, { x: n.x!, y: n.y! }]));
			setLayout({ ...model, nodes: model.nodes.map(n => ({ ...n, position: coords.get(n.id)! })) });
		}).catch(e => { if (active) setError(String(e)); });
		return () => { active = false; };
	}, [model]);
	useEffect(() => {
		if (!layout) return;
		const frame = requestAnimationFrame(() => { void fitView({ padding: 0.12, maxZoom: 1 }); });
		return () => cancelAnimationFrame(frame);
	}, [layout, fitView]);
	if (error) return <p role="alert">{error}</p>;
	if (!layout) return <p>Arranging graph...</p>;
	if (!layout.nodes.length) return <p>No matching nodes.</p>;
	return <ReactFlow nodes={layout.nodes.map(n => ({ ...n, selected: n.id === selected }))}
		edges={layout.edges} nodeTypes={nodeTypes} nodesDraggable={false} nodesConnectable={false}
		minZoom={0.05} colorMode="dark" zoomOnDoubleClick={false} onNodeClick={(_, node) => select(node.id)}
		onNodeDoubleClick={(_, node) => { if (node.data.project) enter(node.id); }}>
		<Background gap={18} color="#555" /><Controls showInteractive={false} />
	</ReactFlow>;
}
