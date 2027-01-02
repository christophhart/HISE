"""Debug integration checks launched by buildandtest.py, with an outer timeout."""

from concurrent.futures import ThreadPoolExecutor
import http.client
import json
from pathlib import Path
import subprocess
import sys
from urllib.parse import urlsplit


MODERN = '2026-07-28'


def require(condition, detail):
    if not condition:
        raise RuntimeError(str(detail))


def exercise(child, endpoint, clients):
    address = urlsplit(endpoint)

    def send(data, status=200, headers=None, verb='POST'):
        conn = http.client.HTTPConnection(address.hostname, address.port, timeout=5)
        try:
            h = {'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream'}
            h.update(headers or {})
            conn.request(verb, address.path, data, h)
            response = conn.getresponse()
            body = response.read()
            require(response.status == status, (data, response.status, body))
            return json.loads(body) if body else None
        finally:
            conn.close()

    def rpc(method, params=None, modern=False, status=200, override=None):
        params = dict(params or {})
        headers = {}
        if modern:
            params['_meta'] = {'io.modelcontextprotocol/protocolVersion': MODERN,
                               'io.modelcontextprotocol/clientCapabilities': {}}
            headers = {'MCP-Protocol-Version': MODERN, 'Mcp-Method': method}
            if method == 'tools/call':
                headers['Mcp-Name'] = params['name']
            elif method == 'resources/read':
                headers['Mcp-Name'] = params['uri']
        headers.update(override or {})
        data = {'jsonrpc': '2.0', 'id': 42, 'method': method, 'params': params}
        reply = send(json.dumps(data), status, headers)
        require(reply['id'] == 42 and reply['jsonrpc'] == '2.0', reply)
        return reply

    def call(name, args=None):
        return rpc('tools/call', {'name': name, 'arguments': args or {}}, True)['result']

    send('', 405, verb='GET')
    send('{}', 403, {'Origin': 'https://example.org'})
    for malformed in ('{} extra', '{"id":1,"id":2}', '{"x":01}', "{'id':2}", '[1,]', '[' * 65 + ']' * 65):
        require(send(malformed, 400)['error']['code'] == -32700, malformed)
    require(send('[]', 400)['error']['code'] == -32600, 'Invalid envelope')
    for revision in ('2025-06-18', '2025-11-25'):
        info = rpc('initialize', {'protocolVersion': revision, 'capabilities': {},
                                  'clientInfo': {'name': 'playground', 'version': '1'}})['result']
        require(info['protocolVersion'] == revision and 'resources' in info['capabilities'], info)
        send('{"jsonrpc":"2.0","method":"notifications/initialized"}', 202)
    require(rpc('ping')['result'] == {}, 'Legacy ping')
    require(rpc('ping', modern=True, status=404)['error']['code'] == -32601, 'Modern ping')
    discover = rpc('server/discover', modern=True)['result']
    require(MODERN in discover['supportedVersions'] and 'resources' in discover['capabilities'], discover)
    prefix = 'hise://playground/synth/'
    for modern in (False, True):
        listing = rpc('resources/list', modern=modern)['result']['resources']
        require({item['uri'] for item in listing} == {prefix + t for t in ('overview', 'controls', 'presets', 'sequencer')}, listing)
        require(rpc('resources/templates/list', modern=modern)['result']['resourceTemplates'] == [], listing)
        for item in listing:
            page = rpc('resources/read', {'uri': item['uri']}, modern)['result']['contents'][0]
            keyword = 'play_notes' if item['uri'].endswith('/sequencer') else 'FilterCutoff'
            require(page['uri'] == item['uri'] and page['mimeType'] == 'text/markdown' and keyword in page['text'], page)
        require(rpc('resources/read', {'uri': prefix + 'unknown'}, modern)['error']['code'] == -32002, listing)
    require(rpc('resources/read', {})['error']['code'] == -32602, listing)
    wrong = rpc('resources/read', {'uri': prefix + 'overview'}, True, 400, {'Mcp-Name': prefix + 'controls'})
    require(wrong['error']['code'] == -32020, wrong)
    print('MCP synth resources, URI errors and header matching: PASS', flush=True)
    mismatch = rpc('tools/list', modern=True, status=400, override={'Mcp-Method': 'ping'})
    require(mismatch['error']['code'] == -32020, mismatch)
    listing = rpc('tools/list', modern=True)['result']['tools']
    stats = next(t for t in listing if t['name'] == 'calculate_statistics')
    require('numbers' in stats['inputSchema']['required'] and 'mean' in stats['outputSchema']['required'], stats)
    require(rpc('tools/call', {'name': 'missing'})['error']['code'] == -32602, 'Unknown tool')
    invalid = call('calculate_statistics', {'numbers': [1, 'bad']})
    require(invalid['isError'] and 'numbers[1]' in invalid['content'][0]['text'], invalid)
    require(call('counter')['structuredContent']['count'] == 0, 'Invalid input reached callback')
    result = call('calculate_statistics', {'numbers': [2, 4, 6]})
    require(result['structuredContent']['mean'] == 4 and json.loads(result['content'][0]['text'])['mean'] == 4, result)
    broken = call('broken_result')
    require(broken['isError'] and 'structuredContent' not in broken, broken)
    print('MCP protocol, schemas and diagnostics: PASS', flush=True)

    scale = [dict(note=n, start=i * 240, length=240, velocity=100)
             for i, n in enumerate([60, 62, 64, 65, 67, 69, 71, 72])]
    for notes, path in [([], 'notes'), (scale * 3, 'notes'), ([{}], 'notes[0]'),
                        ([dict(scale[0], velocity=128)], 'velocity'), ([dict(scale[0], note=60.5)], 'note'),
                        ([dict(scale[0], extra=True)], 'extra'), ([scale[0], scale[0]], 'notes[1].start'),
                        ([dict(scale[0], start=3601)], 'notes[0].length')]:
        failure = call('play_notes', {'notes': notes})
        require(failure['isError'] and path in failure['content'][0]['text'], failure)
    for notes, end in [(scale, 1920), ([dict(scale[0], note=127, start=3839, length=1)], 3840)]:
        result = call('play_notes', {'notes': notes})['structuredContent']
        require(result['simulated'] and result['endTick'] == end and result['numNotes'] == len(notes), result)
        require(child.stdout.readline().strip().startswith('Simulated piano roll'), result)
        for row in result['pianoRoll'].splitlines():
            require(child.stdout.readline().rstrip() == row, row)
        if notes == scale:
            require('C4 |X...............|' in result['pianoRoll'] and 'C5 |.......X........|' in result['pianoRoll'], result)
    print('Sequencer: schema, timing, scale and final tick: PASS', flush=True)

    for python in clients:
        subprocess.run([python, str(Path(__file__).with_name('interop.py')), endpoint], check=True, timeout=40)

    with ThreadPoolExecutor(max_workers=2) as pool:
        pending = pool.submit(call, 'wait', {'milliseconds': 60000})
        require(child.stdout.readline().strip() == 'Wait entered: 60000', 'Blocking callback did not start')
        queued = pool.submit(call, 'counter')
        require(rpc('tools/list', modern=True)['result']['tools'] == listing, 'Catalog changed while busy')
        require(rpc('ping')['result'] == {}, 'Ping blocked')
        require(not pending.done() and not queued.done(), 'Concurrent calls were not serialized')
        child.stdin.write('\n')
        child.stdin.flush()
        require(child.wait(timeout=3) == 0, 'Shutdown failed')
        require(pending.result()['isError'], 'Blocking tool did not stop')
        # A queued connection may have been closed before dispatch.
        try:
            require(queued.result()['isError'], 'Queued tool ran after shutdown')
        except (ConnectionError, http.client.RemoteDisconnected):
            pass
    print('MCP concurrent discovery and bounded shutdown: PASS')


def main():
    with subprocess.Popen([sys.argv[1], '--serve', '--port', '0'], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as child:
        try:
            for line in child.stdout:
                if line.startswith('Listening: '):
                    exercise(child, line.split()[1], sys.argv[2:])
                    return
            raise RuntimeError('No listener')
        finally:
            if child.poll() is None:
                child.kill()


if __name__ == '__main__':
    main()
