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
    config.write_text(json.dumps({'default': 'local', 'providers': {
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
    require(set(descriptors) == {'list_controls', 'get_values', 'set_values', 'list_presets', 'load_preset'},
            'Unexpected model tool catalog')
    require('values' in descriptors['set_values']['parameters']['required'], 'Missing MCP schema')
    history = http.requests[2][2]['messages']
    require(history[-1]['tool_call_id'] == 'id_get_values', history)
    require(json.loads(history[-1]['content'])['values']['ReverbMix'] == 0.25, history)
    final = next(line for line in transcript.splitlines() if line.startswith('Final result: '))
    values = json.loads(final.split(': ', 1)[1])['structuredContent']['values']
    require(values == {'ReverbMix': 0.45, 'FilterCutoff': 0.75, 'Volume': 0.5}, values)
    print('Mock inference: discovered controls, read 0.25, verified 0.45; unrelated values unchanged')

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


if __name__ == '__main__':
    with ThreadingHTTPServer(('127.0.0.1', 0), Handler) as server, tempfile.TemporaryDirectory() as folder:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            exercise(server, Path(folder) / 'fixture.json')
        finally:
            server.shutdown()
