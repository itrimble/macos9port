"""Shared core objects must not survive a change of compile options."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class CoreFlagTests(unittest.TestCase):
    def test_immediate_flag_changes_rebuild_and_stable_flags_reuse(self):
        with tempfile.TemporaryDirectory(prefix='os999-core-flags-') as directory:
            root = Path(directory)
            (root / 'build/core').mkdir(parents=True)
            script = shlex.quote(str(ROOT / 'scripts/core-flags-stamp.py'))
            (root / 'Makefile').write_text(
                'export OS999_CORE_CC := cc\n'
                'export OS999_CORE_CFLAGS := $(VALUE)\n'
                '.PHONY: FORCE\n'
                'build/core/.flags: FORCE\n'
                f'\t@python3 {script} $@\n'
                'build/core/item.o: build/core/.flags\n'
                "\t@printf '%s' '$(VALUE)' > $@\n")
            env = dict(os.environ, BUILDFLEET_LOCAL='1')
            obj = root / 'build/core/item.o'
            for value in ('A', 'B', 'A'):
                subprocess.run(['make', '-s', 'build/core/item.o', 'VALUE=' + value],
                               cwd=root, env=env, check=True)
                self.assertEqual(obj.read_text(), value)
            before = obj.stat().st_mtime_ns
            subprocess.run(['make', '-s', 'build/core/item.o', 'VALUE=A'], cwd=root, env=env, check=True)
            self.assertEqual(obj.stat().st_mtime_ns, before)


if __name__ == '__main__':
    unittest.main()
