"""Cache hits must retain passing-receipt provenance and reject changed bytes."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('gate_cache', ROOT / 'scripts/gate-cache.py')
cache = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(cache)


class GateCacheTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='os999-cache-test-')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.old = self.root / 'runs/old'
        self.current = self.root / 'runs/current'
        self.old.mkdir(parents=True)
        self.current.mkdir()
        self.repo = self.root / 'repo'
        (self.repo / 'browser').mkdir(parents=True)
        (self.repo / 'browser/source.c').write_text('source')

    def write_json(self, path, value):
        path.write_text(json.dumps(value))

    def test_sdl_hit_and_tampering_rebuild(self):
        prefix = self.root / 'sdl/install'
        (prefix / 'lib').mkdir(parents=True)
        (prefix / 'lib/libSDL.dylib').write_bytes(b'genuine')
        (prefix.parent / 'SDL2-2.32.10').mkdir()
        (prefix.parent / 'SDL2-2.32.10/LICENSE.txt').write_text('license')
        files = cache.inventory(prefix, include_modes=True)
        modes = files.pop('modes')
        record = dict(files, prefix=str(prefix), cache_key='key', cache_modes=modes, version='2.32.10')
        self.write_json(self.old / 'sdl2-provenance.json', record)
        receipt = {'result': 'pass', 'inputs': {'sdl2': record}}
        self.write_json(self.old / 'receipt.json', receipt)
        self.assertTrue(cache.restore('sdl', self.repo, self.current, 'key'))
        self.assertEqual(json.loads((self.current / 'sdl2-provenance.json').read_text())['reused_from'], 'old')
        self.assertFalse(cache.restore('sdl', self.repo, self.current, 'different'))
        (prefix / 'lib/libSDL.dylib').write_bytes(b'modified')
        self.assertFalse(cache.restore('sdl', self.repo, self.current, 'key'))
        (prefix / 'lib/libSDL.dylib').write_bytes(b'genuine')
        (prefix / 'lib/libSDL.dylib').chmod(0o600)
        self.assertFalse(cache.restore('sdl', self.repo, self.current, 'key'))
        receipt['result'] = 'fail'
        self.write_json(self.old / 'receipt.json', receipt)
        self.assertEqual(list(cache.candidates(self.current)), [])

    def test_browser_hit_validates_bundle_tests_sources_and_receipt(self):
        build = self.old / 'source/build/browser'
        bundle = build / 'Release/OS999Browser.app'
        (bundle / 'Contents/MacOS').mkdir(parents=True)
        binary = bundle / 'Contents/MacOS/OS999Browser'
        binary.write_bytes(b'browser')
        for name in ('version_policy_test', 'launch_policy_test'):
            (build / name).write_bytes(name.encode())
        snapshot = cache.inventory(bundle, include_modes=True)
        record = {'sources': {'browser/source.c': cache.digest(self.repo / 'browser/source.c')},
                  'bundle_files': snapshot['files'], 'bundle_links': snapshot['links'],
                  'cache': {'key': 'key', 'modes': snapshot['modes'],
                            'tests': {name: {'sha256': cache.digest(build / name),
                                             'mode': (build / name).stat().st_mode & 0o7777}
                                      for name in ('version_policy_test', 'launch_policy_test')}}}
        provenance = self.old / 'browser-provenance.json'
        self.write_json(provenance, record)
        receipt = {'result': 'pass', 'inputs': {'browser_manifest_sha256': cache.digest(provenance)}}
        self.write_json(self.old / 'receipt.json', receipt)
        self.assertEqual(cache.valid_browser(self.old, receipt, self.repo, 'key'), build)
        self.assertIsNone(cache.valid_browser(self.old, receipt, self.repo, 'other'))
        (build / 'version_policy_test').write_bytes(b'changed')
        self.assertIsNone(cache.valid_browser(self.old, receipt, self.repo, 'key'))
        (build / 'version_policy_test').write_bytes(b'version_policy_test')
        binary.write_bytes(b'changed')
        self.assertIsNone(cache.valid_browser(self.old, receipt, self.repo, 'key'))
        binary.write_bytes(b'browser')
        binary.chmod(0o600)
        self.assertIsNone(cache.valid_browser(self.old, receipt, self.repo, 'key'))
        binary.chmod(snapshot['modes']['Contents/MacOS/OS999Browser'])
        (self.repo / 'browser/source.c').write_text('changed')
        self.assertIsNone(cache.valid_browser(self.old, receipt, self.repo, 'key'))
        (self.repo / 'browser/source.c').write_text('source')
        self.assertTrue(cache.restore('browser', self.repo, self.current, 'key'))
        self.assertEqual((self.repo / 'build/browser/Release/OS999Browser.app/Contents/MacOS/OS999Browser').read_bytes(), b'browser')
        provenance.write_text('{}')
        self.assertIsNone(cache.valid_browser(self.old, receipt, self.repo, 'key'))

    def test_record_rejects_changed_inputs(self):
        with patch.object(cache, 'key', return_value='changed'):
            with self.assertRaises(ValueError):
                cache.record('browser', self.repo, self.current, 'original', {})

    def test_key_changes_with_sources_dependencies_and_environment(self):
        scripts = self.repo / 'scripts'
        scripts.mkdir()
        for name in ('gate-cache.py', 'package-inputs.sh', 'prepare-sdl2.sh'):
            (scripts / name).write_text(name)
        sdk, cef = self.root / 'sdk', self.root / 'cef'
        sdk.mkdir()
        cef.mkdir()
        (sdk / 'SDKSettings.json').write_text('sdk')
        (cef / 'library').write_text('cef')
        env = {'OS999_CEF_ROOT': str(cef), 'CFLAGS': '-O2'}

        def fake_tool(command):
            return {'path': command[0], 'version': str(sdk) if command[-1] == '--show-sdk-path' else 'v1'}

        with patch.object(cache, 'tool', side_effect=fake_tool):
            original = cache.key('browser', self.repo, env)
            self.assertNotIn('sdk_files', original)
            self.assertEqual(original, cache.key('browser', self.repo, env))
            self.assertNotEqual(original, cache.key('browser', self.repo, dict(env, CFLAGS='-O0')))
            (cef / 'library').write_text('changed')
            self.assertNotEqual(original, cache.key('browser', self.repo, env))
            (cef / 'library').write_text('cef')
            (self.repo / 'browser/source.c').write_text('changed')
            self.assertNotEqual(original, cache.key('browser', self.repo, env))
            (self.repo / 'browser/source.c').write_text('source')
            (cef / 'outside').symlink_to(self.root / 'sdk', target_is_directory=True)
            with self.assertRaises(ValueError):
                cache.key('browser', self.repo, env)


if __name__ == '__main__':
    unittest.main()
