"""Exercise the existing Debug snex_compiler over real stdio pipes, without an editor."""

import json
import queue
import re
import subprocess
import tempfile
import threading
from pathlib import Path
import unittest

from buildandtest import debug_build


TIMEOUT = 8


def frame(payload, headers=b""):
    return headers + b"Content-Length: %d\r\n\r\n" % len(payload) + payload


def message(method, **fields):
    body = dict(jsonrpc="2.0", method=method, **fields)
    return frame(json.dumps(body, ensure_ascii=False).encode("utf-8"))


def initialize(request_id=1, capabilities=None):
    return message("initialize", id=request_id,
                   params={"processId": None, "rootUri": None, "capabilities": capabilities or {}})


def completion(uri, line, column, trigger=None, request_id=10):
    context = {"triggerKind": 1} if trigger is None else {"triggerKind": 2, "triggerCharacter": trigger}
    return message("textDocument/completion", id=request_id,
                   params={"textDocument": {"uri": uri}, "position": dict(line=line, character=column),
                           "context": context})


def shutdown():
    return message("shutdown", id=0) + message("exit")


def open_document(uri, version, text):
    document = dict(uri=uri, languageId="snex", version=version, text=text)
    return message("textDocument/didOpen", params={"textDocument": document})


def change(uri, version, text):
    return message("textDocument/didChange", params={"textDocument": dict(uri=uri, version=version),
                                                     "contentChanges": [{"text": text}]})


def save(uri):
    return message("textDocument/didSave", params={"textDocument": {"uri": uri}})


def close_document(uri):
    return message("textDocument/didClose", params={"textDocument": {"uri": uri}})


