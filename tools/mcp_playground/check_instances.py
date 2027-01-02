"""Exercise real dummy mounts on loopback. Invoked by the Debug wrapper."""

from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager, ExitStack
import http.client
import json
from pathlib import Path
import socket
import subprocess
import sys
import time
import uuid

from check_server import require


COMPANY = 'playground'


def eventually(probe, timeout=10):
    end = time.monotonic() + timeout
    while True:
        try:
            return probe()
        except (RuntimeError, OSError, http.client.HTTPException):
            if time.monotonic() >= end:
                raise
            time.sleep(0.05)


class Mount:
    def __init__(self, process):
        self.process = process

    def send(self, command):
        self.process.stdin.write(command + '\n')
        self.process.stdin.flush()

    def expect(self, prefix):
        line = self.process.stdout.readline().strip()
        require(line.startswith(prefix), (self.process.args, prefix, line))
        return line[len(prefix):]

    def state(self):
        return json.loads(self.expect('Mount: '))

    def status(self):
        self.send('status')
        return self.state()

    def disarm(self, index=0):
        self.send(f'disarm {index}')
        self.expect(f'Disarmed: {index}')


@contextmanager
def start(port, plugin, *options, company=COMPANY, count=1):
    command = [sys.argv[1], '--mount', company, plugin, '--port', str(port), '--count', str(count), *options]
    with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as process:
        try:
            mount = Mount(process)
            mount.expect('mcp_playground:')
            mount.expect('Features:')
            mount.states = [] if '--standby' in options else [mount.state() for _ in range(count)]
            mount.expect('Ready')
            yield mount
            if process.poll() is None:
                mount.send('stop')
                require(process.wait(timeout=5) == 0, command)
        finally:
            if process.poll() is None:
                process.kill()


class Endpoint:
    def __init__(self):
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0))
            self.port = sock.getsockname()[1]

    def request(self, method=None, **params):
        conn = http.client.HTTPConnection('127.0.0.1', self.port, timeout=6)
        try:
            if method is None:
                conn.request('GET', '/hise/instance')
            else:
                data = {'jsonrpc': '2.0', 'id': 1, 'method': method, 'params': params}
                conn.request('POST', '/mcp', json.dumps(data), {'Content-Type': 'application/json',
                                                              'Accept': 'application/json, text/event-stream'})
            response = conn.getresponse()
            body = response.read()
            require(response.status == 200, (method, params, response.status, body))
            reply = json.loads(body)
            if method is None:
                return reply
            require(reply.get('id') == 1 and 'result' in reply, reply)
            return reply['result']
        finally:
            conn.close()

    def owner(self):
        identity = self.request()
        require(identity['company'] == COMPANY and 0 < identity['port'] <= 65535, identity)
        return identity['owner']

    def instances(self, expected):
        result = self.request('tools/call', name='list_instances', arguments={})
        require(not result.get('isError'), result)
        rows = result['structuredContent']['instances']
        require(len(rows) == len(expected) and {r['instanceId']: r['plugin'] for r in rows} == expected, rows)
        names = {r['instanceId']: r['name'] for r in rows}
        require(all(names.values()) and len(set(names.values())) == len(rows), rows)
        return names

    def info(self, target, **args):
        return self.request('tools/call', name='get_plugin_info', arguments={'instanceId': target, **args})

    def verify(self, expected):
        names = self.instances(expected)
        require(self.owner() in expected, expected)
        catalog = self.request('tools/list')['tools']
        require(sorted(t['name'] for t in catalog) == ['get_plugin_info', 'list_instances'], catalog)
        for target, plugin in expected.items():
            uuid.UUID(target)
            check_info(self.info(target), target, plugin)
        return names

    @contextmanager
    def sdk(self, python, target, plugin):
        command = [python, str(Path(__file__).with_name('interop.py')), f'http://127.0.0.1:{self.port}/mcp',
                   '--instance', target, plugin, '--wait-for-owner']
        with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as process:
            try:
                for line in process.stdout:
                    print(line.rstrip())
                    if line.strip() == 'Ready for replacement':
                        break
                else:
                    raise RuntimeError(f'SDK failed before replacement: {python}')
                yield
                output, _ = process.communicate('resume\n', timeout=35)
                print(output.rstrip())
                require(process.returncode == 0 and 'Same client after replacement: PASS' in output, command)
            finally:
                if process.poll() is None:
                    process.kill()


