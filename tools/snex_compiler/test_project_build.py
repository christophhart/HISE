"""Missing and stale project artifacts in the Debug compiler."""
import json
import os
import shutil
import unittest

import test_project_nodes as fixtures


class ProjectBuild(unittest.TestCase):
    cli = fixtures.ProjectNodes.cli
    setUp = fixtures.ProjectNodes.setUp
    create = fixtures.ProjectNodes.create
    expect_peak = fixtures.ProjectNodes.expect_peak
    publish = fixtures.ProjectNodes.publish
    check_audio = fixtures.ProjectNodes.check_audio

    def test_clean_build_then_unchanged(self):
        target = self.child.with_suffix('.snob')
        log = self.cli('compile', '--input:' + str(self.parent))
        self.assertIn('Child', log)
        self.assertIn('BuildConfig', log)
        before = target.stat().st_mtime_ns
        self.check_audio(self.parent)
        self.assertEqual(before, target.stat().st_mtime_ns)
        self.child.write_text(self.child.read_text().replace('0.125f', '0.375f'))
        os.utime(target, (1000, 1000))
        self.expect_peak(0.375)
        self.check_audio(self.parent)
        self.assertNotEqual(before, target.stat().st_mtime_ns)

    def test_inheritance_and_cli(self):
        self.script.write_text('var BuildConfig = {Preprocessors:{A:1, B:2}, Polyphonic:true};')
        target = self.child.with_suffix('.snob')
        self.publish(self.parent)
        self.assertFalse((self.networks / 'Child_poly.snob').exists())
        self.assertTrue((self.networks / 'Parent_poly.snob').exists())
        self.assertTrue(target.exists())
        self.child.with_suffix('.js').write_text('var BuildConfig = {Preprocessors:{B:3,C:4}};')
        self.publish(self.parent, '-DC=5')
        info = json.loads(self.cli('validate', '--input:' + str(target), '--agent'))
        for key, value in dict(A=1, B=3, C=5).items():
            self.assertEqual(info['preprocessors'][key], value)

    def test_failure_retains_artifact(self):
        self.publish(self.child)
        target = self.child.with_suffix('.snob')
        original = target.read_bytes()
        os.utime(target, (1000, 1000))
        self.child.write_text('invalid syntax!')
        self.cli('compile', '--input:' + str(self.parent), fail=True)
        self.assertEqual(original, target.read_bytes())
        self.assertFalse(self.parent.with_suffix('.snob').exists())

    def test_third_party_is_immutable(self):
        self.publish(self.child)
        third = self.networks.parent / 'ThirdParty'
        third.mkdir()
        target = third / 'Child.snob'
        shutil.move(self.child.with_suffix('.snob'), target)
        shutil.move(self.child, third / 'Child.snex')
        os.utime(target, (1000, 1000))
        before = target.stat().st_mtime_ns
        self.check_audio(self.parent)
        self.assertEqual(before, target.stat().st_mtime_ns)

    def test_end_to_end(self):
        def inspect():
            return json.loads(self.cli('project', '--verbose', '--agent'))['nodes']

        self.assertEqual(inspect(), [])
        self.publish(self.parent)
        child, parent = inspect()
        self.assertEqual(child['dependents'], ['Parent'])
        self.assertEqual(parent['dependencies'], ['Child'])
        self.assertFalse(child['outdated'])
        target = self.parent.with_suffix('.snob')
        self.check_audio(target)
        published = self.child.with_suffix('.snob')
        original = published.read_bytes()
        good = self.child.read_text()
        self.child.write_text('broken syntax!')
        os.utime(published, (1000, 1000))
        self.assertTrue(inspect()[0]['outdated'])
        self.cli('process', '--input:' + str(target), fail=True)
        self.assertEqual(original, published.read_bytes())
        self.child.write_text(good.replace('0.125f', '0.375f'))
        self.expect_peak(0.375)
        self.check_audio(target)
        self.assertFalse(inspect()[0]['outdated'])
        self.child.unlink()
        self.parent.unlink()
        self.check_audio(target)

    def test_launch_preserves_definition_origin(self):
        self.script.write_text('''var BuildConfig = {Preprocessors:{A:1, B:2}};
var CommandLineConfig = {default:{mode:"compile"}};''')
        self.child.with_suffix('.js').write_text('var BuildConfig = {Preprocessors:{B:3}};')
        self.cli('launch', '--input:' + str(self.parent))
        node, = json.loads(self.cli('project', '--filter:Child', '--verbose', '--agent'))['nodes']
        self.assertEqual(node['compileSettings']['preprocessors'], {'A': 1, 'B': 3})
        self.assertFalse(node['outdated'])
        self.cli('launch', '--input:' + str(self.parent), '-DB=5')
        result = json.loads(self.cli('validate', '--input:{PROJECT_FOLDER}Child.snob', '--agent'))
        self.assertEqual(result['preprocessors']['B'], 5)

    def test_dependency_diagnostic(self):
        self.child.with_suffix('.js').write_text('var BuildConfig = {WrapNode:true};')
        error = self.cli('compile', '--input:' + str(self.parent), fail=True)
        self.assertIn('Parent -> Child', error)
        self.assertIn('Child.js', error)

    def test_diamond(self):
        for name, value in [('Left', 1), ('Right', 2)]:
            member = 'project::Child<NV> child;'
            node = self.create(name, member, 'child.prepare(ps);', 'child.process(pd);')
            node.with_suffix('.js').write_text('var BuildConfig = {Preprocessors:{KEY:%d}};' % value)
        self.parent.write_text(self.parent.read_text().replace('Child<NV> a', 'Left<NV> a')
                               .replace('Child<NV> b', 'Right<NV> b'))
        error = self.cli('compile', '--input:' + str(self.parent), fail=True)
        self.assertIn('BuildConfig', error)
        self.assertIn('Child', error)
        self.child.with_suffix('.js').write_text('var BuildConfig = {Preprocessors:{KEY:3}};')
        self.publish(self.parent)
        self.check_audio(self.parent.with_suffix('.snob'))
        self.child.with_suffix('.js').unlink()
        for name, passes in [('Left', 'O1'), ('Right', 'BinaryOpOptimisation,ConstantFolding,DeadCodeElimination')]:
            (self.networks / (name + '.js')).write_text('var BuildConfig = {Optimizations:"%s"};' % passes)
        self.publish(self.parent)