class Server:
    def __init__(self, executable):
        self.process = subprocess.Popen([executable, "--lsp"], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.responses = queue.Queue()
        self.stderr = bytearray()
        self.reader = threading.Thread(target=self.read_frames, daemon=True)
        self.errors = threading.Thread(target=self.drain_errors, daemon=True)
        self.errors.start()

    def drain_errors(self):
        while data := self.process.stderr.read1(4096):
            self.stderr.extend(data)

    def read_frames(self):
        try:
            stream = self.process.stdout
            while header := stream.readline(8192):
                if not header.startswith(b"Content-Length: ") or not header.endswith(b"\r\n"):
                    raise AssertionError(f"Unexpected stdout: {header!r}")
                length = int(header.split(b":")[1])
                if stream.readline(8192) != b"\r\n":
                    raise AssertionError("Missing header terminator")
                body = stream.read(length)
                if len(body) != length:
                    raise AssertionError("Truncated payload")
                self.responses.put(json.loads(body.decode("utf-8")))
        except Exception as error:
            self.responses.put(error)
        finally:
            self.responses.put(None)

    def send(self, data):
        self.process.stdin.write(data)
        self.process.stdin.flush()

    def receive(self):
        try:
            reply = self.responses.get(timeout=TIMEOUT)
        except queue.Empty:
            raise AssertionError(f"Timed out; stderr: {self.stderr!r}") from None
        if isinstance(reply, Exception):
            raise reply
        return reply

    def close(self):
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait(timeout=TIMEOUT)
        if self.reader.ident is not None:
            self.reader.join(TIMEOUT)
        self.errors.join(TIMEOUT)
        for stream in (self.process.stdin, self.process.stdout, self.process.stderr):
            stream.close()


class Lifecycle(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        _, cls.executable = debug_build()

    def start_server(self, read_immediately=True):
        self.server = Server(self.executable)
        self.addCleanup(self.server.close)
        if read_immediately:
            self.server.reader.start()

    def finish(self, code=0):
        # Do not close stdin: exit must terminate the server even while the client is connected.
        self.assertEqual(self.server.process.wait(timeout=TIMEOUT), code, self.server.stderr)
        self.assertIsNone(self.server.receive(), "Unexpected response or stray stdout")

    def reply(self, request_id, error=None):
        body = self.server.receive()
        self.assertIsNotNone(body, self.server.stderr)
        self.assertEqual(body["jsonrpc"], "2.0")
        self.assertEqual(body["id"], request_id)
        if error is not None:
            self.assertEqual(body["error"]["code"], error)
            self.assertNotIn("result", body)
        else:
            self.assertNotIn("error", body)
            return body["result"]

    def test_interactive_lifecycle(self):
        self.start_server()
        request_id = "init-\u00e9-\U0001f3b5"
        data = b"Content-Type: application/vscode-jsonrpc; charset=utf-8\r\n" + initialize(request_id)
        for part in (data[:5], data[5:68], data[68:-3], data[-3:]):
            self.server.send(part)
        result = self.reply(request_id)
        capabilities = result["capabilities"]
        self.assertEqual(capabilities["positionEncoding"], "utf-16")
        for capability in ('hoverProvider', 'definitionProvider', 'documentSymbolProvider'):
            self.assertIs(capabilities[capability], True)
        self.assertEqual(capabilities["completionProvider"]["triggerCharacters"], [".", ":", "$", ">", "@", "<"])
        self.assertEqual(capabilities["textDocumentSync"], {"openClose": True, "change": 1,
                                                             "save": {"includeText": False}})
        self.assertEqual(result["serverInfo"]["name"], "snex_compiler")
        self.server.send(message("initialized", params={}) + message("unknown") + message("unknown", id=42))
        self.reply(42, -32601)
        self.server.send(message("shutdown", id="end"))
        self.assertIsNone(self.reply("end"))
        self.server.send(message("unknown", id=2) + message("exit"))
        self.reply(2, -32600)
        self.finish()

    def start_documents(self, capabilities=None):
        self.start_server()
        self.server.send(initialize(capabilities=capabilities) + message("initialized", params={}))
        self.reply(1)

    def diagnostics(self, uri, version):
        notification = self.server.receive()
        self.assertIsNotNone(notification, self.server.stderr)
        self.assertNotIn("id", notification)
        self.assertEqual(notification["jsonrpc"], "2.0")
        self.assertEqual(notification["method"], "textDocument/publishDiagnostics")
        params = notification["params"]
        self.assertEqual((params["uri"], params["version"]), (uri, version))
        return params["diagnostics"]

    def stop_documents(self):
        self.server.send(shutdown())
        self.reply(0)
        self.finish()

    def test_inherited_parameter_diagnostics(self):
        self.start_documents()
        tools = Path(__file__).resolve().parents[1]
        for path in (tools / 'snex_playground/network_fixtures/DriveVolume.snex',
                     tools / 'snex_compiler/graph_tests/handwritten/DriveVolume.snex'):
            with self.subTest(path=path):
                self.server.send(open_document(path.as_uri(), 1, path.read_text()))
                self.assertEqual(self.diagnostics(path.as_uri(), 1), [])

        source = '''#parameters <Child>
export { Level[0 .. 1, DefaultValue:0]; };
#endparameters
template <int NV> struct Base {};
template <int NV> struct Child: public Base<NV> { SNEX_NODE(Child); };
'''
        uri = 'file:///Child.snex'
        self.server.send(open_document(uri, 1, source))
        issues = self.diagnostics(uri, 1)
        self.assertIn('no valid setParameter callback', issues[0]['message'])

        self.server.send(change(uri, 2, source.replace('public Base<NV>', 'public UnknownBase<NV>')))
        issue, = self.diagnostics(uri, 2)
        self.assertIn('UnknownBase', issue['message'])
        self.assertNotIn('no valid setParameter callback', issue['message'])
        self.stop_documents()

    def test_full_sync_and_repair(self):
        self.start_documents()
        uri = "file:///C%3A/SNEX%20tests/a%23b.snex"
        self.server.send(open_document(uri, 1, "int x;\r\n#include <badlib>\r\n"))
        issue, = self.diagnostics(uri, 1)
        self.assertIn("badlib", issue["message"])
        self.assertEqual((issue["source"], issue["severity"]), ("snex", 1))
        self.assertEqual(issue["range"], {"start": dict(line=1, character=10), "end": dict(line=1, character=16)})
        self.server.send(change(uri, 2, "int x = 0;\n") + save(uri))
        self.assertEqual(self.diagnostics(uri, 2), [])
        self.server.send(change(uri, 3, "/*"))
        issue, = self.diagnostics(uri, 3)
        self.assertIn("Unterminated comment", issue["message"])
        self.server.send(close_document(uri))
        self.assertEqual(self.diagnostics(uri, 3), [])
        self.stop_documents()

    def test_utf16_crlf_and_eof(self):
        self.start_documents()
        uri = "untitled:snex-\U0001f3b5"
        self.server.send(open_document(uri, 0, "int x;\r\n/*\U0001f600*/ @; int ok;") + save(uri))
        issue, = self.diagnostics(uri, 0)
        self.assertIn("@", issue["message"])
        self.assertEqual(issue["range"], {"start": dict(line=1, character=7), "end": dict(line=1, character=8)})
        self.server.send(change(uri, 1, "#if 1\nint x;\n") + save(uri))
        issue, = self.diagnostics(uri, 1)
        self.assertIn("#endif", issue["message"])
        self.assertEqual(issue["range"], {"start": dict(line=2, character=0), "end": dict(line=2, character=0)})
        self.server.send(change(uri, 2, "") + save(uri))
        self.assertEqual(self.diagnostics(uri, 2), [])
        self.stop_documents()

    def test_coalescing_and_stale_changes(self):
        self.start_documents()
        uri = "untitled:edits"
        self.server.send(open_document(uri, 1, "#error first") + change(uri, 2, "#error second")
                         + change(uri, 5, "#error latest") + change(uri, 4, "int stale;")
                         + change(uri, 5, "int duplicate;"))
        issue, = self.diagnostics(uri, 5)
        self.assertEqual(issue["message"], "latest")
        partial = {"textDocument": {"uri": uri, "version": 6}, "contentChanges": [{"range": {}, "text": "x"}]}
        self.server.send(message("textDocument/didChange", params=partial) + change(uri, 6, "int valid = 1;"))
        self.assertEqual(self.diagnostics(uri, 6), [])
        self.stop_documents()

    def test_close_reopen_and_multiple_documents(self):
        self.start_documents()
        a, b = "untitled:first", "file:///tmp/other.snex"
        self.server.send(open_document(a, 1, "#error obsolete") + open_document(b, 7, "#error other")
                         + close_document(a) + change(a, 9, "#error closed")
                         + open_document(a, 1, "#error fresh") + save(b))
        self.assertEqual(self.diagnostics(a, 1), [])
        other, = self.diagnostics(b, 7)
        self.assertEqual(other["message"], "other")
        fresh, = self.diagnostics(a, 1)
        self.assertEqual(fresh["message"], "fresh")
        self.server.send(change(b, 8, "#error pending") + close_document(b))
        self.assertEqual(self.diagnostics(b, 8), [])
        self.stop_documents()

    def test_incomplete_call_and_recovery(self):
        self.start_documents()
        uri = "untitled:partial"
        self.server.send(open_document(uri, 1, "void process() { Engine.getUptime(") + save(uri))
        issue, = self.diagnostics(uri, 1)
        self.assertIn("expecting ')'", issue["message"])
        self.server.send(change(uri, 2, "void process() { Engine.getUptime(); }\n#error after") + save(uri))
        issue, = self.diagnostics(uri, 2)
        self.assertEqual(issue["message"], "after")
        self.server.send(save(uri) + change(uri, 3, "void process() { Engine.getUptime(); }") + save(uri))
        self.assertEqual(self.diagnostics(uri, 3), [])
        self.stop_documents()

    def test_function_body_validation(self):
        self.start_documents()
        uri = "untitled:validation"
        prefix = "  /*\U0001f600*/ return "
        invalid = "int f() {\r\n" + prefix + "missing; }\r\nint g() { return other; }"
        self.server.send(open_document(uri, 1, invalid))
        issue, = self.diagnostics(uri, 1)
        self.assertIn("missing", issue["message"])
        column = len(prefix.encode("utf-16-le")) // 2
        self.assertEqual(issue["range"], {"start": dict(line=1, character=column),
                                          "end": dict(line=1, character=column + 7)})
        for version, text, expected in (
                (2, "int f() { int value = 1 return value; }", "expecting ';'"),
                (3, "int f() { return; }", "must return a value"),
                (4, "int f(int a) { return a; } int g() { return f(); }", "resolve f()")):
            self.server.send(change(uri, version, text) + save(uri))
            issue, = self.diagnostics(uri, version)
            self.assertIn(expected, issue["message"])
        self.server.send(change(uri, 5, "int f(int a) { return a; } int g() { return f(1); }") + save(uri))
        self.assertEqual(self.diagnostics(uri, 5), [])
        self.stop_documents()

    def complete_at(self, marked, trigger=None, uri="untitled:completion"):
        prefix, suffix = marked.split("|")
        line = prefix.count("\n")
        column = len(prefix.split("\n")[-1].encode("utf-16-le")) // 2
        self.server.send(open_document(uri, 1, prefix + suffix) + completion(uri, line, column, trigger)
                         + close_document(uri))
        items = self.reply(10)
        self.assertEqual(self.diagnostics(uri, 1), [])
        self.assertTrue(all(1 <= item["kind"] <= 25 for item in items))
        self.assertEqual([item["sortText"] for item in items], sorted(item["sortText"] for item in items))
        return items

    def navigation(self, method, uri, line=None, column=None, error=None):
        params = {'textDocument': {'uri': uri}}
        if line is not None:
            params['position'] = dict(line=line, character=column)
        self.server.send(message('textDocument/' + method, id=method, params=params))
        return self.reply(method, error)

    def test_library_import_completion(self):
        with tempfile.TemporaryDirectory(prefix='SNEX workspace ') as temp:
            root = Path(temp).resolve()
            (root / 'project_info.xml').touch()
            libs = root / 'DspNetworks/Libraries'
            libs.mkdir(parents=True)
            for version in [2, 10]:
                (libs / f'analog.{version}.0.0.snexlib').write_text(
                    f'/** Filters release {version}. */\n#lib\nusing Gain = core.gain; export Gain;\n#endlib\n')
            uri = (root / 'Main.snex').as_uri()
            self.start_server()
            self.server.send(message('initialize', id=1, params={'rootUri': root.as_uri(), 'capabilities': {}})
                             + message('initialized', params={}))
            self.reply(1)
            for text in ['#graph\nimport ana|;\n#endgraph', '#lib\nimport ana|;\n#endlib', '#include <ana|>']:
                items = self.complete_at(text, uri=uri)
                item, = [i for i in items if i['label'] == 'analog']
                self.assertFalse(any(':' in i['label'] for i in items))
                self.assertIn('analog:10.0.0', str(item['documentation']))
                self.assertIn('Filters release 10.', str(item['documentation']))
            pins = self.complete_at('#graph\nimport analog:|;\n#endgraph', ':', uri)
            self.assertEqual({i['label'] for i in pins}, {'2.0.0', '10.0.0'})
            old, = self.complete_at('#graph\nimport analog:2.|;\n#endgraph', '.', uri)
            self.assertIn('Filters release 2.', str(old['documentation']))
            self.assertEqual(old['textEdit']['range']['start']['character'], len('import analog:'))
            outside = (root.parent / 'Outside.snex').as_uri()
            self.assertFalse(self.complete_at('#graph\nimport ana|;\n#endgraph', uri=outside))
            self.stop_documents()

    def library_project(self, files):
        temp = tempfile.TemporaryDirectory(prefix='SNEX workspace ')
        self.addCleanup(temp.cleanup)
        root = Path(temp.name).resolve()
        libs = root / 'DspNetworks/Libraries'
        (root / 'project_info.xml').touch()
        for path, code in files.items():
            target = libs / path
            target.parent.mkdir(exist_ok=True, parents=True)
            target.write_text(code, encoding='ascii')
        self.start_server()
        self.server.send(message('initialize', id=1, params={'rootUri': root.as_uri(), 'capabilities': {}})
                         + message('initialized', params={}))
        self.reply(1)
        return (root / 'Main.snex').as_uri(), libs

    def library_target(self, uri, line, col, path, target_line, name):
        target = self.navigation('definition', uri, line, col)
        if isinstance(target, list):
            target, = target
        self.assertIsNotNone(target)
        self.assertEqual(target['uri'], path.as_uri())
        start = target['range']['start']
        self.assertEqual(start['line'], target_line)
        self.assertEqual(start['character'], path.read_text().splitlines()[target_line].index(name))

    def test_saved_library_refresh_is_project_scoped(self):
        entry = '#lib\nusing Drive = math.tanh;\nexport Drive;\n#endlib\n'
        uri, libs = self.library_project({'tone.1.0.0.snexlib': entry})
        path = libs / 'tone.1.0.0.snexlib'
        graph = '#graph\nimport tone:1.0.0 as t;\nexport t::Drive;\n#endgraph\n'
        outside = (libs.parents[2] / 'Outside.snex').as_uri()
        self.server.send(open_document(outside, 2, 'int x = 1;\n'))
        self.diagnostics(outside, 2)
        self.server.send(open_document(uri, 7, graph))
        self.assertFalse([d for d in self.diagnostics(uri, 7) if d['severity'] == 1])

        # An unsaved library buffer must never become the consumer's project snapshot.
        renamed = entry.replace('Drive', 'Boost')
        self.server.send(open_document(path.as_uri(), 1, renamed))
        self.diagnostics(path.as_uri(), 1)
        self.assertIn('Drive', self.navigation('hover', uri, 2, 12)['contents']['value'])
        path.write_text(renamed, encoding='ascii')
        self.server.send(save(path.as_uri()))
        self.diagnostics(path.as_uri(), 1)
        self.assertTrue([d for d in self.diagnostics(uri, 7) if d['severity'] == 1])
        self.server.send(close_document(path.as_uri()))
        self.assertEqual(self.diagnostics(path.as_uri(), 1), [])

        # A watched-file notification repairs the same consumer version without a request.
        path.write_text(entry, encoding='ascii')
        self.server.send(message('workspace/didChangeWatchedFiles', params={
            'changes': [{'uri': path.as_uri(), 'type': 2}]}))
        self.assertFalse([d for d in self.diagnostics(uri, 7) if d['severity'] == 1])
        # The outside document must not publish again during either refresh.
        self.stop_documents()

    def test_external_implementation_refresh_on_request(self):
        implementation = ('struct Value {\n/** Original help. */\nint read() { return 7; }\n'
                          'int before() { return 0; }\n};\n')
        uri, libs = self.library_project({
            'containers.snexlib': 'namespace util {\n#include "Value.snex"\n}\n'
                                  '#lib\nexport namespace util;\n#endlib\n',
            'Value.snex': implementation})
        code = '#include <containers>\nutil::Value value;\nint f() { return value.read(); }\n'
        column = code.splitlines()[2].index('read')
        self.server.send(open_document(uri, 4, code))
        self.diagnostics(uri, 4)

        def labels():
            self.server.send(completion(uri, 2, column))
            return {item['label'] for item in self.reply(10)}

        self.assertIn('before', labels())
        self.assertIn('Original help.', self.navigation('hover', uri, 2, column + 1)['contents']['value'])
        # No client notification or consumer edit. Even same-length transitive edits invalidate tokens.
        updated = implementation.replace('Original', 'Revised!').replace('before', 'afterX')
        (libs / 'Value.snex').write_text(updated, encoding='ascii')
        self.assertIn('Revised! help.', self.navigation('hover', uri, 2, column + 1)['contents']['value'])
        self.diagnostics(uri, 4)
        refreshed = labels()
        self.assertIn('afterX', refreshed)
        self.assertNotIn('before', refreshed)
        self.stop_documents()

    def test_library_test_hover(self):
        text = ('#test\n/** Method note. */\nvoid check() {}\n#endtest\n#lib\n'
                'run check();\n/** Override. */\nrun check();\nrun 0.0 => ? => ?;\n#endlib\n')
        _, libs = self.library_project({'tone.snexlib': text})
        uri = (libs / 'tone.snexlib').as_uri()
        self.server.send(open_document(uri, 1, text))
        def help_at(row, col):
            return self.navigation('hover', uri, row, col)['contents']['value']
        self.assertEqual(help_at(5, 1), 'Method note.')
        self.assertEqual(help_at(7, 5), 'Override.')
        self.assertIn('probe 1', help_at(8, 11))
        self.assertIn('probe 2', help_at(8, 16))
        self.stop_documents()

    def test_library_graph_symbols(self):
        uri, libs = self.library_project({
            'tone.1.0.0.snexlib': '#lib\n/** Original help. */\nusing Drive = math.tanh;\n'
                                 'using Secret = math.clear;\nexport Drive;\n#endlib\n',
            'tone.2.0.0.snexlib': '#lib\nimport :1.0.0 as prev;\n/** Public help. */\n'
                                 'export prev::Drive as Saturator;\n#endlib\n'})
        graph = '#graph\nimport tone as t;\nexport t::Saturator;\n#endgraph\n'
        items = self.complete_at(graph.replace('Saturator', 'S|'), uri=uri)
        self.assertEqual([item['label'] for item in items], ['Saturator'])
        hidden = self.complete_at(graph.replace('t::Saturator', 'Sat|'), uri=uri)
        self.assertNotIn('Saturator', [item['label'] for item in hidden])
        pinned = '#graph\nimport tone:1.0.0;\nexport tone::|;\n#endgraph'
        self.assertEqual([i['label'] for i in self.complete_at(pinned, uri=uri)], ['Drive'])
        self.server.send(open_document(uri, 1, graph))
        value = self.navigation('hover', uri, 2, 12)['contents']['value']
        self.assertIn('Public help.', value)
        self.assertNotIn('Original help.', value)
        self.assertIn('1.0.0', value)
        self.assertIn('Drive', value)
        self.library_target(uri, 2, 12, libs / 'tone.1.0.0.snexlib', 2, 'Drive')
        self.library_target(uri, 1, 9, libs / 'tone.2.0.0.snexlib', 0, '#lib')
        self.stop_documents()

    def test_library_native_symbols(self):
        uri, libs = self.library_project({
            'containers.snexlib': 'namespace util {\n#include "Value.snex"\n}\n'
                                  'namespace hidden { struct Private {}; }\n#lib\nexport namespace util;\n#endlib\n',
            'Value.snex': 'struct Value {\n/** Read a value. */\nint read() { return 7; }\n'
                          '#test\nint inspect() { return 42; }\n#endtest\n};\n'})
        code = '#include <containers>\nutil::Value value;\nint f() { return value.read(); }\n'
        items = self.complete_at(code.replace('Value', 'Val|'), uri=uri)
        self.assertIn('Value', [i['label'] for i in items])
        items = self.complete_at(code.replace('read()', '|'), uri=uri)
        labels = [i['label'] for i in items]
        self.assertIn('read', labels)
        self.assertNotIn('inspect', labels)
        hidden = self.complete_at('#include <containers>\nhidden::|', uri=uri)
        self.assertNotIn('Private', [i['label'] for i in hidden])
        self.server.send(open_document(uri, 1, code))
        column = code.splitlines()[2].index('read') + 1
        self.assertIn('Read a value.', self.navigation('hover', uri, 2, column)['contents']['value'])
        self.library_target(uri, 2, column, libs / 'Value.snex', 2, 'read')
        self.library_target(uri, 1, 7, libs / 'Value.snex', 0, 'Value')
        self.stop_documents()

    def test_library_private_navigation_context(self):
        shared = 'struct Voice {\nint get() { return 7; }\n};\n'
        entries = {'Voice.snex': shared}
        for version in [1, 2]:
            entries[f'tone.{version}.0.0.snexlib'] = (
                'namespace audio {\nstruct Release' + str(version) + ' {};\n#include "Voice.snex"\n}\n'
                '#lib\nexport namespace audio;\n#endlib\n')
        uri, libs = self.library_project(entries)
        private = libs / 'Voice.snex'
        self.server.send(open_document(uri, 1, '#include <tone>\naudio::Voice voice;\n'))
        self.library_target(uri, 1, 8, private, 0, 'Voice')
        self.server.send(close_document(uri))
        self.assertEqual(self.diagnostics(uri, 1), [])
        # Navigation carries the selected release into the private buffer without guessing on direct open.
        text = shared.replace('return 7', 'Rel|; return 7')
        labels = [i['label'] for i in self.complete_at(text, uri=private.as_uri())]
        self.assertIn('Release2', labels)
        self.assertNotIn('Release1', labels)
        direct = [i['label'] for i in self.complete_at(text, uri=private.as_uri())]
        self.assertNotIn('Release2', direct)
        self.stop_documents()

    def test_library_wrapped_symbols(self):
        fixture = (Path(__file__).parent / 'graph_tests/Imports.snex').read_text()
        implementation = fixture.split('#endgraph')[1].lstrip()
        uri, libs = self.library_project({
            'trim/trim.snexlib': '#include "Trimmer.snex"\n#lib\nimport Trimmer;\n'
                                 '/** Public level. */\nexport Trimmer as Level;\n#endlib\n',
            'trim/Trimmer.snex': implementation})
        author = libs / 'trim/trim.snexlib'
        partial = author.read_text().replace('import Trimmer;', 'import Tri|;')
        self.assertIn('Trimmer', [i['label'] for i in self.complete_at(partial, uri=author.as_uri())])
        code = '#include <trim>\ntrim::Level<1> unit;\nvoid test() { unit.reset(); }\n'
        items = self.complete_at(code.replace('Level', '|'), uri=uri)
        self.assertIn('Level', [i['label'] for i in items])
        self.assertNotIn('Trimmer', [i['label'] for i in items])
        items = self.complete_at(code.replace('reset()', 'res|'), uri=uri)
        self.assertIn('reset', [i['label'] for i in items])
        self.server.send(open_document(uri, 1, code))
        self.assertIn('Public level.', self.navigation('hover', uri, 1, 7)['contents']['value'])
        self.library_target(uri, 1, 7, libs / 'trim/Trimmer.snex', 0, 'Trimmer')
        reset_line = next(i for i, line in enumerate(implementation.splitlines()) if 'void reset(' in line)
        self.library_target(uri, 2, 20, libs / 'trim/Trimmer.snex', reset_line, 'reset')
        self.stop_documents()

    def test_library_author_symbols(self):
        entry = '#lib <detail>\nusing Gain = core.gain; export Gain;\n#endlib\n#lib\nimport detail as d;\nexport d::Gain;\n#endlib\n'
        _, libs = self.library_project({'tone/tone.snexlib': entry,
                                        'tone/helper.snexlib': '#lib\nusing A = math.add; export A;\n#endlib\n'})
        uri = (libs / 'tone/tone.snexlib').as_uri()
        sibling = entry.replace('import detail as d;', 'import hel|;')
        self.assertEqual([i['label'] for i in self.complete_at(sibling, uri=uri)], ['helper'])
        changed = entry.replace('Gain', 'Level')
        items = self.complete_at(changed.replace('d::Level', 'd::L|'), uri=uri)
        self.assertEqual([i['label'] for i in items], ['Level'])
        suite = '#test\nint inspectLevel() { return 1; }\nint f() { return insp|; }\n#endtest\n' + entry
        self.assertIn('inspectLevel', [i['label'] for i in self.complete_at(suite, uri=uri)])
        production = '#test\nint inspectLevel() { return 1; }\n#endtest\nint f() { return insp|; }\n' + entry
        self.assertNotIn('inspectLevel', [i['label'] for i in self.complete_at(production, uri=uri)])
        self.stop_documents()

    def test_graph_inspection(self):
        self.start_documents()
        uri = 'untitled:cables'
        lines = ['#graph', 'const convert Period { $hz -> $ms };', 'export {',
                 ' Graph:core.fix_delay[@d] -> core.gain[@g];',
                 ' Parameters:{ Rate[$hz] => { $hz -> $ms } => (@d.DelayTime, @g.Smoothing);',
                 ' Fade[$hz] => Period => @d.FadeTime; };', '};', '#endgraph']
        self.server.send(open_document(uri, 1, '\n'.join(lines)))
        def hover(col):
            return self.navigation('hover', uri, 4, col)['contents']['value']
        self.assertIn('Freq2Ms', hover(lines[4].index('$ms')))
        fan = hover(lines[4].rindex('=>'))
        for text in ('$ms', '@d.DelayTime', '@g.Smoothing'):
            self.assertIn(text, fan)
        self.assertIn('Scaled input', hover(lines[4].index('DelayTime')))
        target = self.navigation('definition', uri, 5, lines[5].index('Period'))
        self.assertEqual(target['range']['start'], {'line': 1, 'character': lines[1].index('Period')})
        refs = self.navigation('references', uri, 3, lines[3].index('@d') + 1)
        self.assertEqual([r['range']['start']['line'] for r in refs], [4, 5])
        self.stop_documents()

    def test_graph_raw_and_matching(self):
        self.start_documents()
        uri = 'untitled:raw'
        lines = ['#graph', 'export {', ' Graph:core.peak |=> (@a.Value, @b.Value) -> math.mul[@a] -> math.add[@b] -> core.gain[@g];',
                 ' Parameters:{ Level <=> @g.Gain; };', '};', '#endgraph']
        self.server.send(open_document(uri, 1, '\n'.join(lines)))
        raw = self.navigation('hover', uri, 2, lines[2].index('|=>') + 2)['contents']['value']
        for text in ('control.unscaler', '@a.Value', '@b.Value'):
            self.assertIn(text, raw)
        match = self.navigation('hover', uri, 3, lines[3].index('<=>'))['contents']['value']
        for text in ('Inherited from @g.Gain', 'default', '$db'):
            self.assertIn(text, match)
        self.stop_documents()

    def test_graph_completion_comments(self):
        self.start_documents()
        prefix = '#graph <Main>\n/** Fold this node */\n.myclass { Folded: true; };\n'
        classes = self.complete_at(prefix + '.|\n#endgraph', '.')
        self.assertEqual([item['label'] for item in classes], ['.myclass'])
        self.assertEqual(classes[0]['documentation'], 'Fold this node')
        prefix += ('/** this is my doc */\nusing something = core.gain;\n'
                   '/** One instance.\n * Keep its state.\n */\ndefine @funky = something;\n'
                   '/** Input trim.\n * @param Gain: In dB.\n */ using Trim = core.gain;\n'
                   '/* @unknown literal */ using Plain = core.gain;\n'
                   '/** Stale. */\n// using disabled = core.gain;\nusing nope = core.gain;\n'
                   '/** Double the input */\nconst operator Twice { *= 2 };\n'
                   '/** A pair */\ntemplate Pair<T> = T -> T;\nusing Silent = math.clear;\n')
        for fragment, label, expected in [('som', 'something', 'this is my doc'),
                                          ('@fu', '@funky', 'One instance.\nKeep its state.'),
                                          ('Twi', 'Twice', 'Double the input'), ('Pai', 'Pair', 'A pair'),
                                          ('Tri', 'Trim', 'Input trim.'), ('Pla', 'Plain', ''),
                                          ('nop', 'nope', ''),
                                          ('Sil', 'Silent', '')]:
            items = self.complete_at(prefix + 'export ' + fragment + '|;\n#endgraph')
            item = next(i for i in items if i['label'] == label)
            self.assertEqual(item.get('documentation', ''), expected, label)
        blocks = (prefix + 'export Silent;\n#endgraph\n#graph <Other>\n'
                  '/** Local trim */\nusing Trim = math.clear;\nexport Tri|;\n#endgraph')
        trims = [i for i in self.complete_at(blocks) if i['label'] == 'Trim']
        self.assertEqual([i['documentation'] for i in trims], ['Local trim'])
        for item in self.complete_at(prefix + 'const |\n#endgraph'):
            self.assertIn('const ' + item['label'] + ' ', item['documentation'])
            if item['label'] == 'expr':
                self.assertIn('Sat<2>', item['documentation'])
        self.stop_documents()

    def test_graph_public_parameter_help(self):
        self.start_documents()
        for explicit in (True, False):
            doc = ' * @param Volume: Adjusts the output level in decibels.' if explicit else ''
            lines = ['#graph <Trim>', '/** A gain stage.', doc, ' */', 'define @stage {',
                     ' Graph: core.gain[@gain]; Parameters: { Volume <=> @gain.Gain; };', '};',
                     'export { Graph: @stage; Parameters: { Input <=> @stage.Volume; }; };', '#endgraph']
            source = '\n'.join(lines)
            expected = 'Adjusts the output level in decibels.' if explicit else 'core.gain.Gain'
            start = lines[7].index('Volume')
            for marked in ('|', 'Vo|', 'Vo|lume'):
                item, = self.complete_at(source.replace('@stage.Volume', '@stage.' + marked))
                self.assertEqual(item['label'], 'Volume')
                self.assertIn(expected, item['documentation'])
                self.assertEqual(item['textEdit'], dict(newText='Volume', range=dict(
                    start=dict(line=7, character=start), end=dict(line=7, character=start + len(marked) - 1))))
            uri = 'untitled:stage' + str(explicit)
            self.server.send(open_document(uri, 1, source))
            text = self.navigation('hover', uri, 7, start + 1)['contents']['value']
            for fragment in (expected, 'Inherited from @stage.Volume: default 0', '$db', '-100 .. 0'):
                self.assertIn(fragment, text)
            if explicit:
                self.assertNotIn('core.gain.Gain', text)
            target = self.navigation('definition', uri, 7, start + 1)
            self.assertEqual(target['range']['start'], dict(line=5, character=lines[5].index('Volume')))
            self.server.send(close_document(uri))
            self.diagnostics(uri, 1)
        self.stop_documents()

    def test_graph_nested_parameter_help(self):
        self.start_documents()
        prefix = ('#graph <Test>\nusing Inner { Graph:core.gain[@g]; Parameters:{ Level <=> @g.Gain; }; };\n'
                  'using Outer { Graph:chain:Inner[@i]; Parameters:{ Volume <=> @i.Level; }; };\n'
                  'export { Graph:Outer[@stage]; Parameters:{ Input <=> @stage.Vo|; }; };\n#endgraph')
        item, = self.complete_at(prefix)
        self.assertIn('core.gain.Gain', item['documentation'])
        item, = self.complete_at(prefix.replace('using Inner', '/** @param Level: Inner help. */ using Inner'))
        self.assertEqual(item['documentation'], 'Inner help.')
        self.stop_documents()

    def test_graph_declaration_completion(self):
        self.start_documents()
        prefix = ('#graph <Main>\n.myClass { Folded:true; };\nusing MyGain = core.gain;\n'
                  'define @funky = MyGain;\nconst convert hz2ms { $hz -> $ms };\n'
                  'const expr Clip { Math.tanh(input) };\nconst operator Boost { *= 2 };\n'
                  'const value LEVEL = 2;\nconst range Bounds = 0 .. 10;\n')

        def items(fragment, trigger=None):
            return self.complete_at(prefix + fragment + '\n#endgraph', trigger)

        def labels(fragment):
            return [item['label'] for item in items(fragment)]

        for fragment, trigger, name, word in [('export @fu|typo;', '@', '@funky', '@futypo'),
                                               ('export MyGain[.myCl|];', '.', '.myClass', '.myCl')]:
            item, = items(fragment, trigger)
            self.assertEqual(item['textEdit']['newText'], name)
            start = fragment.index(trigger)
            edit = item['textEdit']['range']
            self.assertEqual((edit['start']['character'], edit['end']['character']), (start, start + len(word)))
        self.assertIn('MyGain', labels('export MyG|;'))
        self.assertIn('Source', labels('template Pass<Source> = Sou|; export empty;'))
        self.assertNotIn('Source', labels('template Pass<Source> = Source; export Sou|;'))
        self.assertNotIn('Source', labels('template Pass<Source> = ; export Sou|;'))
        self.assertEqual(labels('const |'), ['value', 'convert', 'range', 'expr', 'operator'])
        self.assertEqual([i['label'] for i in self.complete_at('#parameters <Filter>\nconst |\n#endparameters')],
                         ['value', 'range'])
        for fragment, name in [('export core.peak => hz2|;', 'hz2ms'), ('export Cl|;', 'Clip'),
                               ('export Boo|;', 'Boost'), ('export core.gain[Gain:LEV|];', 'LEVEL'),
                               ('export { Parameters:{ X[Range:Bou|]; }; };', 'Bounds')]:
            self.assertIn(name, labels(fragment))
        self.assertNotIn('@funky', labels('export @funky;\n#endgraph\n#graph <Other>\nexport @fu|;'))
        self.stop_documents()

    def test_graph_domains(self):
        self.start_documents()
        def labels(fragment):
            return {i['label'] for i in self.complete_at('#graph\n' + fragment + '\n#endgraph')}
        native = labels('{ $hz -> | }')
        self.assertIn('$ms', native)
        self.assertNotIn('$db', native)
        self.assertIn('$any', labels('{ $hz -> input -> $| }'))
        self.assertIn('DelayTime', labels('export { Graph:core.fix_delay[@d]; Parameters:{ X => @d.|; }; };'))
        self.assertNotIn('DelayTime', labels('template T<X> = control.pma => X.|;'))
        self.stop_documents()

    def test_graph_imports(self):
        self.start_documents()
        helper = ('\ntemplate <int NV> struct Filter { SNEX_NODE(Filter);\n'
                  'template <int P> void setParameter(double value) {} };\n'
                  '#parameters <Filter>\nexport { Cutoff[20 .. 20000 $hz, DefaultValue:200]; };\n#endparameters')
        def labels(fragment):
            return {i['label'] for i in self.complete_at('#graph <Effect>\n' + fragment + '\n#endgraph' + helper)}
        self.assertIn('Filter', labels('import Fi|; export empty;'))
        self.assertIn('Cutoff', labels('import Filter; export Filter[Cu|];'))
        self.assertIn('Cutoff', labels('import Filter; export { Graph:Filter[@f]; Parameters:{ F <=> @f.|; }; };'))
        uri = 'untitled:imports'
        self.server.send(open_document(uri, 1, '#graph <Effect>\nimport Filter;\nexport empty;\n#endgraph' + helper))
        issues = self.diagnostics(uri, 1)
        self.assertTrue(any('unused import Filter' in e['message'] and e['range']['start']['line'] == 1
                            for e in issues), issues)
        self.stop_documents()

    def test_graph_container_properties(self):
        self.start_documents()
        uri = 'untitled:properties'
        line = 'export chain[Locked:true, UnknownFlag:true]:(core.gain -> math.add);'
        self.server.send(open_document(uri, 1, '#graph <Effect>\n' + line + '\n#endgraph'))
        issues = self.diagnostics(uri, 1)
        self.assertEqual(len(issues), 1, issues)
        self.assertIn('Unsupported property UnknownFlag on container.chain', issues[0]['message'])
        self.assertEqual(issues[0]['range']['start'], {'line': 1, 'character': line.index('UnknownFlag')})
        self.stop_documents()

    def test_graph_related_locations(self):
        self.start_documents()
        uri = 'untitled:trace'
        lines = ['#graph', 'template Ratio<T> = control.pma => T.FreqRatio;',
                 'template Outer<X> = Ratio<X>;', 'export { Graph:Outer<@d> -> core.fix_delay[@d]; };', '#endgraph']
        self.server.send(open_document(uri, 1, '\n'.join(lines)))
        issue = self.diagnostics(uri, 1)[0]
        self.assertEqual([f['message'] for f in issue['relatedInformation']], ['Ratio', 'Outer'])
        self.assertEqual(issue['range']['start']['line'], 3)
        formal = self.navigation('definition', uri, 1, lines[1].index('T.'))
        self.assertEqual(formal['range']['start']['character'], lines[1].index('<T') + 1)
        self.stop_documents()

    def test_graph_unit_warning(self):
        self.start_documents()
        uri = 'untitled:units'
        lines = ['#graph', 'export {', '    Graph:core.fix_delay[@d];',
                 '    Parameters:{ Rate[$hz] => @d.DelayTime; };', '};', '#endgraph']
        self.server.send(open_document(uri, 1, '\n'.join(lines)))
        issues = self.diagnostics(uri, 1)
        self.assertFalse(any(d['severity'] == 1 for d in issues), issues)
        hints = [d for d in issues if 'Insert { $hz -> $ms }' in d['message']]
        self.assertEqual(len(hints), 1, issues)
        self.assertEqual(hints[0]['severity'], 2)
        self.assertEqual(hints[0]['range']['start'], {'line': 3, 'character': lines[3].index('@d')})
        self.stop_documents()

    def test_graph_keywords(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:keywords'
        lines = ['#graph', 'using Level = core.gain;', 'template Twice<T> = T -> T;',
                 'define @gain = Level;', 'export {', '    Graph:@gain -> empty;',
                 '    Parameters:{ Volume <=> @gain.Gain; };', '};', '#endgraph']
        self.server.send(open_document(uri, 1, '\n'.join(lines)))
        target = self.navigation('definition', uri, 5, lines[5].index('gain'))
        self.assertEqual(target['range']['start'], {'line': 3, 'character': lines[3].index('gain')})
        refs = self.navigation('references', uri, 3, lines[3].index('gain'))
        self.assertEqual([r['range']['start']['line'] for r in refs], [5, 6])
        for row, name in [(0, '#graph'), (1, 'using'), (2, 'template'), (3, 'define'), (4, 'export'),
                          (5, 'Graph'), (5, 'empty'), (6, 'Parameters'), (8, '#endgraph')]:
            col = lines[row].index(name)
            hover = self.navigation('hover', uri, row, col)
            self.assertIn('### `' + name + '`', hover['contents']['value'])
            self.assertEqual(hover['range']['end']['character'], col + len(name))
        self.stop_documents()
        self.start_documents()
        for marked, name in [('#gr|', '#graph'), ('#graph\n#endg|', '#endgraph'),
                             ('#graph\ntem|', 'template'), ('#graph\nexport { Gr|', 'Graph')]:
            item = next(i for i in self.complete_at(marked) if i['label'] == name)
            self.assertEqual(item['textEdit']['newText'], name)
            self.assertEqual(item['textEdit']['range']['start']['character'], marked.split('\n')[-1].index('Gr') if name == 'Graph' else 0)
            self.assertIn(name, item['documentation'])
        self.stop_documents()

    def test_reverb_hover(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:reverb'
        self.server.send(open_document(uri, 1, '#graph\nfx.reverb[Damping:0.5, Width:0.5]\n#endgraph'))
        self.diagnostics(uri, 1)
        def help_at(row, col):
            return self.navigation('hover', uri, row, col)['contents']['value']
        summary = help_at(1, 4).split('\n\n')[1]
        self.assertIn('without mixing in the dry signal', summary)
        damping = help_at(1, 12).split('\n\n')[1]
        self.assertIn('absorption', damping)
        self.assertNotIn('Stereo width', help_at(1, 24))
        source = ('#include <fx>\nfx::reverb r;\nvoid test(ProcessData<2>& data)\n{\n'
                  '    r.setDamping(0.5);\n    r.process(data);\n    r.reset();\n}')
        self.server.send(change(uri, 2, source))
        self.diagnostics(uri, 2)
        self.assertIn(summary, help_at(1, 6))
        setter = help_at(4, 9)
        for part in (damping, 'Range: `0 .. 1`', 'Default: `0.5`'):
            self.assertIn(part, setter)
        process = help_at(5, 9)
        for channels in (1, 2):
            self.assertIn(f'process(ProcessData<{channels}>& data)', process)
        self.assertIn('without mixing in the dry signal', process)
        self.assertIn('comb and allpass delay buffers', help_at(6, 8))
        self.stop_documents()

    def test_graph_control_help(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:control-help'
        line = ('control.minmax2norm[Value:0.2] -> control.delay_cable[Value:0.3] -> '
                'control.midi[Mode:Gate] -> control.pack8_writer[Value8:0.1]')
        self.server.send(open_document(uri, 1, '#graph\nexport { Graph:' + line + '; };\n#endgraph'))
        self.diagnostics(uri, 1)
        for name, phrase in [('Value:0.2', 'clipped'), ('Value:0.3', 'restarts the wait'),
                             ('Mode', 'note number'), ('Value8', 'eighth slider')]:
            column = len('export { Graph:') + line.index(name) + 1
            hover = self.navigation('hover', uri, 1, column)
            self.assertIn(phrase, hover['contents']['value'])
        self.stop_documents()

    def test_graph_source_and_routing_help(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:source-help'
        line = 'core.gain[ResetValue:-12] -> envelope.simple_ar[Gate:1] -> routing.receive[Feedback:0.2]'
        self.server.send(open_document(uri, 1, '#graph\n' + line + '\n#endgraph'))
        self.diagnostics(uri, 1)
        for name, phrase in [('ResetValue', 'Initial level in dB'), ('Gate', 'manually'),
                             ('Feedback', 'only to the received audio')]:
            hover = self.navigation('hover', uri, 1, line.index(name) + 1)
            self.assertIn(phrase, hover['contents']['value'])
        self.stop_documents()

    def test_graph_native_alias_help(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:math-help'
        source = '#graph\nmath.mul[Value:0.5] -> math.abs[Value:0] -> math.table\n#endgraph'
        self.server.send(open_document(uri, 1, source))
        self.diagnostics(uri, 1)
        line = source.splitlines()[1]
        for name, summary in [('mul', 'Multiplies each sample'), ('abs', 'full-wave rectification'),
                              ('table', 'linear interpolation')]:
            hover = self.navigation('hover', uri, 1, line.index(name))
            self.assertIn(summary, hover['contents']['value'])
        for col, text in [(line.index('Value'), 'Linear gain factor'), (line.rindex('Value'), 'Unused')]:
            self.assertIn(text, self.navigation('hover', uri, 1, col)['contents']['value'])
        self.stop_documents()

    def test_graph_choices(self):
        self.start_documents()
        modes = self.complete_at('#graph\ncontrol.xfader[Mode:|]')
        self.assertEqual([i['label'] for i in modes], ['Switch', 'Linear', 'Overlap', 'Squared', 'RMS',
                                                      'Cosine', 'CosineHalf', 'Harmonics', 'Threshold'])
        self.assertEqual(modes[6]['textEdit']['newText'], 'CosineHalf')
        self.assertIn('Cosine Half', modes[6]['documentation'])
        types = self.complete_at('#graph\njdsp.jlinkwitzriley[Type:|]')
        self.assertEqual([i['label'] for i in types], ['LP', 'HP', 'AP'])
        self.stop_documents()

    def test_graph_native_family_choices(self):
        self.start_documents()
        for path, labels in [('control.midi', ['Gate', 'Velocity', 'NoteNumber', 'Frequency', 'Random']),
                             ('control.file_analyser', ['Peak', 'Pitch', 'Length']),
                             ('control.timer', ['Ping', 'Toggle', 'Random', 'Custom']),
                             ('control.smoothed_parameter_unscaled', ['NoSmoothing', 'LinearRamp', 'LowPass'])]:
            items = self.complete_at('#graph\n' + path + '[Mode:|]')
            self.assertEqual([i['label'] for i in items], labels, path)
        self.stop_documents()

    def test_graph_wrapper_completion(self):
        self.start_documents()
        entries = {item['label']: item for item in self.complete_at('#graph\nexport |')}
        for name in ('chain', 'empty', 'midi', 'no_midi', 'sidechain', 'repitch', 'dynamic_blocksize'):
            self.assertIn(name, entries[name]['documentation'])
        for name in ('event', 'init', 'fix', 'mod', 'midichain'):
            self.assertNotIn(name, entries)
        qualified = {item['label'] for item in self.complete_at('#graph\nexport wrap.|')}
        self.assertIn('oversample', qualified)
        self.assertTrue(qualified.isdisjoint({'init', 'fix', 'mod'}))
        for fragment, labels in [('frame<|', ['1', '2']), ('frame[Channels:|', ['1', '2']),
                                 ('fix_block<|', ['8', '16', '32', '64', '128', '256']),
                                 ('wrap.oversample<|', ['2', '4', '8', '16']),
                                 ('oversample<4>[Dynamic:|', ['true']),
                                 ('repitch[Interpolation:|', ['Cubic', 'Linear', 'None'])]:
            items = self.complete_at('#graph\nexport ' + fragment)
            self.assertEqual([item['label'] for item in items], labels, fragment)
        self.stop_documents()

    def test_oversampling_choices(self):
        self.start_documents()
        for field, labels in [('Factor', ['2', '4', '8', '16']), ('Dynamic', ['true']),
                              ('FilterType', ['Polyphase', 'FIR'])]:
            items = self.complete_at('#graph\noversample[' + field + ':|]')
            self.assertEqual([i['label'] for i in items], labels)
        self.stop_documents()

    def test_envelope_endpoints(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:envelope'
        self.server.send(open_document(uri, 1, '#graph\nenvelope.ahdsr[Gate:1]\n#endgraph'))
        self.diagnostics(uri, 1)
        node = self.navigation('hover', uri, 1, 10)['contents']['value']
        for part in ('Polyphonic', 'Processes audio', 'Handles HISE events', 'Modulation outputs',
                     '`CV`', '`Gate`', 'release tail'):
            self.assertIn(part, node)
        gate = self.navigation('hover', uri, 1, 16)['contents']['value']
        self.assertIn('Opens or releases', gate)
        self.assertNotIn('release tail', gate)
        self.server.send(completion(uri, 1, 15))
        inputs = [i['label'] for i in self.reply(10)]
        self.assertEqual(inputs.count('Gate'), 1)
        self.assertNotIn('CV', inputs)
        self.stop_documents()

    def test_graph_documentation(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:graph'
        lines = ['// #graph', '#graph', 'control.xfader[]', 'control.xfader[', '    Mode:RMS, Value:',
                 '    // control.xfader', '    Comment:"control.xfader"', 'fx.reverb[Damping:0.5]', '#endgraph']
        self.server.send(open_document(uri, 1, '\r\n'.join(lines)))
        # The incomplete graph publishes diagnostics independently of the hover and completion replies.
        self.diagnostics(uri, 1)
        hover = self.navigation('hover', uri, 2, 10)
        self.assertEqual(hover['range'], dict(start=dict(line=2, character=8), end=dict(line=2, character=14)))
        text = hover['contents']['value']
        for part in ('### control.xfader', 'Outside signal path', 'Value', 'NumParameters', 'Harmonics',
                     'Common mistakes', 'control.branch_cable'):
            self.assertIn(part, text)
        self.assertIn('Fade curve', self.navigation('hover', uri, 4, 5)['contents']['value'])
        self.assertIn('Crossfade position', self.navigation('hover', uri, 4, 16)['contents']['value'])
        self.assertIn('absorption', self.navigation('hover', uri, 7, 12)['contents']['value'])
        for line in (5, 6):
            self.assertIsNone(self.navigation('hover', uri, line, lines[line].index('xfader')))
        for line, col, expected in [(2, 8, 'xfader'), (3, 15, 'Value'), (4, 9, 'RMS')]:
            self.server.send(completion(uri, line, col))
            self.assertIn(expected, [i['label'] for i in self.reply(10)])
        self.stop_documents()

    def test_navigation_snapshot(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown', 'plaintext']}}})
        uri = 'file:///C%3A/Unsaved%20test.snex'
        source = ('int gainExtra; int gain;\r\nfloat read(float gain) {\r\n'
                  '    /*\U0001f600*/ return gain;\r\n}\r\n// gain\r\nint broken = ;')
        self.server.send(open_document(uri, 1, source))
        self.navigation('hover', uri, 2, 7, -32602)
        hover = self.navigation('hover', uri, 2, 18)
        self.assertEqual(hover['contents']['kind'], 'markdown')
        self.assertIn('float gain', hover['contents']['value'])
        self.assertEqual(hover['range'], dict(start=dict(line=2, character=18), end=dict(line=2, character=22)))
        target = self.navigation('definition', uri, 2, 19)
        self.assertEqual(target, dict(uri=uri, range=dict(start=dict(line=1, character=17),
                                                          end=dict(line=1, character=21))))
        self.assertIsNone(self.navigation('hover', uri, 2, 22))
        self.assertIsNone(self.navigation('definition', uri, 4, 4))
        self.server.send(change(uri, 2, '/*\U0001f600*/ int gain;\r\nint f() { return gain; }'))
        target = self.navigation('definition', uri, 1, 18)
        self.assertEqual(target['range']['start'], dict(line=0, character=11))
        self.server.send(close_document(uri))
        self.diagnostics(uri, 2)
        self.assertIsNone(self.navigation('definition', uri, 1, 18))
        self.assertIsNone(self.navigation('documentSymbol', uri))
        self.stop_documents()

    def test_navigation_receivers(self):
        self.start_documents()
        uri = 'untitled:members'
        source = ('struct Meter { float level; };\nMeter m;\nfloat level;\nfloat f() { return m.level; }\n'
                  'double x() { return Math.sin(Math.PI); }\nint gainExtra;\nint y() { return gain; }\n'
                  'void reset(ModValue& v) { v.getModValue(); }')
        self.server.send(open_document(uri, 1, source))
        self.assertEqual(self.navigation('definition', uri, 3, 22)['range']['start'], dict(line=0, character=21))
        self.assertEqual(self.navigation('definition', uri, 1, 1)['range']['start'], dict(line=0, character=7))
        self.assertIsNone(self.navigation('definition', uri, 4, 26))
        hover = self.navigation('hover', uri, 4, 26)['contents']
        self.assertEqual(hover['kind'], 'plaintext')
        self.assertIn('Math.sin(float', hover['value'])
        self.assertIn('Math.sin(double', hover['value'])
        self.assertNotIn('sinh', hover['value'])
        self.assertIn('Radians in half a cycle', self.navigation('hover', uri, 4, 35)['contents']['value'])
        self.assertIn('getModValue', self.navigation('hover', uri, 7, 30)['contents']['value'])
        for method in ('hover', 'definition'):
            self.assertIsNone(self.navigation(method, uri, 6, 18))
        self.stop_documents()

    def test_document_symbols(self):
        self.start_documents({'textDocument': {'documentSymbol': {'hierarchicalDocumentSymbolSupport': True}}})
        uri = 'untitled:outline'
        source = ('namespace dsp {\r\nstruct Meter {\r\n    float level;\r\n'
                  '    float read(float input) { float result = input; return result; }\r\n};\r\n}\r\n'
                  'enum Mode { Dry, Wet };\r\nvoid process() { Math.sin(1.0); int m = Mode::Wet; }')
        self.server.send(open_document(uri, 1, source))
        ns, mode, process = self.navigation('documentSymbol', uri)
        meter, = ns['children']
        level, read = meter['children']
        result, = read['children']
        self.assertEqual([(i['name'], i['kind']) for i in (ns, meter, level, read, result, mode, process)],
                         [('dsp', 3), ('Meter', 23), ('level', 8), ('read', 6), ('result', 13), ('Mode', 10),
                          ('process', 12)])
        self.assertEqual([i['name'] for i in mode['children']], ['Dry', 'Wet'])
        self.assertEqual([i['name'] for i in process['children']], ['m'])
        wet = self.navigation('definition', uri, 7, 47)
        self.assertEqual(wet['range'], mode['children'][1]['selectionRange'])
        self.assertEqual(meter['range'], dict(start=dict(line=1, character=0), end=dict(line=4, character=2)))
        self.assertEqual(level['selectionRange'], dict(start=dict(line=2, character=10), end=dict(line=2, character=15)))
        self.assertEqual(level['range']['end'], dict(line=2, character=16))
        self.server.send(change(uri, 2, 'int bad = ;\nint recovered;'))
        self.assertIn('recovered', [i['name'] for i in self.navigation('documentSymbol', uri)])
        self.stop_documents()

    def test_navigation_overloads_and_macros(self):
        self.start_documents()
        uri = 'untitled:overloads'
        self.server.send(open_document(uri, 1, '#define T float\nT expanded;\nint pick(int x) { return x; }\n'
                                       'float pick(float x) { return x; }\nint f() { return pick(1); }'))
        items = self.navigation('documentSymbol', uri)
        self.assertEqual([i['name'] for i in items if i['name'] != 'expanded'], ['pick', 'pick', 'f'])
        self.assertTrue(all(i['location']['uri'] == uri for i in items))
        definitions = self.navigation('definition', uri, 4, 18)
        self.assertEqual(sorted(i['range']['start']['line'] for i in definitions), [2, 3])
        self.assertEqual(self.navigation('definition', uri, 3, 7)['range']['start']['line'], 3)
        # A length-changing expansion must not send the editor to the middle of an identifier.
        self.server.send(change(uri, 2, '#define T float\nT expanded;\nfloat x() { return expanded; }'))
        target = self.navigation('definition', uri, 2, 22)
        if target is not None:
            self.assertEqual(target['range'], dict(start=dict(line=1, character=2), end=dict(line=1, character=10)))
        self.stop_documents()

    def test_completion_receivers_and_edits(self):
        self.start_documents()
        prefix = "namespace Audio { int gain = 1; }\r\nvoid f() { /*\U0001f600*/ Audio::"
        item, = self.complete_at(prefix + "ga|inTypo; }")
        self.assertEqual(item["label"], "gain")
        start = len(prefix.split("\n")[-1].encode("utf-16-le")) // 2
        self.assertEqual(item["textEdit"], {"newText": "gain", "range": {
            "start": dict(line=1, character=start), "end": dict(line=1, character=start + 8)}})
        self.assertEqual(self.complete_at("Audio:|", ":"), [])
        item, = self.complete_at(prefix + "|", ":")
        self.assertEqual(item["textEdit"]["newText"], "gain")
        self.assertIsInstance(item["documentation"], str)
        members = self.complete_at("struct S { int field = 1; }; void f() { S s; auto copy = s; copy.|", ".")
        self.assertIn("field", [item["label"] for item in members])
        methods = self.complete_at("void f(HiseEvent& e) { e.getN|")
        self.assertIn("getNoteNumber()", [m["textEdit"]["newText"] for m in methods])
        self.stop_documents()

    def test_javadoc_graph_edits(self):
        self.start_documents()
        uri = 'untitled:Noise.snex'
        code = ('int main() { return 1; }\r\n#graph\r\n/** Noise.\r\n    @param Value A custom value.\r\n*/\r\n'
                'define @noise = math.add;\r\nexport { Graph: @noise; Parameters: { Dudel <=> @noise.Value; }; };'
                '\r\n#endgraph')
        self.server.send(open_document(uri, 1, code))
        warning, = self.diagnostics(uri, 1)
        self.assertEqual(warning['severity'], 2)
        self.assertEqual(warning['message'], 'Expected @param name: text')
        self.assertEqual(warning['range'], dict(start=dict(line=3, character=11), end=dict(line=3, character=32)))
        fixed = code.replace('Value A', 'Value: A')
        self.server.send(change(uri, 2, fixed))
        self.assertEqual(self.diagnostics(uri, 2), [])
        self.server.send(change(uri, 3, fixed.replace('Value:', 'Unknown Input:')))
        warning, = self.diagnostics(uri, 3)
        self.assertEqual(warning['message'], 'Unknown @param Unknown Input')
        self.assertEqual(warning['range']['end'], dict(line=3, character=24))
        self.server.send(change(uri, 4, code.replace('/**', '/*')))
        self.assertEqual(self.diagnostics(uri, 4), [])
        self.stop_documents()

    def test_javadoc_snex_warnings(self):
        self.start_documents()
        uri = 'untitled:help.snex'
        code = ('/** Shape.\n * @member missing: Unknown.\n */\nstruct Shape { int x = 1; };\n'
                '/** Scale.\n * @param x: Signal.\n * @param x: Duplicate.\n * @param wrong: Wrong.\n'
                ' * @see Shape.x\n * @see missingLink\n * @see Math.abs\n * @see https://example.com\n'
                ' * @example missingTicks\n * @bogus text\n */\nfloat scale(float x) { return x; }')
        self.server.send(open_document(uri, 1, code))
        issues = self.diagnostics(uri, 1)
        spans = []
        for issue in issues:
            self.assertEqual(issue['severity'], 2, issue)
            start, end = issue['range']['start'], issue['range']['end']
            spans.append((start['line'], code.splitlines()[start['line']][start['character']:end['character']]))
        self.assertCountEqual(spans, [(1, 'missing'), (6, 'x'), (7, 'wrong'), (9, 'missingLink'),
                                      (12, '@example'), (13, '@bogus')])
        self.server.send(change(uri, 2, code.replace('return x;', 'return unresolved;')))
        mixed = self.diagnostics(uri, 2)
        self.assertTrue(any(i['severity'] == 1 for i in mixed), mixed)
        self.assertTrue(any(i['severity'] == 2 for i in mixed), mixed)
        self.stop_documents()

    def test_javadoc_overloaded_link(self):
        self.start_documents()
        uri = 'untitled:overloads.snex'
        code = ('/** @param i: Int. */ int alter(int i) { return i; }\n'
                '/** @param f: Float. */ float alter(float f) { return f; }\n'
                '/** @see alter */ int main() { return 1; }')
        self.server.send(open_document(uri, 1, code))
        issue, = self.diagnostics(uri, 1)
        self.assertEqual(issue['severity'], 2)
        self.assertEqual(issue['message'], 'Ambiguous @see alter')
        self.stop_documents()

    def test_live_snex_documentation(self):
        self.start_documents()
        code = ('/** Custom stage.\n * @member amount: Linear multiplier.\n * @member gain: Old.\n */\n'
                'class Stage { public:\n float amount = 1.0f;\n /** Direct. */ float gain = 1.0f;\n'
                ' /** Scale a sample.\n  * @param input: Unscaled sample.\n  * @returns The scaled sample.\n'
                '  * @warning Careful.\n  * @example `s.scale(1.0f);`\n  */\n'
                ' float scale(float input) { return input * amount; }\n};\n')
        items = self.complete_at(code + 'void f() { Sta|; }')
        self.assertIn('Custom stage.', next(i for i in items if i['label'] == 'Stage')['documentation'])
        items = self.complete_at(code + 'void f() { Stage s; s.|; }', '.')
        docs = {i['label']: i.get('documentation', '') for i in items}
        self.assertIn('Linear multiplier.', docs['amount'])
        self.assertIn('Direct.', docs['gain'])
        self.assertNotIn('Old.', docs['gain'])
        fragments = ('Scale a sample.', 'Unscaled sample.', 'The scaled sample.', 'Careful.', 's.scale(1.0f);')
        for fragment in fragments:
            self.assertIn(fragment, docs['scale'])
        items = self.complete_at(code.replace('return input', 'return inp|ut'))
        self.assertIn('Unscaled sample.', next(i for i in items if i['label'] == 'input')['documentation'])
        uri = 'untitled:live-snex'
        call = 'float f(float x) { Stage s; return s.scale(x); }'
        self.server.send(open_document(uri, 1, code + call))
        hover = self.navigation('hover', uri, code.count('\n'), call.index('scale') + 1)
        for fragment in fragments:
            self.assertIn(fragment, hover['contents']['value'])
        self.stop_documents()

    def test_live_snex_overloads(self):
        self.start_documents()
        code = ('/** Integer only. */ int alter(int x) { return x; }\n'
                '/** Floating only.\n * @unknown text\n * @param missing: Wrong.\n * @param x: Signal.\n */\n'
                'float alter(float x) { return x; }\n'
                '/** Stale. */\n// int disabled;\nint alternate() { return 1; }\n'
                '/** Box type.\n * @param N: Count.\n */ template <int N> struct Box { int value = 2; };\n')
        items = self.complete_at(code + 'void f() { alt|; }')
        overloads = [i['documentation'] for i in items if i['label'] == 'alter']
        self.assertEqual(len(overloads), 2)
        integer = next(d for d in overloads if 'Integer only.' in d)
        floating = next(d for d in overloads if 'Floating only.' in d)
        self.assertNotIn('Signal.', integer)
        self.assertIn('Signal.', floating)
        self.assertNotIn('Wrong.', floating)
        self.assertNotIn('Stale.', next(i for i in items if i['label'] == 'alternate')['documentation'])
        items = self.complete_at(code + 'void f() { Bo|; }')
        self.assertIn('Count.', next(i for i in items if i['label'] == 'Box')['documentation'])
        self.stop_documents()

    def test_live_snex_graph_isolation(self):
        self.start_documents()
        uri = 'untitled:mixed-help'
        lines = ['/** Ordinary help. */', 'int stage(int x) { return x; }',
                 '#graph <Test>', '/** Graph help. */ using stage = core.gain;', 'export stage;', '#endgraph',
                 'int f() { return stage(1); }']
        self.server.send(open_document(uri, 1, '\n'.join(lines)))

        def query(line):
            column = lines[line].index('stage') + 4
            self.server.send(completion(uri, line, column))
            item, = [i for i in self.reply(10) if i['label'] == 'stage']
            return item['documentation']

        self.assertIn('Ordinary help.', query(6))
        self.assertEqual(query(4), 'Graph help.')
        lines[0] = '/** Edited help. */'
        self.server.send(change(uri, 2, '\n'.join(lines)))
        self.assertIn('Edited help.', query(6))
        lines[0] = '// Private help.'
        self.server.send(change(uri, 3, '\n'.join(lines)))
        self.assertNotIn('help.', query(6))
        self.assertEqual(query(4), 'Graph help.')
        self.stop_documents()

    def test_completion_providers_and_comments(self):
        self.start_documents()
        for marked, label in (("flo|", "float"), ("HiseEv|", "HiseEvent"), ("spa|", "span"),
                              ("index::wr|", "wrapped"), ("#define TEST_MACRO 123\nint x = TEST_|", "TEST_MACRO")):
            items = self.complete_at(marked)
            item = next(i for i in items if i["label"] == label)
            self.assertTrue(item["textEdit"]["newText"].startswith(label))
            self.assertNotIn("${", item["textEdit"]["newText"])
        self.assertNotIn("TEST_MACRO", [i["label"] for i in self.complete_at("int x = TEST_|")])
        for comment in ("// Math.si|", "int x = 1; /* Math.si|", "/* comment\r\nMath.si|\r\n*/"):
            self.assertEqual(self.complete_at(comment), [])
        items = self.complete_at("/* comment\n*/ Math.si|")
        self.assertIn("sin()", [i["textEdit"]["newText"] for i in items])
        self.stop_documents()

    def test_completion_snippets_and_overloads(self):
        settings = {"snippetSupport": True, "documentationFormat": ["markdown", "plaintext"]}
        self.start_documents({"textDocument": {"completion": {"completionItem": settings}}})
        items = self.complete_at("void f() { Math.|", ".")
        sins = [i for i in items if i["label"] == "sin"]
        self.assertGreaterEqual(len(sins), 2)
        self.assertEqual(len({i["detail"] for i in sins}), len(sins))
        for item in sins:
            self.assertEqual(item["documentation"]["kind"], "markdown")
            self.assertEqual(item["insertTextFormat"], 2)
            self.assertTrue(item["textEdit"]["newText"].startswith("sin(${1:"))
        items = self.complete_at("void f() { Math.si|(1.0f); }")
        existing = [i["textEdit"]["newText"] for i in items if i["label"] == "sin"]
        self.assertEqual(existing, ["sin"] * len(sins))
        span = next(i for i in self.complete_at("spa|") if i["label"] == "span")
        self.assertEqual(span["insertTextFormat"], 2)
        self.assertTrue(span["textEdit"]["newText"].startswith("span<${1:"))
        self.assertIn("${2:", span["textEdit"]["newText"])
        functions = "int add(int a) { return a; } float add(float x) { return x; } void f() { ad|"
        items = [i for i in self.complete_at(functions) if i["label"] == "add"]
        self.assertEqual({i["detail"] for i in items}, {"add(int a)", "add(float x)"})
        self.stop_documents()

    def test_javadoc_internal_discovery(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        prefix = '#include <wrap>\n'
        labels = {item['label'] for item in self.complete_at(prefix + 'wrap::|')}
        self.assertIn('mod', labels)
        self.assertNotIn('init', labels)
        uri = 'untitled:internal-wrapper'
        self.server.send(open_document(uri, 1, prefix + 'wrap::init'))
        self.assertIn('Apply custom settings', self.navigation('hover', uri, 1, 7)['contents']['value'])

        library = ('/** Hidden helper.\n * @internal\n */ struct Helper { /** Stored value. */ int value = 0; };\n'
                   'struct Public { /** @internal */ int secret = 0; int visible = 0;\n'
                   '/** @internal */ int apply(int x) { return x; }\n'
                   'float apply(float x) { return x; } };\nHelper helper; Public obj;\n')
        types = {item['label'] for item in self.complete_at(library + '|')}
        self.assertNotIn('Helper', types)
        self.assertIn('Public', types)
        self.assertNotIn('value', [item['label'] for item in self.complete_at(library + 'helper.|')])
        members = self.complete_at(library + 'obj.|')
        self.assertNotIn('secret', [item['label'] for item in members])
        self.assertIn('visible', [item['label'] for item in members])
        apply, = [item for item in members if item['label'] == 'apply']
        self.assertIn('float', apply['detail'])
        uri = 'untitled:internal-library'
        call = 'int read() { return helper.value; }'
        self.server.send(open_document(uri, 1, library + call))
        row, col = library.count('\n'), call.index('value')
        self.assertIn('Stored value.', self.navigation('hover', uri, row, col)['contents']['value'])
        self.assertIsNotNone(self.navigation('definition', uri, row, col))
        self.stop_documents()

    def test_builtin_javadoc_pilot(self):
        self.start_documents({'textDocument': {'hover': {'contentFormat': ['markdown']}}})
        uri = 'untitled:builtin-javadoc'
        lines = ['PolyData<float, 2> voices;', 'heap<float> scratch;',
                 'float test(float x) { return Math.abs(x) + voices.get() + scratch.size(); }']
        self.server.send(open_document(uri, 1, '\n'.join(lines)))

        def hover(row, token):
            value = self.navigation('hover', uri, row, lines[row].index(token))
            return value['contents']['value']

        poly = hover(0, 'PolyData')
        self.assertIn('`ElementType`: The type stored independently for each voice.', poly)
        self.assertIn('PolyData<float, NV> gainValues;', poly)
        self.assertIn('float& PolyData::get()', hover(2, 'get'))
        math = hover(2, 'abs')
        for scalar in ('int', 'float', 'double'):
            self.assertIn(f'{scalar} Math.abs({scalar} input)', math)
        self.assertEqual(math.count('`input`: Signed value.'), 3)
        self.assertEqual(math.count('`returns`: Absolute value.'), 3)
        heap = hover(1, 'heap')
        headings = ['Realtime safety', 'Element defaults', 'Element layout', 'Borrowed views']
        positions = [heap.index('Warning: ' + title) for title in headings]
        self.assertEqual(positions, sorted(positions))
        self.assertIn('float gain = 1.0f;', heap)
        self.assertIn('float gain = 0.0f;', heap)
        self.assertIn('Number of elements, not bytes.', hover(2, 'size'))
        self.assertEqual(self.diagnostics(uri, 1), [])
        self.stop_documents()

    def test_builtin_member_documentation(self):
        settings = {"documentationFormat": ["markdown"]}
        self.start_documents({"textDocument": {"completion": {"completionItem": settings}}})
        for receiver, names in (("PrepareSpecs", {"blockSize", "numChannels", "sampleRate"}),
                                ("FFTInfo", {"numBins", "inputDelta", "outputDelta"}),
                                ("ModValue", {"changed", "modValue"}),
                                ("StereoSample", {"loopRange", "rootNote", "data"}),
                                ("ExternalData", {"sampleRate", "numSamples"}),
                                ("ProcessData<2>", {"numSamples"})):
            items = self.complete_at(f"void test({receiver}& obj) {{ obj.|")
            fields = {i["label"]: i for i in items if i["kind"] == 5}
            self.assertTrue(names <= fields.keys(), (receiver, fields.keys()))
            for name, item in fields.items():
                self.assertEqual(item["textEdit"]["newText"], name)
                signature, body = item["documentation"]["value"].split("\n", 1)
                self.assertIn(name, signature)
                self.assertTrue(body.strip(), (receiver, name))
            if receiver == "PrepareSpecs":
                self.assertNotIn("voiceIndex", [i["label"] for i in items])
                doc = fields["blockSize"]["documentation"]["value"]
                self.assertIn("Maximum", doc)
                self.assertIn("shorter", doc)
                self.assertIn("`getNumSamples()`", doc)
        self.stop_documents()

    def test_builtin_documentation_coverage(self):
        settings = {"snippetSupport": True, "documentationFormat": ["markdown"]}
        self.start_documents({"textDocument": {"completion": {"completionItem": settings}}})
        types = [item for item in self.complete_at("|") if item["kind"] in (7, 22)]
        self.assertIn("span", [item["label"] for item in types])
        examples = set()
        def collect_examples(markdown):
            # Standalone fences and quoted positive examples only. Never treat Avoid as usage.
            examples.update(re.findall(r"^```cpp\n(.*?)\n```", markdown, re.DOTALL | re.MULTILINE))
            for code in re.findall(r"^> \*\*Example:\*\*\n> ```cpp\n> (.*?)\n> ```", markdown,
                                   re.DOTALL | re.MULTILINE):
                examples.add(code.replace("\n> ", "\n"))

        for item in types + self.complete_at('index::|'):
            summary = item["documentation"]["value"]
            collect_examples(summary)
            self.assertTrue(summary and not summary.startswith("SNEX type"), item["label"])
            # Keep the overview short; template parameters may need detailed element restrictions.
            overview = summary.partition("\n\n> ")[0].partition("```cpp")[0].partition("\n- `")[0]
            self.assertLess(len(overview), 300, item["label"])

        def check_functions(marked, minimum):
            methods = [i for i in self.complete_at(marked) if i["kind"] in (2, 3)]
            self.assertGreaterEqual(len(methods), minimum, marked)
            for method in methods:
                doc = method["documentation"]["value"]
                signature, body = doc.split("\n", 1)
                self.assertIn(method["label"], signature)
                self.assertTrue(body.strip(), signature)
                self.assertNotRegex(signature, r"\b(?:Param|arg|a)\d+\b")
                self.assertNotIn("$returnType", doc)
                collect_examples(body)
                is_void = re.match(r'^> `(?:template <[^>]+> )?void ', signature)
                self.assertEqual("`returns`: " in body, is_void is None, signature)
                for name in re.findall(r"\$\{\d+:[^}]*\s(\w+)\}", method["textEdit"]["newText"]):
                    self.assertIn(f"`{name}`: ", body, signature)
            return methods

        math = check_functions("Math.|", 121)
        self.assertEqual(len([m for m in math if m["label"] == "map"]), 2)
        for item in check_functions("ranges::|", 6):
            self.assertTrue(item["textEdit"]["newText"].startswith(item["label"] + "("))
        for receiver, minimum in (("HiseEvent", 12), ("ModValue", 4), ("ExternalData", 5), ("ExternalFunction", 5),
                                  ("DataReadLock", 1), ("MonoSample", 5), ("StereoSample", 5),
                                  ("sfloat", 6), ("sdouble", 6), ("FFTInfo", 6), ("ProcessDataDyn", 7),
                                  ("ProcessData<2>", 8), ("FrameProcessor<2>", 4), ("PolyData<float, 2>", 4),
                                  ("span<float, 4>", 1), ("dyn<float>", 2), ("heap<float>", 6),
                                  ("index::wrapped<4>", 3), ("index::normalised<float,index::wrapped<4>>", 5),
                                  ("wrap::fft_player<Meter>", 25), ("wrap::fft_analyser<Meter>", 18),
                                  ("wrap::fft_synthesiser<Meter>", 19), ("wrap::fix<2, Meter>", 9)):
            prefix = "#include <wrap>\nstruct Meter {}; " if receiver.startswith("wrap::") else ""
            check_functions(prefix + f"void test({receiver}& obj) {{ obj.|", minimum)

        # Validate the snippets as sent to the editor, without executing any of them.
        self.assertGreaterEqual(len(examples), 6)
        self.assertTrue(any("cell.gain = 1.0f;" in source for source in examples))
        self.assertTrue(any("channels[i].samples.referTo(input, input.size())" in source for source in examples))
        self.assertTrue(any("Math.gain2db(Math.sqrt(meanSquare))" in source for source in examples))
        self.assertTrue(any("ranges::from0To1Skew" in source for source in examples))
        self.assertTrue(any("notify.init(callbacks, slot)" in source for source in examples))
        for name in ('readCircular', 'readLoop', 'readCycle', 'readCurve'):
            self.assertTrue(any(name in source for source in examples), name)
        self.assertFalse(any("struct Cell { float gain = 1.0f;" in source for source in examples))
        uri = "untitled:api-example"
        for version, source in enumerate(sorted(examples), 1):
            self.server.send(open_document(uri, version, source) + save(uri))
            self.assertEqual(self.diagnostics(uri, version), [], source)
        self.stop_documents()

    def check_optional_catalogue(self, schemas, paths, builtins):
        groups = {
            'data': {f'data::{policy}::{resource}' for policy in ('embedded', 'external')
                     for resource in ('table', 'sliderpack', 'audiofile', 'filter', 'displaybuffer')},
            'parameter': {'parameter::' + name for name in
                          ('empty', 'plain', 'expression', 'from0To1', 'to0To1', 'chain', 'list')},
            'container': {'container::chain'},
            'wrap': {'FFTCurrentSample', 'wrap::data', 'wrap::midi', 'wrap::fix',
                     'wrap::fix_block', 'wrap::frame', 'wrap::mod', 'wrap::node', 'wrap::fft', 'wrap::fft_player',
                     'wrap::fft_analyser', 'wrap::fft_synthesiser'},
            'sample_analysis': {'AnalysisReader', 'AnalysisWriter', 'AnalysisPass', 'sample_analysis::Reader',
                                'sample_analysis::processor'},
        }
        optional = {'sample_analysis'}
        examples = set()
        for library, owners in groups.items():
            prefix = f'#include <{library}>\n'
            imported = {i['label']: i['documentation']['value'] for i in self.complete_at(prefix + '|')
                        if i['kind'] in (7, 22)}
            # Policy templates are suggested without <data>, but strict compilation still needs the import.
            self.assertEqual(set(imported) - set(builtins), set() if library == 'data' else owners)
            for owner in owners:
                key = owner.replace('::', '.')
                optional.add(key)
                schema = schemas[key]
                self.assertEqual(schema['x-snex-include'], library)
                self.assertEqual(schema.get('x-snex-name', key), owner)
                help_text = imported[owner]
                self.assertIn(schema['description'].split('\n')[0], help_text)
                self.assertIn(prefix.strip(), help_text)
                for param in schema.get('x-snex-template-parameters', []):
                    self.assertTrue(param['description'], owner)
                    self.assertIn(param['description'], help_text)
                if 'x-snex-example' in schema:
                    examples.add(schema['x-snex-example'])
                for path, operation in paths.items():
                    if not path.startswith('/' + owner + '/'):
                        continue
                    method = operation['post']
                    self.assertTrue(method['description'], path)
                    if 'requestBody' in method:
                        args = method['requestBody']['content']['application/json']['schema']['properties']
                        for arg in args.values():
                            self.assertTrue(arg['description'], path)

        constants = schemas['sample_analysis']['x-snex-constants']
        live = self.complete_at('#include <sample_analysis>\nsample_analysis::|')
        self.assertEqual({i['label'] for i in live if i['kind'] == 21}, set(constants))
        self.assertEqual(self.complete_at('sample_analysis::|'), [])
        for owner, names in [('container.chain', ['ParameterClass', 'ProcessorTypes']),
                             ('sample_analysis.processor', ['Analysers'])]:
            params = schemas[owner]['x-snex-template-parameters']
            self.assertEqual([p['name'] for p in params], names)
            self.assertEqual([p['name'] for p in params if p.get('variadic')], names[-1:])
        for wrapper, names in {
            'data': ['ObjectClass', 'DataHandler'], 'midi': ['ObjectClass'],
            'fix': ['NumChannels', 'ObjectClass'], 'fix_block': ['BlockSize', 'ObjectClass'],
            'frame': ['NumChannels', 'ObjectClass'], 'mod': ['ParameterClass', 'ObjectClass'],
            'node': ['ObjectClass'],
        }.items():
            params = schemas['wrap.' + wrapper]['x-snex-template-parameters']
            self.assertEqual([p['name'] for p in params], names, wrapper)
        for method, name in [('get', 'Index'), ('getParameter', 'Index'), ('setParameter', 'P')]:
            param, = paths['/container::chain/' + method]['post']['x-snex-template-parameters']
            self.assertEqual((param['name'], param['type']), (name, 'int'))
        advance = paths['/AnalysisWriter/flushElements']['post']['requestBody']
        self.assertEqual(advance['content']['application/json']['schema']['properties']['count']['default'], 1)

        # Match concrete editor members to the exported declarations, including overloaded controls.
        fixtures = [
            ('#include <data>', 'data::external::table<0>', 'setExternalData'),
            ('#include <data>', 'data::embedded::table<span<float, 2>>', 'setExternalData'),
            ('#include <parameter>\n#include <math>', 'parameter::plain<math::add<1>, 0>', 'call'),
            ('#include <container>\n#include <math>\n#include <parameter>',
             'container::chain<parameter::empty, math::add<1>>', 'reset'),
            ('#include <wrap>\nstruct Meter {};', 'wrap::fix<2, Meter>', 'reset'),
        ]
        for fft in ('fft', 'fft_analyser', 'fft_synthesiser', 'fft_player'):
            fixtures.append(('#include <wrap>\nstruct Meter {};', f'wrap::{fft}<Meter>', 'reset'))
        for prefix, receiver, member in fixtures:
            owner = receiver.split('<')[0]
            source = f'{prefix}\nvoid test({receiver}& obj) {{ obj.|{member}(); }}'
            live = [i['documentation']['value'] for i in self.complete_at(source) if i['kind'] == 2]
            for path, operation in paths.items():
                if not path.startswith('/' + owner + '/'):
                    continue
                op = operation['post']
                if 'x-snex-availability' in op and 'setExternalData' in path:
                    continue  # Meter has no source callback.
                self.assertTrue(any(op['description'].split('\n')[0] in text for text in live), path)

        # Compare each concrete branch, not the union of segmented and non-segmented members.
        for owner in ('AnalysisReader', 'AnalysisWriter'):
            for segmented in (0, 1):
                source = f'#include <sample_analysis>\nvoid test({owner}<float, 0, {segmented}>& obj)'
                items = self.complete_at(source + ' { obj.|getData(); }')
                methods = [i['documentation']['value'] for i in items if i['kind'] == 2]
                expected = [v['post'] for k, v in paths.items() if k.startswith('/' + owner + '/')
                            and (segmented or 'x-snex-availability' not in v['post'])]
                self.assertEqual(len(methods), len(expected), owner)
                for op in expected:
                    self.assertTrue(any(op['description'].split('\n')[0] in text for text in methods), op['summary'])

        uri = 'untitled:optional-api'
        self.server.send(open_document(uri, 1, 'data::external::table<0> slot;') + save(uri))
        self.assertIn('#include <data>', self.diagnostics(uri, 1)[0]['message'])
        for version, source in enumerate(sorted(examples), 2):
            self.server.send(change(uri, version, source) + save(uri))
            self.assertEqual(self.diagnostics(uri, version), [], source)
        return optional

    def test_openapi_matches_completion(self):
        # Export before starting a server. Neither a source document nor a compiler session is required.
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "snex api.json"
            command = [self.executable, "--export-api", path]
            subprocess.run(command, check=True, timeout=TIMEOUT)
            original = path.read_bytes()
            subprocess.run(command, check=True, timeout=TIMEOUT)
            self.assertEqual(original, path.read_bytes())
            doc = json.loads(original)

        self.assertEqual(doc["openapi"], "3.0.3")
        schemas = doc["components"]["schemas"]
        poly = schemas["PolyData"]
        self.assertEqual([p["name"] for p in poly["x-snex-template-parameters"]], ["ElementType", "NumVoices"])
        self.assertIn("PolyData<float, NV>", poly["x-snex-example"])
        paths = doc["paths"]
        self.assertNotIn("/PolyData/begin", paths)
        self.assertEqual(paths["/PolyData/get"]["post"]["summary"], "ElementType& get()")
        changed = paths["/ModValue/getChangedValue"]["post"]
        args = changed["requestBody"]["content"]["application/json"]["schema"]
        self.assertEqual(args["required"], ["value"])
        self.assertEqual(args["properties"]["value"]["x-snex-type"], "double&")
        self.assertEqual(args["properties"]["value"]["format"], "double")
        self.assertIn("200", changed["responses"])
        self.assertIn("204", paths["/ModValue/setModValueIfChanged"]["post"]["responses"])

        self.start_documents({"textDocument": {"completion": {"completionItem": {"documentationFormat": ["markdown"]}}}})
        classes = {i["label"]: i["documentation"]["value"] for i in self.complete_at("|") if i["kind"] in (7, 22)}
        expected = {"PrepareSpecs", "HiseEvent", "DataReadLock", "sfloat", "sdouble", "ModValue", "PolyData",
                    "ProcessData", "ProcessDataDyn", "FrameProcessor", "OscProcessData", "span", "dyn", "heap",
                    "ExternalData", "MonoSample", "StereoSample", "FFTInfo", "Math", "ranges", "Globals",
                    "ExternalFunction", "ExternalFunctionMap", "ChannelPtr", "ranges.Identity",
                    "runtime_target.connection", "runtime_target.fixed"}
        index_types = {'wrapped', 'clamped', 'unsafe', 'looped', 'normalised', 'unscaled', 'lerp', 'hermite'}
        self.assertNotIn('container.split', schemas)
        self.assertNotIn('core.midi', schemas)
        self.assertNotIn('wrap.event', schemas)
        self.assertNotIn('wrap.init', schemas)
        self.assertIn('wrap.mod', schemas)
        self.assertFalse(any(path.startswith('/wrap::init/') for path in paths))
        optional = self.check_optional_catalogue(schemas, paths, classes)
        self.assertEqual(set(schemas), expected | {'index.' + name for name in index_types} | {'fx.reverb'} | optional)
        reverb = schemas['fx.reverb']
        self.assertEqual(reverb['x-snex-include'], 'fx')
        self.assertEqual(reverb['x-snex-name'], 'fx::reverb')
        imported = self.complete_at('#include <fx>\nfx::|')
        item, = [i for i in imported if i['label'] == 'reverb']
        self.assertEqual(item['documentation']['value'], reverb['description'])
        self.assertNotIn('reverb', [i['label'] for i in self.complete_at('fx::|')])
        members = self.complete_at('#include <fx>\nfx::reverb r;\nvoid test(){ r.| }')
        methods = [i['documentation']['value'].replace('fx::reverb::', '') for i in members if i['kind'] == 2]
        operations = [v['post'] for k, v in paths.items() if k.startswith('/fx::reverb/')]
        self.assertEqual(len(methods), len(operations))
        self.assertEqual(sum(op['summary'].startswith('void process(') for op in operations), 2)
        for op in operations:
            actual, = [text for text in methods if '`' + op['x-snex-signature'] + '`' in text]
            self.assertIn(op['description'], actual)
        self.assertIn('template <int P> void setParameter(double value)', [op['x-snex-signature'] for op in operations])
        self.assertIn('absorption', paths['/fx::reverb/setDamping']['post']['description'])
        self.assertIn('comb and allpass delay buffers', paths['/fx::reverb/reset']['post']['description'])
        self.assertNotIn('Stereo width', paths['/fx::reverb/setWidth']['post']['description'])
        self.assertEqual(set(schemas["PrepareSpecs"]["properties"]), {"blockSize", "numChannels", "sampleRate"})
        self.assertIn("frame *= gain.advance();", schemas["sfloat"]["x-snex-example"])
        self.assertIn("audio thread", schemas["DataReadLock"]["x-admonitions"][0]["description"])
        lock_example = schemas["DataReadLock"]["x-snex-example"]
        self.assertIn("void setExternalData(const ExternalData& source, int index)", lock_example)
        self.assertIn("void process(ProcessDataDyn& data)", lock_example)
        self.assertIn("DataReadLock sl(ed, 0);", lock_example)
        self.assertLess(lock_example.index("sl.isLocked()"), lock_example.index("ed.referBlockTo("))
        self.assertEqual([k for k in paths if k.startswith("/DataReadLock/")], ["/DataReadLock/isLocked"])
        self.assertNotIn("isXYZAudioData", schemas["ExternalData"]["properties"])
        for sample, channels in (("MonoSample", 1), ("StereoSample", 2)):
            fields = schemas[sample]["properties"]
            self.assertNotIn("analysisData", fields)
            self.assertEqual(fields["data"]["x-snex-type"], f"span<block, {channels}>")
            lookup = paths[f"/ExternalData/get{sample}"]["post"]
            request = lookup["requestBody"]["content"]["application/json"]["schema"]
            self.assertEqual(request["properties"]["sample"]["x-snex-type"], sample + "&")
        heap = schemas["heap"]
        notes = heap["x-admonitions"]
        self.assertEqual([n["type"] for n in notes], ["warning", "warning", "warning", "warning", "hint"])
        self.assertNotIn("title", notes[-1])
        self.assertIn("Never call `setSize()` or `makeCopyOf()` on the audio thread.", notes[0]["description"])
        element_help = "\n".join(n["description"] for n in notes) + notes[1]["badExample"]
        for rule in ("All member defaults must be zero", "float gain = 1.0f;", "No constructors, destructors",
                     "heap<DataReadLock>", "heap<span<heap<float>, 3>>", "span<heap<float>, 2>",
                     "Copies share the samples", "Rebind callback views"):
            self.assertIn(rule, element_help)
            self.assertIn(rule, classes["heap"])
        setup, process = heap["x-snex-example"].split("void process(")
        self.assertIn("scratch.setSize(specs.blockSize)", setup)
        self.assertIn("scratch.copyFrom(samples)", process)
        self.assertNotRegex(process, r"\.(setSize|makeCopyOf)\(")
        restricted = {k for k, v in paths.items() if k.startswith("/heap/") and
                      any(n.get("title") == "Not realtime-safe" for n in v["post"].get("x-admonitions", []))}
        self.assertEqual(restricted, {"/heap/setSize", "/heap/makeCopyOf"})
        for path in restricted:
            warning = paths[path]["post"]["x-admonitions"][0]["description"]
            for term in ("audio thread", "`reset()`", "`process()`", "helpers"):
                self.assertIn(term, warning)
        refer = paths["/dyn/referTo"]["post"]["requestBody"]["content"]["application/json"]["schema"]
        self.assertEqual(refer["required"], ["other", "size"])
        self.assertEqual(refer["properties"]["offset"]["default"], 0)
        def check_admonitions(entry, markdown):
            previous = -1
            for note in entry.get("x-admonitions", []):
                title = note["type"].capitalize() + (": " + note["title"] if "title" in note else "")
                quote = f"> **{title}**: {note['description']}"
                self.assertNotIn(note["description"], entry["description"])
                self.assertIn(quote, markdown)
                self.assertGreater(markdown.index(quote), previous)
                previous = markdown.index(quote)
                for key, label in (("example", "Example"), ("badExample", "Avoid")):
                    if key in note:
                        code = note[key].replace("\n", "\n> ")
                        self.assertIn(f"> **{label}:**\n> ```cpp\n> {code}\n> ```", markdown)

        # Global symbols are not fields on a synthetic instance. Context-dependent sizes stay symbolic.
        globals_schema = schemas['Globals']
        aliases = globals_schema['x-snex-aliases']
        self.assertEqual(set(aliases), {'float4', 'block', 'FrameData', 'ChannelData', 'HiseEventBuffer'})
        for name, alias in aliases.items():
            self.assertIn(f"using {name} = {alias['x-snex-type']}", classes[name])
            self.assertIn(alias['description'], classes[name])
        self.assertIn('NumChannels', aliases['FrameData']['x-snex-type'])
        self.assertIn('NumChannels', aliases['ChannelData']['x-snex-type'])
        # The data policy templates are suggested without their required optional <data> include.
        builtin_types = {name.replace('::', '.') for name in classes if not name.startswith('data::')}
        # The reverb type is document-local to #include <fx>, checked above.
        self.assertEqual(builtin_types - set(aliases), set(schemas) - optional - {'Math', 'ranges', 'Globals', 'fx.reverb'})
        for owner, prefix, names in [('Math', 'Math.', {'PI', 'E', 'SQRT2', 'FORTYTWO'}),
                                     ('Globals', '', {'NumChannels'})]:
            constants = schemas[owner]['x-snex-constants']
            self.assertEqual(set(constants), names)
            self.assertNotIn('properties', schemas[owner])
            items = {i['label']: i for i in self.complete_at(prefix + '|') if i['kind'] == 21}
            for name, constant in constants.items():
                item = items[name]
                self.assertEqual(item['textEdit']['newText'], name)
                text = item['documentation']['value']
                self.assertIn(constant['description'], text)
                self.assertIn(f"const {constant['x-snex-type']} {prefix}{name}", text)
                if owner == 'Math':
                    self.assertAlmostEqual(float(text.split(' = ')[1].split('`')[0]), constant['value'])
                else:
                    self.assertNotIn('value', constant)
                    self.assertNotIn(' = ', text)

        # Qualified providers expose overloads, not instantiable classes. Match by complete signature.
        for owner, prefix, count in (("Math", "Math.", 121), ("ranges", "ranges::", 6)):
            items = [i for i in self.complete_at(prefix + "|") if i["kind"] in (2, 3)]
            live = [i["documentation"]["value"] for i in items]
            signatures = {text.split('`')[1].replace(prefix, ''): text for text in live}
            exported = [v['post'] for k, v in paths.items() if k.startswith(f'/{owner}/')]
            self.assertEqual(len(live), count)
            self.assertEqual(len(exported), count)
            self.assertCountEqual(signatures, [op['x-snex-signature'] for op in exported])
            for op in exported:
                actual = signatures[op['x-snex-signature']]
                self.assertIn(op['description'], actual)
                if not any('backend' in n for n in op.get('x-admonitions', [])):
                    check_admonitions(op, actual)
                for example in op.get('x-codeSamples', []):
                    self.assertIn(example['source'], actual)

        vector_ops = {k.split('/')[-1]: v['post'] for k, v in paths.items() if k.startswith('/Math/')
                      and any('backend' in n for n in v['post'].get('x-admonitions', []))}
        self.assertEqual(len(vector_ops), 19)
        math = {i['label']: i['documentation']['value'] for i in self.complete_at('Math.v|')}
        for name, op in vector_ops.items():
            actual = math[name]
            backends = ['xsimd']
            if name != 'vwrapphase':
                backends.extend(['ipp', 'accelerate'])
            if name in ('vaddmul', 'vaddmuls', 'vmax', 'vthresh'):
                backends.append('juce')
            notes = op['x-admonitions']
            self.assertEqual([n['backend'] for n in notes], backends, name)
            for note in notes:
                self.assertEqual((note['type'], note['title']), ('hint', 'SIMD'))
            shown = [n for n in notes if n['description'] in actual]
            self.assertLessEqual(len(shown), 1, name)
            self.assertEqual(actual.count('> **Info: SIMD**:'), len(shown), name)
        self.assertNotIn('**Info: SIMD**', math['vdiv'])

        indices = {i['label']: i['documentation']['value'] for i in self.complete_at('index::|')}
        self.assertEqual(set(indices), index_types)
        for name, markdown in indices.items():
            schema = schemas['index.' + name]
            owner = 'index::' + name
            self.assertEqual(schema['x-snex-name'], owner)
            self.assertIn(schema['description'].split('\n', 1)[0], markdown)
            check_admonitions(schema, markdown)
            if 'x-snex-example' in schema:
                self.assertIn(schema['x-snex-example'], markdown)
            for parameter in schema['x-snex-template-parameters']:
                self.assertIn(parameter['description'], markdown)
            floating = name in ('normalised', 'unscaled')
            interpolated = name in ('lerp', 'hermite')
            if floating:
                cases = [('float,index::wrapped<0>', 'float', False), ('double,index::looped<8>', 'double', True)]
            elif interpolated:
                cases = [('index::normalised<float,index::looped<0>>', 'float', False),
                         ('index::unscaled<double,index::clamped<8>>', 'double', False)]
            else:
                self.assertEqual(schema['x-snex-template-parameters'][1]['default'], 0)
                self.assertIn('(default: `0`)', markdown)
                cases = [(args, 'int', name == 'looped') for args in ('0', '8, 1')]
            exported = {k.split('/')[-1]: v['post'] for k, v in paths.items() if k.startswith('/' + owner + '/')}
            for args, scalar, loop_fields in cases:
                receiver = f'{owner}<{args}>'
                items = self.complete_at(f'void f({receiver}& obj) {{ obj.|')
                fields = {i['label']: i['documentation']['value'] for i in items if i['kind'] == 5}
                self.assertEqual(set(fields), {'start', 'length'} if loop_fields else set(), receiver)
                for field, text in fields.items():
                    prop = schema['properties'][field]
                    self.assertIn(prop['description'], text)
                    self.assertIn('int ' + field, text)
                    self.assertEqual('x-snex-availability' in prop, floating)
                    self.assertEqual(field in schema.get('required', []), not floating)
                    self.assertNotIn('default', prop)
                methods = {i['label']: i['documentation']['value'] for i in items if i['kind'] == 2}
                self.assertEqual(set(methods), set(exported), receiver)
                for method, op in exported.items():
                    signature = op['x-snex-signature'].replace('FloatType', scalar)
                    signature = signature.replace('auto', 'any' if method == 'getFrom' else scalar)
                    self.assertIn('`' + signature + '`', methods[method].replace(owner + '::', ''), receiver)
                    self.assertIn(op['description'], methods[method])
                    check_admonitions(op, methods[method])

        for key, schema in schemas.items():
            if key in optional or key in ('Math', 'ranges', 'Globals', 'fx.reverb') or key.startswith('index.'):
                continue
            owner = schema.get('x-snex-name', key)
            check_admonitions(schema, classes[owner])
            self.assertIn(schema["description"].split("\n", 1)[0], classes[owner])
            if "x-snex-example" in schema:
                self.assertIn(schema["x-snex-example"], classes[owner])
            receiver = {"PolyData": "PolyData<float, 2>", "ProcessData": "ProcessData<2>",
                        "FrameProcessor": "FrameProcessor<2>", "span": "span<float, 8>",
                        "dyn": "dyn<float>", "heap": "heap<float>"}.get(owner, owner)
            items = self.complete_at(f"void test({receiver}& obj) {{ obj.|")
            methods = {i["label"]: i["documentation"]["value"] for i in items if i["kind"] == 2}
            fields = {i["label"]: i["documentation"]["value"] for i in items if i["kind"] == 5}
            self.assertEqual(set(fields), set(schema.get("properties", {})))
            for name, text in fields.items():
                prop = schema["properties"][name]
                concrete = prop['x-snex-type'].replace('NumChannels', '2')
                if owner == "StereoSample" and name == "data":
                    concrete = "ChannelData"  # Alias of span<block, 2> in the stereo editor context.
                self.assertIn(f"`{concrete} {name}`", text)
                self.assertIn(prop["description"], text)
            exported = {k.split("/")[-1]: v["post"] for k, v in paths.items() if k.startswith(f"/{owner}/")}
            if owner == 'ExternalFunction':
                signatures = [i['documentation']['value'] for i in items if i['kind'] == 2]
                self.assertEqual(len(signatures), 5)
                self.assertEqual(len(exported), 5)
                for op in exported.values():
                    actual, = [text for text in signatures if '`' + op['x-snex-signature'] + '`'
                               in text.replace('ExternalFunction::', '')]
                    self.assertIn(op['description'], actual)
                    check_admonitions(op, actual)
                continue
            self.assertEqual(set(methods), set(exported))
            for name, op in exported.items():
                check_admonitions(op, methods[name])
                actual = methods[name].replace(owner + "::", "")
                signature = op["x-snex-signature"].replace("ElementType", "float").replace("<NumChannels>", "<2>")
                signature = signature.replace(", NumChannels>", ", 2>")
                if owner == "dyn" and name == "referTo":
                    signature = signature.replace("DataType", "float").replace(" = 0", "")
                    self.assertIn("(default: `0`)", actual)
                if owner in ("MonoSample", "StereoSample") and name == "setLoopRange":
                    signature = signature.replace("auto&", "any&")
                self.assertIn(f"`{signature}`", actual)
                self.assertIn(op["description"].split("\n\n**Template parameters**")[0], actual)
                for parameter in op.get("x-snex-template-parameters", []):
                    self.assertIn(parameter["description"], actual)
                for example in op.get("x-codeSamples", []):
                    self.assertIn(example["source"], actual)
        self.stop_documents()

    def test_builtin_constants_and_aliases(self):
        self.start_documents({'textDocument': {'completion': {'completionItem': {'snippetSupport': True}}}})
        for query, label, kind in [('Math.P|', 'PI', 21), ('NumChan|', 'NumChannels', 21),
                                   ('blo|', 'block', 7), ('ranges::Id|', 'Identity', 22)]:
            item, = [i for i in self.complete_at(query) if i['label'] == label]
            self.assertEqual(item['kind'], kind)
            self.assertEqual(item['textEdit']['newText'], label)
        identity, = [i for i in self.complete_at('ranges::Identity::to|') if i['label'] == 'to0To1']
        self.assertTrue(identity['textEdit']['newText'].startswith('to0To1('))
        uri = 'untitled:builtin-constants'
        source = '''float4 group;
ChannelData channels;
FrameData frames;
HiseEventBuffer events;
block samples;
int layout() { return NumChannels; }
double test(double v) {
    return ranges::Identity::to0To1(v) + Math.PI + Math.SQRT2 + Math.E + Math.FORTYTWO;
}'''
        self.server.send(open_document(uri, 1, source) + save(uri))
        self.assertEqual(self.diagnostics(uri, 1), [])
        self.stop_documents()

    def test_index_bounds_diagnostics(self):
        self.start_documents()
        for version, (source, error) in enumerate((
                ('index::clamped<-1> idx;', 'Illegal size value'),
                ('int f() { index::wrapped<0> i; return (int)i; }', "Can't cast an index with dynamic bounds"),
                ('void f() { index::wrapped<0> i; i++; }', "can't post increment index with dynamic bounds"),
                ('void f() { index::wrapped<0> i; ++i; }', None)), 1):
            uri = 'untitled:index-bounds-' + str(version)
            self.server.send(open_document(uri, 1, source) + save(uri))
            issues = self.diagnostics(uri, 1)
            if error is None:
                self.assertEqual(issues, [])
            else:
                self.assertEqual(len(issues), 1)
                self.assertIn(error, issues[0]['message'])
        self.stop_documents()

    def test_range_function_diagnostics(self):
        self.start_documents()
        for direction in ('to0To1', 'from0To1'):
            for suffix in ('', 'Skew', 'Step'):
                name = direction + suffix
                uri = 'untitled:' + name
                args = '0.0, 100.0, ' + ('2.0, ' if suffix else '') + 'value'
                source = f'double convert(double value) {{ return ranges::{name}({args}); }}'
                self.server.send(open_document(uri, 1, source) + save(uri))
                self.assertEqual(self.diagnostics(uri, 1), [], name)
        self.stop_documents()

    def test_heap_element_restrictions(self):
        self.start_documents()
        uri = "untitled:heap-elements"
        cases = (("heap<dyn<float>> a; heap<block> b; heap<dyn<int>> c;", None),
                 ("heap<span<dyn<float>, 2>> a; heap<span<block, 2>> b;", None),
                 ("struct ChannelData { dyn<float> samples; float peak = 0.0f; float rms = 0.0f; }; "
                  "heap<ChannelData> a; void bind(block& b) { a[0].samples.referTo(b, b.size()); }", None),
                 ("struct Cell { block samples; float gain = 1.0f; }; heap<Cell> a;", "zero default"),
                 ("struct Cell { heap<float> samples; }; heap<Cell> a;", "dynamic containers"),
                 ("heap<heap<float>> a;", "dynamic containers"),
                 ("heap<span<heap<float>, 3>> a;", "dynamic containers"),
                 ("span<heap<float>, 2> a;", None),
                 ("heap<DataReadLock> a;", "Unsupported heap element"),
                 ("struct Cell { float gain = 1.0f; }; heap<Cell> a;", "zero default"),
                 ("struct Cell { float gain = 0.0f; }; heap<Cell> a;", None))
        for version, (source, error) in enumerate(cases, 1):
            self.server.send(open_document(uri, version, source) + save(uri))
            diagnostics = self.diagnostics(uri, version)
            if error is None:
                self.assertEqual(diagnostics, [], source)
            else:
                self.assertTrue(any(error in d["message"] for d in diagnostics), source)
        self.stop_documents()

    def test_processing_views(self):
        settings = {"snippetSupport": True, "documentationFormat": ["markdown"]}
        self.start_documents({"textDocument": {"completion": {"completionItem": settings}}})
        for receiver in ("ProcessDataDyn", "ProcessData<4>"):
            source = f"void process({receiver}& data) {{ data.|"
            items = self.complete_at(source)
            casts = [i for i in items if i["label"] == "as"]
            self.assertEqual(len(casts), 1)
            self.assertEqual(casts[0]["textEdit"]["newText"], "as<${1:T}>()$0")
            self.assertIn("template <typename T> T& as()", casts[0]["documentation"]["value"])
            frames = [i for i in items if i["label"] == "toFrameData"]
            if receiver == "ProcessDataDyn":
                self.assertFalse(frames)
            else:
                self.assertIn("FrameProcessor<4>", frames[0]["documentation"]["value"])
        self.stop_documents()

    def test_polydata_visibility(self):
        self.start_documents()
        prefix = "PolyData<float, 2> values; void test() { "
        labels = [i["label"] for i in self.complete_at(prefix + "values.|")]
        self.assertCountEqual(labels, ["prepare", "size", "get", "getVoiceIndexForData"])
        uri = "untitled:polydata-visibility"
        for version, (name, statement) in enumerate((
                ("voiceIndex", "values.voiceIndex;"), ("lastVoiceIndex", "int n = values.lastVoiceIndex;"),
                ("unused", "values.unused = 0;"), ("data", "values.data[0] = 1.0f;"),
                ("begin", "float v = values.begin();"), (None, "for (auto& v : values) v = 1.0f;")), 1):
            self.server.send(open_document(uri, version, prefix + statement + " }") + save(uri))
            errors = self.diagnostics(uri, version)
            if name is None:
                self.assertEqual(errors, [])
            else:
                self.assertEqual(len(errors), 1, statement)
                self.assertRegex(errors[0]["message"], rf"private .* PolyData::{name} is not accessible")
        self.stop_documents()

    def test_polydata_template_documentation(self):
        settings = {"documentationFormat": ["markdown"]}
        self.start_documents({"textDocument": {"completion": {"completionItem": settings}}})
        token = next(i for i in self.complete_at("PolyDat|") if i["label"] == "PolyData")
        summary = token["documentation"]["value"]
        self.assertIn("- `ElementType`: The type stored independently for each voice.", summary)
        self.assertIn("- `NumVoices`: Forward the node's `NV` template parameter.", summary)
        self.assertIn("```cpp\ntemplate <int NV> struct myClass\n{\n\tPolyData<float, NV> gainValues;\n};\n```", summary)
        source = "PolyData<float, 16> values; PolyData<double, 8> preciseValues; void test() { "
        for receiver, element in (("values", "float"), ("preciseValues", "double")):
            docs = {i["label"]: i["documentation"]["value"] for i in self.complete_at(source + receiver + ".get|")}
            self.assertIn(f"`{element}& PolyData::get()`", docs["get"])
            self.assertIn("Accesses the current voice.\n- `returns`: Reference to its stored data.", docs["get"])
            self.assertIn(f"(const {element}& data)", docs["getVoiceIndexForData"])
            self.assertIn("- `data`: Reference to a stored voice element.", docs["getVoiceIndexForData"])
        self.stop_documents()

    def test_modvalue_documentation(self):
        settings = {"snippetSupport": True, "documentationFormat": ["markdown"]}
        self.start_documents({"textDocument": {"completion": {"completionItem": settings}}})
        token = next(i for i in self.complete_at("ModVal|") if i["label"] == "ModValue")
        self.assertIn("modulation value", token["documentation"]["value"])
        methods = {i["label"]: i for i in self.complete_at("void f() { ModValue mod; mod.|") if i["kind"] == 2}
        for name, result, arg in (("getChangedValue", "int", "double& value"), ("getModValue", "double", ""),
                                  ("setModValue", "void", "double newValue"),
                                  ("setModValueIfChanged", "void", "double newValue")):
            item = methods[name]
            doc = item["documentation"]["value"]
            self.assertIn(f"`{result} ModValue::{name}({arg})`", doc)
            self.assertEqual("`returns`: " in doc, result != "void")
            self.assertNotIn("$returnType", doc)
            if name == "getChangedValue":
                self.assertIn("```cpp\nModValue mod;\n\nint handleModulation(double& value)", doc)
                self.assertIn("```cpp\nModValue mod;\n\nint handleModulation(double& value)\n"
                              "{\n\treturn mod.getChangedValue(value);\n}\n```", doc)
            else:
                self.assertNotIn("```", doc)
            if arg:
                self.assertIn(f"`{arg.split()[-1]}`: ", doc)
                self.assertIn("${1:" + arg + "}", item["textEdit"]["newText"])
        self.stop_documents()

    def test_completion_snapshot_and_failed_validation(self):
        self.start_documents()
        uri = "untitled:latest"
        old = "void f() { int oldValue = 2; old"
        text = "int value = 2; void f() { float value = 1.0f; return missing; val"
        self.server.send(open_document(uri, 1, old) + change(uri, 2, text) + completion(uri, 0, len(text)))
        first = self.reply(10)
        values = [i for i in first if i["label"] == "value"]
        self.assertEqual(len(values), 1)
        self.assertIn("float value", values[0]["documentation"])
        self.server.send(save(uri))
        issue, = self.diagnostics(uri, 2)
        self.assertIn("missing", issue["message"])
        self.server.send(completion(uri, 0, len(text)))
        self.assertEqual(self.reply(10), first)
        self.server.send(change(uri, 3, old) + completion(uri, 0, len(old)))
        self.assertIn("oldValue", [i["label"] for i in self.reply(10)])
        self.server.send(close_document(uri) + completion(uri, 0, 0))
        self.diagnostics(uri, 3)
        self.assertIsNone(self.reply(10))
        self.stop_documents()

    def test_completion_invalid_positions(self):
        self.start_documents()
        uri = "untitled:position"
        self.server.send(open_document(uri, 1, "//\U0001f600\r\n"))
        for line, column in ((0, 3), (0, 5), (1, -1), (2, 0), (0, True)):
            self.server.send(completion(uri, line, column))
            self.reply(10, -32602)
        self.server.send(completion(uri, 1, 0))
        self.assertIn("float", [i["label"] for i in self.reply(10)])
        self.stop_documents()

    def test_shutdown_discards_pending_analysis(self):
        self.start_documents()
        self.server.send(open_document("untitled:pending", 1, "#error suppressed"))
        self.stop_documents()

    def test_errors_and_recovery(self):
        self.start_server()
        self.server.send(frame(b"{") + frame(b"[]") + frame(b'{"jsonrpc":"2.0","method":"\xff"}')
                         + message("unknown", id=5) + message("initialize", id=6, params=2)
                         + initialize() + initialize(2) + message("unknown", id=True)
                         + frame(b'{"jsonrpc":"2.0","id":88,"result":null}') + shutdown())
        self.reply(None, -32700)
        self.reply(None, -32600)
        self.reply(None, -32700)
        self.reply(5, -32002)
        self.reply(6, -32602)
        self.reply(1)
        self.reply(2, -32600)
        self.reply(None, -32600)
        self.assertIsNone(self.reply(0))
        self.finish()

    def test_queued_cancellation(self):
        self.start_server(read_immediately=False)
        # Fill stdout with the initialize response. The trailing notification is larger than
        # the stdin pipe, so the server must read the cancellation before the writer finishes.
        large_id = "x" * (256 * 1024)
        data = (initialize(large_id) + message("unknown", id=12)
                + message("$/cancelRequest", params={"id": 12})
                + message("padding", params={"text": large_id}) + shutdown())
        writer = threading.Thread(target=self.server.send, args=(data,), daemon=True)
        writer.start()
        writer.join(TIMEOUT)
        self.assertFalse(writer.is_alive(), "Server stopped reading while a reply was blocked")
        self.server.reader.start()
        self.reply(large_id)
        self.reply(12, -32800)
        self.reply(0)
        self.finish()

    def test_cancel_race_and_reuse(self):
        self.start_server()
        cancel = message("$/cancelRequest", params={"id": "7"})
        self.server.send(initialize() + message("unknown", id="7") + cancel + message("unknown", id=7))
        self.reply(1)
        response = self.server.receive()
        self.assertEqual(response["id"], "7")
        # An immediate response can win the race with cancellation.
        self.assertIn(response["error"]["code"], (-32601, -32800))
        self.reply(7, -32601)
        self.server.send(cancel + message("unknown", id="7") + shutdown())
        self.reply("7", -32601)
        self.reply(0)
        self.finish()

    def test_exit_without_shutdown(self):
        self.start_server()
        self.server.send(message("exit"))
        self.finish(1)

    def test_eof(self):
        self.start_server()
        self.server.process.stdin.close()
        self.finish(1)

    def test_exclusive_mode(self):
        for args in (("--lsp", "--dap"), ("process", "--lsp")):
            p = subprocess.run([self.executable, *args], input=b"", capture_output=True, timeout=TIMEOUT)
            self.assertEqual(p.returncode, 1)
            self.assertEqual(p.stdout, b"")
            self.assertIn(b"--lsp must be used alone", p.stderr)

    def test_invalid_framing(self):
        for data in (b"Other: x\r\n\r\n", b"Content-Length: -1\r\n\r\n", b"Content-Length: 2x\r\n\r\n",
                     b"Content-Length: 2\r\nContent-Length: 2\r\n\r\n{}", b"Content-Length: 16777217\r\n\r\n",
                     b"Content-Length: 4\r\n\r\n{}", b"Content-Length: 2\n\n{}", b"X" * 8192):
            with self.subTest(data=data[:60]):
                p = subprocess.run([self.executable, "--lsp"], input=data, capture_output=True, timeout=TIMEOUT)
                self.assertEqual(p.returncode, 1)
                self.assertEqual(p.stdout, b"")
                self.assertIn(b"protocol frame", p.stderr)


if __name__ == "__main__":
    unittest.main()
