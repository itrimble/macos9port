#!/usr/bin/env python3
"""Stamp a numbered build before its app bundle is signed."""
import os
from pathlib import Path
import plistlib
import re
import sys


def stamp(path, number):
    if not number:
        return
    if not re.fullmatch(r'[1-9][0-9]{0,17}', number, flags=re.ASCII):
        raise ValueError('OS999_BUILD_NUMBER must be a positive decimal integer')
    path = Path(path)
    with path.open('rb') as stream:
        info = plistlib.load(stream)
    info['CFBundleVersion'] = number
    with path.open('wb') as stream:
        plistlib.dump(info, stream, sort_keys=False)


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('usage: bundle-version.py Info.plist')
    stamp(sys.argv[1], os.environ.get('OS999_BUILD_NUMBER', ''))
