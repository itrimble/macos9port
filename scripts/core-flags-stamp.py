#!/usr/bin/env python3
"""Invalidate shared core objects when their compiler configuration changes."""
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import time


def main(path):
    compiler = shlex.split(os.environ['OS999_CORE_CC'])
    if not compiler:
        raise ValueError('empty compiler')
    executable = shutil.which(compiler[0])
    if not executable:
        raise ValueError('compiler not found')
    version = subprocess.check_output(compiler + ['--version'], text=True)
    names = ('PATH', 'CPATH', 'C_INCLUDE_PATH', 'SDKROOT', 'DEVELOPER_DIR',
             'MACOSX_DEPLOYMENT_TARGET', 'OS999_CORE_CC', 'OS999_CORE_CFLAGS')
    data = json.dumps({'compiler': os.path.realpath(executable), 'version': version,
                       'environment': {key: os.environ.get(key) for key in names}},
                      sort_keys=True, indent=2) + '\n'
    path = Path(path)
    if not path.exists() or path.read_text() != data:
        # Apple's make 3.81 compares timestamps at one-second resolution.
        # Wait for a later second so a changed stamp is newer than every old
        # object even when flags change immediately after a build.
        latest = max((obj.stat().st_mtime_ns // 1_000_000_000
                      for obj in path.parent.rglob('*.o')), default=0)
        if latest > int(time.time()) + 5:
            raise ValueError('core objects have future timestamps')
        while int(time.time()) <= latest:
            time.sleep(0.05)
        temporary = path.with_suffix('.tmp')
        temporary.write_text(data)
        temporary.replace(path)


if __name__ == '__main__':
    main(sys.argv[1])
