"""C5.1 source audit, not a runtime catalogue. Run with --write to refresh the reviewed CSV."""
import argparse
import csv
import io
import re
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
LIVE = ROOT / 'hi_scripting/scripting/scriptnode'
DOCS = ROOT / 'hi_dsp_library/node_docs'


def source(path):
	text = path.read_text(encoding='utf-8-sig')
	return re.sub(r'//[^\n]*|/\*.*?\*/', '', text, flags=re.S)


# Reviewed exceptions to the ordinary ID spelling. Keys are registration types, not bare lookup IDs.
ALIASES = {
	'SpecNode': 'specs', 'NeuralNode': 'neural', 'OpNode': 'expr',
	'dynamic_pack_resizer': 'pack_resizer', 'control::sliderbank_editor::NodeType': 'sliderbank',
	'dynamic_cable_pack': 'cable_pack', 'dynamic_cable_table': 'cable_table',
	'conversion_logic::DynamicNodeType': 'converter', 'duplilogic::dynamic::NodeType': 'clone_cable',
	'dynamic_dupli_pack': 'clone_pack', 'faders::NodeType': 'xfader', 'control::xy_editor::NodeType': 'xy',
	'control::resetter_editor::NodeType': 'resetter', 'dynamic_smoother_parameter': 'smoothed_parameter',
	'dynamic_smoother_parameter_unscaled': 'smoothed_parameter_unscaled',
	'dynamic_expression::ControlNodeType': 'cable_expr', 'midi_logic::dynamic::NodeType': 'midi',
	'file_analysers::dynamic::NodeType': 'file_analyser', 'mono_file_player': 'file_player',
	'mono_stretch_player': 'stretch_player', 'waveshapers::dynamic::NodeType': 'snex_shaper',
	'faust::faust_jit_node': 'faust', 'dynamic_send': 'send', 'dynamic_receive': 'receive',
	'GlobalSendNode': 'global_send', 'GlobalReceiveNode': 'global_receive', 'GlobalCableNode': 'global_cable',
	'SingleSampleBlockX': 'framex_block', 'FixedBlockXNode': 'fix_blockx',
}


def public_id(t):
	t = t.removeprefix('node_templates::').removeprefix('wrap::fix<2,')
	t = re.sub(r'^(wrap::data|dp|df)<', '', t)
	name = re.split('[<,>]', t)[0]
	if name in ALIASES:
		return ALIASES[name]
	if name in ('FixedBlockNode', 'SingleSampleBlock', 'OversampleNode', 'freq_split', 'softbypass_switch'):
		n = t.split('<')[1].strip('>')
		return {'FixedBlockNode': f'fix{n}_block', 'SingleSampleBlock': f'frame{n}_block',
			'OversampleNode': 'oversample' if n == '-1' else f'oversample{n}x'}.get(name, name + n)
	if not re.fullmatch(r'(?:(?:control|core)::)?[a-z][a-z0-9_]*', name):
		raise ValueError(f'Unreviewed registration: {t}')
	return name.split('::')[-1]


def types(args):
	depth = 0
	start = 0
	for i, char in enumerate(args + ','):
		depth += (char == '<') - (char == '>')
		if depth == 0 and char == ',':
			yield args[start:i]
			start = i + 1
	if depth:
		raise ValueError(args)