def check_info(result, target, plugin):
    require(not result.get('isError') and result.get('structuredContent') == {'instanceId': target, 'plugin': plugin},
            result)


def check_error(result):
    require(result.get('isError') and 'structuredContent' not in result, result)


def rejected(mount):
    def probe():
        state = mount.status()
        require(state['error'] and not state['name'], state)
    eventually(probe)


def default_port():
    value = 0
    for char in COMPANY:
        value = (31 * value + ord(char)) & 0xffffffff
    with start(0, 'Keys', '--standby', company=' Playground ') as mount:
        state = mount.status()
        require(state['port'] == 10000 + value % 39000 and not state['name'], state)
    print('Normalized company port while unarmed: PASS', flush=True)


def occupied():
    # The plain MCP listener is not an instance owner, even on a valid loopback HTTP endpoint.
    with subprocess.Popen([sys.argv[1], '--serve', '--port', '0'], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as process:
        try:
            for line in process.stdout:
                if line.startswith('Listening: '):
                    port = int(line.rsplit(':', 1)[1].split('/')[0])
                    with start(port, 'Bass') as mount:
                        rejected(mount)
                    process.stdin.write('\n')
                    process.stdin.flush()
                    require(process.wait(timeout=5) == 0, 'Plain listener failed')
                    print('Occupied non-instance endpoint rejected: PASS', flush=True)
                    return
            raise RuntimeError('No plain listener')
        finally:
            if process.poll() is None:
                process.kill()


def simultaneous():
    api = Endpoint()
    with ExitStack() as stack:
        mounts = [stack.enter_context(start(api.port, plugin, '--standby')) for plugin in ('Horn', 'Flute')]
        with socket.socket() as probe:
            probe.bind(('127.0.0.1', api.port))
        for mount in mounts:
            mount.send('arm')
        ids = [mount.state()['instanceId'] for mount in mounts]
        expected = dict(zip(ids, ('Horn', 'Flute')))
        require(len(expected) == 2, ids)
        eventually(lambda: api.verify(expected))
        owner = api.owner()
        mounts[ids.index(owner)].disarm()
        del expected[owner]
        eventually(lambda: api.verify(expected))
        check_error(api.info(owner))
    print('Simultaneous election and automatic replacement after disarm: PASS', flush=True)


def exercise():
    api = Endpoint()
    preferred = 'piano-007'
    with ExitStack() as stack:
        owner = stack.enter_context(start(api.port, 'Piano', '--name', preferred, '--timeout', '3000', count=2))
        first, second = [state['instanceId'] for state in owner.states]
        expected = {first: 'Piano', second: 'Piano'}
        require(len(expected) == 2, owner.states)
        names = eventually(lambda: api.verify(expected))
        require(preferred in names.values(), names)
        leader = api.owner()
        with start(api.port, 'Piano', company='Unrelated') as outsider:
            rejected(outsider)
            require(api.owner() == leader and api.verify(expected) == names, names)
        print('Same process, preferred name collision and foreign company rejection: PASS', flush=True)

        remote = stack.enter_context(start(api.port, 'Bass', '--timeout', '3000'))
        target = remote.states[0]['instanceId']
        expected[target] = 'Bass'
        require(len(expected) == 3, expected)
        before = eventually(lambda: api.verify(expected))
        require(api.owner() == leader, before)

        with ThreadPoolExecutor(max_workers=2) as pool:
            started = time.monotonic()
            slow = pool.submit(api.info, target, milliseconds=1000)
            remote.expect(f'Wait entered: {target} 1000')
            queued = pool.submit(api.info, second, milliseconds=600)
            require(api.instances(expected) == before and not slow.done() and not queued.done(), before)
            check_info(slow.result(), target, 'Bass')
            check_info(queued.result(), second, 'Piano')
            owner.expect(f'Wait entered: {second} 600')
            require(time.monotonic() - started >= 1.5, 'Overlapping waits')
            print('Serialized cross-process waits and responsive list_instances: PASS', flush=True)

            # Closing the originating HTTP connection should release the target before its deadline.
            conn = http.client.HTTPConnection('127.0.0.1', api.port, timeout=5)
            try:
                params = {'name': 'get_plugin_info', 'arguments': {'instanceId': target, 'milliseconds': 50000}}
                body = {'jsonrpc': '2.0', 'id': 42, 'method': 'tools/call', 'params': params}
                conn.request('POST', '/mcp', json.dumps(body), {'Content-Type': 'application/json'})
                remote.expect(f'Wait entered: {target} 50000')
            finally:
                conn.close()
            started = time.monotonic()
            check_info(api.info(target), target, 'Bass')
            require(time.monotonic() - started < 2, 'Cancelled call held the target until timeout')
            print('HTTP disconnect cancels target wait: PASS', flush=True)

            started = time.monotonic()
            expired = pool.submit(api.info, target, milliseconds=60000)
            remote.expect(f'Wait entered: {target} 60000')
            result = expired.result()
            check_error(result)
            require(2.5 <= time.monotonic() - started < 5 and 'deadline' in str(result).lower(), result)
            eventually(lambda: check_info(api.info(target), target, 'Bass'))

            with start(api.port, 'Drums') as leaving:
                departed = leaving.states[0]['instanceId']
                eventually(lambda: api.verify({**expected, departed: 'Drums'}))
                slow = pool.submit(api.info, target, milliseconds=1800)
                remote.expect(f'Wait entered: {target} 1800')
                queued = pool.submit(api.info, departed, milliseconds=100)
                time.sleep(0.15)
                busy = api.info(second)
                check_error(busy)
                require('busy' in str(busy).lower(), busy)
                leaving.disarm()
                check_error(queued.result(timeout=1))
                require(not slow.done(), 'Queued target loss waited for the executing call')
                leaving.send('arm')
                require(leaving.state()['instanceId'] == departed, departed)
                check_info(slow.result(), target, 'Bass')
                eventually(lambda: api.verify({**expected, departed: 'Drums'}))
                print('Queue limit, queued disconnect and re-arm without replay: PASS', flush=True)
                pending = pool.submit(api.info, departed, milliseconds=60000)
                leaving.expect(f'Wait entered: {departed} 60000')
                started = time.monotonic()
                leaving.disarm()
                check_error(pending.result(timeout=2))
                require(time.monotonic() - started < 2.5, 'Departure waited for the owner deadline')
                eventually(lambda: api.verify(expected))
                check_error(api.info(departed))
            print('Deadline, recovery and departure during wait: PASS', flush=True)

        peer = stack.enter_context(start(api.port, 'Keys'))
        survivors = {target: 'Bass', peer.states[0]['instanceId']: 'Keys'}
        before = eventually(lambda: api.verify({**expected, **survivors}))
        require(api.owner() == leader and len(survivors) == 2, before)
        with ExitStack() as clients:
            for python in sys.argv[2:]:
                clients.enter_context(api.sdk(python, target, 'Bass'))
            owner.process.kill()
            owner.process.wait(timeout=5)
            after = eventually(lambda: api.verify(survivors))
        require(all(after[key] == before[key] for key in survivors), after)
        for stale in (first, second):
            check_error(api.info(stale))
        print('Owner process loss, automatic recovery, stable survivor and stale UUID rejection: PASS', flush=True)


if __name__ == '__main__':
    default_port()
    occupied()
    simultaneous()
    exercise()
