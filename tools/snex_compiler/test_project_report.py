"""Read-only project inspection and selection with the Debug CLI."""
import json
import os
import unittest

import test_project_nodes as fixtures


class ProjectReport(unittest.TestCase):
    cli = fixtures.ProjectNodes.cli
    setUp = fixtures.ProjectNodes.setUp
    create = fixtures.ProjectNodes.create
    expect_peak = fixtures.ProjectNodes.expect_peak
    publish = fixtures.ProjectNodes.publish

    def report(self, *args):
        return json.loads(self.cli('project', '--agent', *args))

    def test_context(self):
        (self.root / 'project_info.xml').write_text('<Project><Name value="Demo"/><Version value="2.1"/></Project>')
        report = self.report()
        self.assertEqual(report['project']['name'], 'Demo')
        self.assertEqual(report['project']['version'], '2.1')
        self.assertEqual(report['nodes'], [])
        self.assertIn('Demo', self.cli('project'))
        error = self.cli('project', '--cwd:' + str(self.networks), fail=True)
        self.assertIn('--cwd:', error)
        self.assertIn(str(self.root), error)
        self.cli('project', 'list', fail=True)

    def test_source_libraries(self):
        libraries = self.root / 'DspNetworks/Libraries'
        (libraries / 'analog').mkdir(parents=True)
        (libraries / 'analog/analog.snexlib').write_text('opaque entry')
        (libraries / 'analog/private.snexlib').write_text('private sibling')
        (libraries / 'broken.1.snexlib').touch()
        self.assertNotIn('sourceLibraries', self.report()['project'])
        report = self.report('--verbose')
        self.assertEqual(report['nodes'], [])
        self.assertEqual(report['project']['sourceLibraries'], ['analog'])
        self.assertIn('broken.1.snexlib', report['project']['sourceLibraryIssues'][0])
        other = self.root / 'other'
        other.mkdir()
        (other / 'project_info.xml').touch()
        switched = self.report('--verbose', '--cwd:' + str(other))
        self.assertEqual(switched['project']['sourceLibraries'], [])
        self.assertIn('Source libraries: analog', self.cli('project', '--verbose'))

    def test_filters_and_edges(self):
        self.publish(self.parent)
        full = self.report('--verbose')
        self.assertEqual(len(full['nodes']), 2)
        self.assertIn('cache', full['project'])
        for pattern in ['Child', 'Ch*', 'Networks/Ch*', 'Networks/Child.snob']:
            with self.subTest(pattern=pattern):
                nodes = self.report('--filter:' + pattern, '--dependencies', '--public-interface')['nodes']
                self.assertEqual(len(nodes), 1)
                self.assertEqual(nodes[0]['dependents'], ['Parent'])
                self.assertIn('functions', nodes[0]['publicInterface'])
                self.assertNotIn('compileSettings', nodes[0])
        self.assertEqual(self.report('--filter:ThirdParty/*')['nodes'], [])
        self.assertEqual(self.report('--errors')['nodes'], [])
        self.child.with_suffix('.snob').unlink()
        parent = self.report('--errors', '--dependencies')['nodes'][0]
        self.assertEqual(parent['missingDependencies'], ['Child'])
        self.assertFalse(self.child.with_suffix('.snob').exists())

    def test_no_execution_or_rebuild(self):
        self.publish(self.child, '--poly')
        target = self.child.with_suffix('.snob')
        os.utime(target, (1000, 1000))
        self.child.with_suffix('.js').write_text('var BuildConfig = {Polyphonic:true};\ninvalid javascript!')
        before = target.stat().st_mtime_ns
        node, = self.report('--outdated', '--status', '--compile-settings', '--clear-cache')['nodes']
        self.assertTrue(node['outdated'])
        self.assertTrue(node['polyphonic'])
        self.assertTrue(node['effectiveSettings']['Polyphonic'])
        self.assertEqual(before, target.stat().st_mtime_ns)
        self.assertFalse(self.parent.with_suffix('.snob').exists())