def factories():
	containers = source(LIVE / 'nodes/NodeContainerTypes.h')
	ALIASES.update(re.findall(r'SCRIPTNODE_FACTORY\((\w+),\s*"(\w+)"\s*\)', containers))
	files = [('node_library/HiseNodeFactory.cpp', None), ('dynamic_elements/DynamicRoutingNodes.cpp', 'routing'),
		('nodes/NodeContainer.cpp', 'container'), ('api/StaticNodeWrappers.cpp', 'template')]
	for file, fixed in files:
		text = source(LIVE / file)
		for ctor in re.finditer(r'(?m)^\s*(\w*Factory)::\1\(DspNetwork\*[^)]*\)\s*:\s*NodeFactory\(\w+\)\s*\{', text):
			family = fixed or re.findall(r'namespace (\w+)\s*\{', text[:ctor.start()])[-1]
			depth = 1
			for brace in re.finditer(r'[{}]', text[ctor.end():]):
				depth += 1 if brace.group() == '{' else -1
				if depth == 0:
					break
			if depth:
				raise ValueError(f'Unterminated constructor: {family}')
			body = text[ctor.end():ctor.end() + brace.start()]
			if family == 'template':
				body = body.split('#if USE_BACKEND')[0]
			body = re.sub(r'(?m)^\s*#(?:define|undef).*$', '', body)
			guard = 'USE_BACKEND' if family == 'template' else 'always'
			pattern = r'#(if |else|endif)([^\n]*)|REGISTER_(MONO|POLY)_MATH_NODE\(\s*(\w+)\s*\)|' \
				r'(register\w*Node(?:Raw)?)\s*<([^;]+?)>\s*\(\s*\)'
			seen = 0
			for m in re.finditer(pattern, body):
				op, condition, math, name, method, args = m.groups()
				if op:
					if op == 'if ' and guard == 'always':
						guard = condition.strip()
					elif op == 'else':
						guard = '!' + guard
					elif op == 'endif':
						guard = 'always'
					else:
						raise ValueError(m.group())
					continue
				seen += 1
				if math:
					method = 'registerPolyNode' if math == 'POLY' else 'registerNode'
					args = name + '<1>,' + name + '<NUM_POLYPHONIC_VOICES>'
				parts = list(types(re.sub(r'\s+', '', args)))
				mono = parts[0]
				poly = parts[1] if 'Poly' in method else ''
				voice = 'fallback' if not poly else 'illegal' if 'illegal_poly' in poly else 'same' if mono == poly else 'pair'
				wrapper = {'NodeRaw': 'raw', 'ModNode': 'InterpretedModNode', 'NoProcessNode': 'InterpretedCableNode',
					'Node': 'InterpretedNode'}[method.replace('register', '').replace('Poly', '')]
				yield family + '.' + public_id(mono), guard, wrapper, mono, poly, voice
			if seen != len(re.findall(r'\b(?:register\w*Node\w*|REGISTER_\w+_MATH_NODE)\b', body)):
				raise ValueError('Unparsed registration in ' + family)


def registrations():
	jit = source(ROOT / 'hi_snex/snex_library/snex_jit_NodeLibrary.cpp')
	mapping = source(ROOT / 'hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.cpp')
	a, b = {}, {}
	for voice, family, name, channel in re.findall(
		r'SN_REGISTER_(POLY|MONO)_(?:LIBRARY_NODE|NODE_CHANNEL)\((\w+)::(\w+)'
		r'(?:,\s*LibraryNodeBase::ChannelConfig::(\w+))?\);', jit):
		a[family + '.' + name] = voice + '/' + (channel or 'StereoMono')
	for voice, family, name, channel in re.findall(
		r'(?m)^\s*REGISTER_NATIVE_(MONO|POLY)\((\w+), (\w+), (?:NativeNodeFunctionMap::)?(\w+)\)', mapping):
		b[family + '.' + name] = voice + '/' + channel
	if len(a) != len(re.findall(r'(?m)^\s*SN_REGISTER_', jit)) or len(b) != len(
		re.findall(r'(?m)^\s*REGISTER_NATIVE_', mapping)):
		raise ValueError('Unparsed or duplicate SNEX registration')
	if 'GlobalMod<NUM_POLYPHONIC_VOICES>>(&c, "core::global_mod", numChannels)' in jit:
		a['core.global_mod'] = 'POLY/StereoMono'
	if mapping.count('result.emplace("core::global_mod<') == 2 and len(re.findall(
		r'getCachedNativeNodeInfo<GlobalMod<\w+>, StereoMono>', mapping)) == 2:
		b['core.global_mod'] = 'POLY/StereoMono'
	if 'core.global_mod' not in a.keys() & b.keys():
		raise ValueError('Review explicit global_mod registrations')
	return a, b


def catalogue_records():
	# Only the construction idioms in createBuiltin and its family helpers, not arbitrary C++.
	body = source(DOCS / 'Helpers.cpp').split('Result Catalogue::createBuiltin(')[1]
	for family in re.findall(r'catalogue\.add(\w+)\(\)', body):
		body += source(DOCS / 'metadata' / (family + '.cpp'))
	aliases = dict(re.findall(r'using (\w+) = (?:wrap::(?:data<|fix<\d+,\s*))?(\w+::\w+)', body))
	paths = set()
	for family, t in re.findall(r'(?:Factory\{\s*"(\w+)"\s*\}|maths)\.(?:node|registeredNode)<'
			r'(?:wrap::data<)?([\w:]+)', body):
		ns, name = aliases.get(t, t).split('::')
		if ns != (family or 'math'):
			raise ValueError(t)
		paths.add(ns + '.' + name)
	paths.update(re.findall(r'(?:networkNode\(|Factory::declaration\(|chain.factoryPath = )"([\w.]+)"', body))
	for ids, prefix in re.findall(r'for \(auto id : \{([^}]+)\}\)\s*\{?\s*(?:auto& n = )?networkNode\('
			r'(?:String\("(\w+\.)"\) \+ )?id\)', body):
		paths.update(prefix + name for name in re.findall(r'"([\w.]+)"', ids))
	return paths


