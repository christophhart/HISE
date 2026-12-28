import { createHash } from "node:crypto";
import { lstatSync, mkdirSync, readFileSync, realpathSync } from "node:fs";
import { join } from "node:path";

export const defaults = { projectRoot: "guidelines/projects", proposalRoot: "guidelines/proposals" };
export const configFile = "hise-dev.json";

export function plainDirectory(root: string, relative: string, create = false) {
	let path = realpathSync(root);
	for (const part of relative.split("/")) {
		path = join(path, part);
		if (create && !lstatSync(path, { throwIfNoEntry: false })) {
			try { mkdirSync(path); }
			catch (error) { if ((error as NodeJS.ErrnoException).code !== "EEXIST") throw error; }
		}
		if (!lstatSync(path).isDirectory()) throw new Error(`Not a plain directory: ${path}`);
	}
	return path;
}

export function validateStorage(root: string, input: unknown) {
	function checked(value: unknown) {
		if (typeof value !== "string") throw new Error("Expected projectRoot and proposalRoot in hise-dev.json.");
		const name = value.replace(/\/$/, "");
		let path = root;
		for (const part of name.split("/")) {
			if (!/^[a-zA-Z0-9_-][a-zA-Z0-9_. -]*$/.test(part) || /[. ]$/.test(part)) {
				throw new Error(`Unsafe repository-relative storage path: ${value}`);
			}
			path = join(path, part);
			const stat = lstatSync(path, { throwIfNoEntry: false });
			if (stat && !stat.isDirectory()) throw new Error(`Not a plain directory: ${path}`);
		}
		return name;
	}
	const config = input as typeof defaults;
	const projectRoot = checked(config?.projectRoot);
	const proposalRoot = checked(config?.proposalRoot);
	const a = projectRoot.toLowerCase() + "/", b = proposalRoot.toLowerCase() + "/";
	if (a.startsWith(b) || b.startsWith(a)) throw new Error("Project and proposal directories must be separate.");
	return { projectRoot, proposalRoot };
}

export function storage(root: string) {
	const path = join(root, configFile);
	const stat = lstatSync(path, { throwIfNoEntry: false });
	if (!stat) throw new Error("Missing hise-dev.json. Run /project-setup first.");
	if (!stat.isFile() || stat.nlink !== 1) throw new Error("Unsafe hise-dev.json");
	return validateStorage(root, JSON.parse(readFileSync(path, "utf8")));
}

export function runtimePath(root: string) {
	const key = createHash("sha256").update(storage(root).projectRoot).digest("hex");
	return `.pi/hise-state/${key}`;
}

export function runtime(root: string) {
	return plainDirectory(root, runtimePath(root), true);
}
