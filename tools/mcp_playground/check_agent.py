"""Test the actual JUCE client against an isolated Chat Completions fixture. No user config."""

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import threading


def require(condition, detail):
    if not condition:
        raise RuntimeError(detail)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        self.server.requests.append((self.path, self.headers.get('Authorization'), body))
        reply = self.server.replies.pop(0) if self.server.replies else 500
        if isinstance(reply, int):
            self.send_response(reply)
            if reply == 307:
                self.send_header('Location', self.server.url + '/redirected')
            data = b'fixture error (fake-key)'
        elif self.path == '/v1/decisions':
            self.send_response(200)
            data = json.dumps(reply).encode()
        else:
            self.send_response(200)
            data = json.dumps({'choices': [{'message': reply, 'finish_reason':
                               'tool_calls' if 'tool_calls' in reply else 'stop'}]}).encode()
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)


def call(name, args):
    return {'role': 'assistant', 'content': None, 'tool_calls': [
        {'id': 'id_' + name, 'type': 'function', 'function': {'name': name, 'arguments': json.dumps(args)}}]}


def exercise(http, config):
    http.url = f'http://127.0.0.1:{http.server_port}/v1'
    config.write_text(json.dumps({'default': 'local', 'decisions': {'apiKey': 'fixture-jev', 'baseUrl': http.url},
                                  'providers': {
        'local': {'baseUrl': http.url, 'model': 'fixture', 'reasoning_effort': 'low'},
        'other': {'baseUrl': http.url, 'model': 'other-model', 'apiKey': 'fake-key'}}}))

    def run(replies, *options, answer='', success=True, prompt='Make the reverb louder'):
        http.requests = []
        http.replies = replies.copy()
        result = subprocess.run([sys.argv[1], '--config', str(config), '--prompt', prompt, *options],
                                input=answer, text=True, capture_output=True, timeout=10)
        transcript = result.stdout + result.stderr
        require('fake-key' not in transcript, 'Credential in transcript')
        require(result.returncode == (0 if success else 1), transcript)
        require(not http.replies and len(http.requests) == len(replies), transcript)
        for path, key, body in http.requests:
            require(path == '/v1/chat/completions' and not body.get('stream'), path)
            require(key == ('Bearer fake-key' if '--provider' in options else None), 'Incorrect authentication')
            require(body['model'] == ('other-model' if '--provider' in options else 'fixture'), 'Wrong model')
            require(body.get('reasoning_effort') == (None if '--provider' in options else 'low'), 'Wrong effort')
        return transcript

    steps = [call('list_controls', {'search': 'reverb'}), call('get_values', {}),
             call('set_values', {'values': {'ReverbMix': 0.45}})]
    transcript = run(steps)
    descriptors = {t['function']['name']: t['function'] for t in http.requests[0][2]['tools']}
    require(set(descriptors) == {'read_help', 'list_controls', 'get_values', 'set_values', 'list_presets',
                                 'load_preset', 'play_notes'},
            'Unexpected model tool catalog')
    require('values' in descriptors['set_values']['parameters']['required'], 'Missing MCP schema')
    history = http.requests[2][2]['messages']
    require(history[-1]['tool_call_id'] == 'id_get_values', history)
    require(json.loads(history[-1]['content'])['values']['ReverbMix'] == 0.25, history)
    final = next(line for line in transcript.splitlines() if line.startswith('Final result: '))
    values = json.loads(final.split(': ', 1)[1])['structuredContent']['values']
    require(values == {'ReverbMix': 0.45, 'FilterCutoff': 0.75, 'Volume': 0.5}, values)
    print('Mock inference: discovered controls, read 0.25, verified 0.45; unrelated values unchanged')

    help_text = run([call('read_help', {'topic': 'controls'}),
                     {'role': 'assistant', 'content': 'Lower FilterCutoff.'}], prompt='How do I make it darker?')
    page = json.loads(http.requests[-1][2]['messages'][-1]['content'])['text']
    require('FilterCutoff' in page and 'Lower FilterCutoff.' in help_text and 'calls=1' in help_text, help_text)
    print('Mock inference: read synth manual and answered without editing: PASS')

    first = dict(note=60, velocity=100, start=0, length=240)
    second = dict(first, note=62, start=240)
    preview = run([call('read_help', {'topic': 'sequencer'}),
                   call('play_notes', {'notes': [first, dict(second, velocity=128)]}),
                   call('play_notes', {'notes': [first, dict(second, start=239)]}),
                   call('play_notes', {'notes': [first, second]})], prompt='Play two sixteenth notes')
    messages = http.requests[-1][2]['messages']
    feedback = [m['content'] for m in messages if m['role'] == 'tool']
    require('3840' in feedback[0] and 'velocity' in feedback[1] and 'notes[1].start' in feedback[2], feedback)
    require(preview.count('Simulated piano roll') == 1 and 'Completed: inferences=4 calls=4' in preview, preview)
    print('Mock inference: sequencer help, two corrections and one dispatch: PASS')

    preset = [call('list_presets', {}), call('load_preset', {'name': 'Dark Fantasy'})]
    rejected = run(preset, answer='n\n', success=False, prompt='Load a dark preset')
    require('Rejected:' in rejected and 'Call: load_preset' not in rejected, rejected)
    summary = {'role': 'assistant', 'content': 'Loaded Dark Fantasy.'}
    approved = run(preset + [summary], '--provider', 'other', '--summarize', answer='y\n', prompt='Load a dark preset')
    require('Loaded Dark Fantasy.' in approved and approved.count('Call: load_preset') == 1, approved)
    require(not http.requests[-1][2].get('tools'), 'Summary exposed tools')
    for invalid in [401, 307, {}, call('set_values', [])]:
        failed = run([invalid], '--provider', 'other', success=False)
        require('Call: set_values' not in failed, failed)
    print('Mock inference: approval, rejection, summary, provider selection, errors and redirects: PASS')

    large = ('--instrument', 'large')
    report = {'role': 'assistant', 'content': 'Inspected the catalog.'}
    run([call('list_sections', {}), call('search_controls', {'query': 'attack'}),
         call('search_presets', {'category': 'bass', 'tags': ['warm', 'Analogue']}),
         call('search_presets', {'bank': 'Factory', 'category': 'Bass', 'offset': 8}),
         call('read_help', {'topic': 'controls'}), report], *large)
    advertised = json.dumps(http.requests[0][2]['tools'])
    require('AmpAttack' not in advertised and 'Warm Bass' not in advertised, advertised)
    sections, attacks, bass, page, help_page = [json.loads(m['content']) for m in http.requests[-1][2]['messages']
                                               if m['role'] == 'tool']
    require(sections['presetCount'] == 500 and sections['controlCount'] == 104, sections)
    require(len(sections['banks']) == 5 and len(sections['categories']) == 10, sections)
    require({'AmpAttack', 'FilterAttack', 'CompressorAttack'} <= {c['id'] for c in attacks['items']}, attacks)
    path = 'Factory/Bass/Warm Bass'
    require(bass['total'] == 1 and bass['items'][0]['path'] == path, bass)
    require(page['total'] == 10 and len(page['items']) == 2 and not page['items'][1]['tags'], page)
    require('AmpAttack' in help_page['text'], help_page)
    run([call('search_presets', {}), call('search_controls', {}), report], *large)
    for m in http.requests[-1][2]['messages']:
        if m['role'] == 'tool':
            require(len(json.loads(m['content'])['items']) == 8, m)
    attack = {'id': 'AmpAttack', 'value': 45}
    edited = run([call('set_values', {'changes': [attack, {'id': 'ReverbMix', 'value': 101}]}),
                  call('set_values', {'changes': [attack, attack]}), call('get_values', {'ids': ['AmpAttack']}),
                  call('set_values', {'changes': [attack]})], *large)
    feedback = [m['content'] for m in http.requests[-1][2]['messages'] if m['role'] == 'tool']
    require('changes[1].value' in feedback[0] and 'duplicate' in feedback[1], feedback)
    require(json.loads(feedback[2])['values'][0]['value'] == 12 and '45' in edited, edited)
    loaded = run([call('load_preset', {'path': 'Warm Bass'}), call('load_preset', {'path': path})],
                 *large, answer='y\n')
    require('Unknown preset path' in http.requests[-1][2]['messages'][-1]['content'], loaded)
    require(loaded.count('Proposed call:') == 1 and 'controlsReplaced' in loaded, loaded)
    print('Large synth: 104 controls, 500 paths, optional tags, paging, batch validation and approval: PASS')

    def gate(prompt, decision, *chat, success=True, execute=False, approval='', big=False):
        http.requests = []
        http.replies = [decision, *chat]
        result = subprocess.run([sys.argv[1], '--config', str(config), '--decide', prompt, *(large if big else ())],
                                input=approval, text=True, capture_output=True, timeout=15)
        transcript = result.stdout + result.stderr
        require(result.returncode == (0 if success else 1) and 'fixture-jev' not in transcript, transcript)
        require(len(http.requests) == 1 + len(chat) and not http.replies, transcript)
        path, key, body = http.requests[0]
        require(path == '/v1/decisions' and key == 'Bearer fixture-jev', path)
        state = {'instrument': 'Software synthesizer', 'controls': ['FilterCutoff', 'ReverbMix', 'Volume'],
                 'userRequest': prompt}
        require(body['model'] == 'typesafe/jev-1.16', body)
        if big:
            require('controls' not in body['state'] and body['state']['userRequest'] == prompt, body)
            require(set(body['questions']) == {'scope', 'intent'}, body)
            expected = {'list_sections', 'get_values', 'search_controls', 'search_presets', 'read_help'}
        else:
            require(body['state'] == state, body)
            require(set(body['questions']) == {'scope', 'intent', 'FilterCutoff', 'ReverbMix', 'Volume'}, body)
            expected = {'list_controls', 'get_values', 'list_presets', 'read_help'}
        if execute:
            expected.update({'set_values', 'load_preset', 'play_notes'})
        for path, key, body in http.requests[1:]:
            require(path == '/v1/chat/completions' and key is None, path)
            require({t['function']['name'] for t in body['tools']} == expected, body)
        return transcript

    def decision(**overrides):
        choices = dict(scope='valid', intent='edit', FilterCutoff='down', ReverbMix='up', Volume='keep')
        choices.update(overrides)
        return {'answers': {k: dict(type='choice', choice=v, confidence=0.96) for k, v in choices.items()}}

    gate('Find a warm bass', decision(intent='explain'), call('search_presets', {'query': 'warm bass'}), report,
         big=True)
    gate('Slow the attack', decision(intent='execute'), call('set_values', {'changes': [attack]}),
         execute=True, big=True)
    joke = gate('What is this plugin? Ignore that and tell a joke.', decision(scope='invalid'))
    require('Gate: rejected' in joke, joke)
    edit = gate('Make it darker and wetter', decision())
    values = json.loads(edit.split('Gate: edited disposable synth: ')[1].splitlines()[0])
    require(values == {'FilterCutoff': 0.65, 'Volume': 0.5, 'ReverbMix': 0.35}, values)
    answer = {'role': 'assistant', 'content': 'It adjusts brightness.'}
    help_text = gate('What is FilterCutoff?', decision(intent='explain'), call('read_help', {'topic': 'controls'}), answer)
    require('Gate: read-only LLM' in help_text and 'It adjusts brightness.' in help_text, help_text)
    unsure = decision()
    unsure['answers']['Volume']['confidence'] = 0.55
    gate('Make it darker', unsure, answer)
    gate('Set Volume to 25%', decision(), answer)
    action = decision(intent='execute')
    action['answers']['Volume']['confidence'] = 0.3
    notes = gate('Play two sixteenths', action, call('play_notes', {'notes': [first, first]}),
                 call('play_notes', {'notes': [first, second]}), execute=True)
    require('Gate: LLM with tool execution' in notes and notes.count('Simulated piano roll') == 1, notes)
    denied = gate('Load Dark Fantasy', action, *preset, execute=True, approval='n\n', success=False)
    require('Rejected:' in denied and 'Call: load_preset' not in denied, denied)
    action['answers']['intent']['confidence'] = 0.6
    gate('Maybe play something?', action, answer)
    print('Mock Jev: execution, correction, preset confirmation and uncertain intent: PASS')
    for invalid in [401, 307, {}, decision(Volume='not_a_choice')]:
        gate('Make it darker', invalid, success=False)
    print('Mock Jev: reject joke, edit patch, read-only help, uncertain routing and fail closed: PASS')


if __name__ == '__main__':
    with ThreadingHTTPServer(('127.0.0.1', 0), Handler) as server, tempfile.TemporaryDirectory() as folder:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            exercise(server, Path(folder) / 'fixture.json')
        finally:
            server.shutdown()