def structural_route(path, records):
	if path in records:
		return 'record'
	if path.startswith('template.'):
		return 'recipe'
	if path in ('core.faust', 'math.neural', 'core.snex_node', 'core.snex_osc', 'core.snex_shaper'):
		return 'host source/model'
	if path.startswith('container.'):
		name = path.split('.')[1]
		if re.fullmatch(r'oversample(?:(2|4|8|16)x)?', name):
			return 'via wrap.oversample'
		if re.fullmatch(r'fix(8|16|32|64|128|256)_block', name):
			return 'via wrap.fix_block'
		if name in ('frame1_block', 'frame2_block'):
			return 'via wrap.frame'
		if name in ('split', 'multi', 'modchain', 'offline', 'soft_bypass'):
			return 'composition'
		if name == 'clone':
			return 'deferred clone'
		if name in ('dynamic_blocksize', 'fix_blockx', 'framex_block', 'midichain', 'no_midi', 'repitch', 'sidechain'):
			return 'network container'
	raise ValueError('Unreviewed factory: ' + path)


def report():
	rows = sorted(factories())
	paths = {row[0] for row in rows}
	jit, table = registrations()
	records = catalogue_records()
	if jit != table or not jit.keys() <= records:
		raise ValueError('Review native bindings against the catalogue and JIT')
	recipes = ROOT / 'tools/snex_compiler/graph_tests/templates'
	if {'template.' + f.stem for f in recipes.glob('*.snex')} != {p for p in paths if p.startswith('template.')}:
		raise ValueError('Review recipe coverage')
	live = source(LIVE / 'api/DspNetwork.cpp')
	families = set(re.findall(r'ownedFactories\.add\(new (\w+)::Factory\(this\)', live))
	for name, factory in [('container', 'NodeContainerFactory'), ('template', 'TemplateNodeFactory')]:
		if f'ownedFactories.add(new {factory}(this))' in live:
			families.add(name)
	if families != {path.split('.')[0] for path in paths}:
		raise ValueError('Review DspNetwork factory ownership')
	config = ROOT / 'tools/hizywizard/Scriptnode.hizy'
	settings = dict(line.split(' = ', 1) for line in config.read_text().splitlines() if ' = ' in line)
	root = (config.parent / settings['ROOT_DIR']).resolve()
	excluded = [root / path for path in settings['EXCLUDE'].split()]
	help_locations = {}
	for folder in settings['INPUT'].split():
		for pattern in settings['FILE_PATTERNS'].split():
			for file in (root / folder).rglob(pattern):
				if any(path in file.parents for path in excluded):
					continue
				for name in re.findall(r'/\*\*\s*@node\s+([\w.]+)', file.read_text(encoding='utf-8')):
					if name in help_locations:
						raise ValueError(f'Duplicate @node {name}: {help_locations[name]} and {file}')
					help_locations[name] = file
	help_ids = set(help_locations)
	if (records | jit.keys() | table.keys() | help_ids) - paths:
		raise ValueError((records | jit.keys() | table.keys() | help_ids) - paths)
	if Counter(row[0] for row in rows) != Counter(paths) + Counter({'core.faust': 1}):
		raise ValueError('Review duplicate paths and guards')
	out = io.StringIO()
	writer = csv.writer(out, lineterminator='\n')
	writer.writerow('factoryPath guard wrapper mono poly voice DSL JIT native help'.split())
	for path, *fields in rows:
		dsl = structural_route(path, records)
		writer.writerow([path, *fields, dsl, jit.get(path, 'missing'), table.get(path, 'missing'),
			'@node' if path in help_ids else 'missing'])
	counts = defaultdict(list)
	for family in sorted({p.split('.')[0] for p in paths}):
		for group in [paths, records, jit, table, help_ids]:
			counts[family].append(sum(p.startswith(family + '.') for p in group))
		print(family, *counts[family])
	print('total', *map(sum, zip(*counts.values())), 'variants', len(rows))
	print('SNEX differences:', sorted(k for k in jit.keys() | table.keys() if jit.get(k) != table.get(k)))
	return out.getvalue().encode('ascii')


if __name__ == '__main__':
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument('--write', action='store_true')
	path = HERE / 'native-factories.csv'
	args = parser.parse_args()
	data = report()
	if args.write:
		path.write_bytes(data)
	elif path.read_bytes().replace(b'\r\n', b'\n') != data:
		raise SystemExit('Inventory changed; review before refreshing with --write')
