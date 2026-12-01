#!/usr/bin/env python3
"""Reuse only inputs and artifacts from an identical, passing local gate."""
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import stat
import subprocess
import sys


def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        while block := stream.read(8 * 1024 * 1024):
            h.update(block)
    return h.hexdigest()


def inventory(root, include_modes=False, confined=False):
    root = Path(root).resolve(strict=True)
    files, links = {}, {}
    for path in sorted(root.rglob('*')):
        relative = str(path.relative_to(root))
        if path.is_symlink():
            if confined and not path.resolve(strict=True).is_relative_to(root):
                raise ValueError('cache input symlink leaves its root: ' + relative)
            links[relative] = os.readlink(path)
        elif path.is_file():
            files[relative] = digest(path)
    result = {'files': files, 'links': links}
    if include_modes:
        result['modes'] = {name: stat.S_IMODE((root / name).stat().st_mode) for name in files}
    return result


def tool(command):
    path = shutil.which(command[0])
    if not path:
        raise ValueError('required build tool unavailable: ' + command[0])
    return {'path': os.path.realpath(path), 'sha256': digest(path),
            'version': subprocess.check_output(command, text=True, stderr=subprocess.STDOUT)}


def key(kind, repo, env):
    repo = Path(repo)
    env_names = ('PATH', 'CC', 'CXX', 'AR', 'AS', 'LD', 'RANLIB', 'STRIP', 'CFLAGS',
                 'CXXFLAGS', 'CPPFLAGS', 'LDFLAGS', 'CPATH', 'C_INCLUDE_PATH',
                 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH', 'SDKROOT', 'DEVELOPER_DIR',
                 'MACOSX_DEPLOYMENT_TARGET', 'CMAKE_PREFIX_PATH', 'PKG_CONFIG_PATH',
                 'PKG_CONFIG_LIBDIR', 'PKG_CONFIG_SYSROOT_DIR', 'SOURCE_DATE_EPOCH',
                 'ZERO_AR_DATE', 'LANG', 'LC_ALL', 'PYTHONPATH', 'OS999_CODESIGN_IDENTITY')
    environment = {name: env.get(name) for name in env_names}
    environment.update({name: value for name, value in env.items() if name.startswith('CMAKE_')})
    common = {'format': 1, 'kind': kind, 'platform': platform.platform(),
              'machine': platform.machine(), 'python': sys.version,
              'environment': environment,
              'cc': tool(shlex.split(env.get('CC') or 'cc') + ['--version']),
              'cxx': tool(shlex.split(env.get('CXX') or 'c++') + ['--version']),
              'cmake': tool(['cmake', '--version']), 'ninja': tool(['ninja', '--version']),
              'sdk': tool(['xcrun', '--show-sdk-path']),
              'sdk_version': tool(['xcrun', '--show-sdk-version']),
              'xcode': tool(['xcodebuild', '-version']),
              'gate_cache': digest(repo / 'scripts/gate-cache.py'),
              'package_inputs': digest(repo / 'scripts/package-inputs.sh')}
    sdk = Path(common['sdk']['version'].strip())
    common['sdk_settings'] = {name: digest(sdk / name) for name in ('SDKSettings.json', 'SDKSettings.plist')
                              if (sdk / name).is_file()}
    if not common['sdk_settings']:
        raise ValueError('SDK identity is unavailable')
    # SDKSettings identity is enough; hashing every SDK header made the SDL
    # stage walk the whole toolchain before it could reuse a valid cache.
    if kind == 'sdl':
        common['prepare'] = digest(repo / 'scripts/prepare-sdl2.sh')
        pins = json.loads((Path(env['OS999_RECEIPT_DIR']) / 'pins.json').read_text())
        archive = Path(env['OS999_DEPS_STORE']) / 'archives' / ('SDL2-' + pins['sdl2']['version'] + '.tar.gz')
        common['archive_sha256'] = digest(archive)
        if common['archive_sha256'] != pins['sdl2']['archive_sha256']:
            raise ValueError('SDL archive does not match candidate pin')
    elif kind == 'browser':
        cef = Path(env['OS999_CEF_ROOT']).resolve(strict=True)
        common['cef_root'] = str(cef)
        common['cef'] = inventory(cef, include_modes=True, confined=True)
        common['browser'] = inventory(repo / 'browser', include_modes=True, confined=True)
    else:
        raise ValueError('unknown cache kind')
    return hashlib.sha256(json.dumps(common, sort_keys=True).encode()).hexdigest()


def candidates(current):
    current = Path(current).resolve()
    for run in sorted(current.parent.iterdir(), reverse=True):
        if run.is_symlink() or not run.is_dir() or run.resolve() == current:
            continue
        try:
            receipt = json.loads((run / 'receipt.json').read_text())
            if receipt.get('result') == 'pass':
                yield run, receipt
        except (OSError, ValueError, TypeError):
            continue


def valid_sdl(run, receipt, expected):
    record = json.loads((run / 'sdl2-provenance.json').read_text())
    if record != receipt['inputs']['sdl2'] or record.get('cache_key') != expected:
        return None
    prefix = Path(record['prefix']).resolve(strict=True)
    if not (prefix.parent / 'SDL2-2.32.10/LICENSE.txt').is_file():
        return None
    if inventory(prefix, include_modes=True) != {'files': record['files'], 'links': record['links'],
                                                  'modes': record['cache_modes']}:
        return None
    return record


def valid_browser(run, receipt, repo, expected):
    provenance = run / 'browser-provenance.json'
    if digest(provenance) != receipt['inputs']['browser_manifest_sha256']:
        return None
    record = json.loads(provenance.read_text())
    if record.get('cache', {}).get('key') != expected:
        return None
    current_sources = {str(p.relative_to(repo)): digest(p) for p in (Path(repo) / 'browser').rglob('*') if p.is_file()}
    if current_sources != record['sources']:
        return None
    build = run / 'source/build/browser'
    bundle = build / 'Release/OS999Browser.app'
    if inventory(bundle, include_modes=True) != {'files': record['bundle_files'], 'links': record['bundle_links'],
                                                  'modes': record['cache']['modes']}:
        return None
    info = record['cache']['tests']
    for name in ('version_policy_test', 'launch_policy_test'):
        if digest(build / name) != info[name]['sha256'] or stat.S_IMODE((build / name).stat().st_mode) != info[name]['mode']:
            return None
    return build


def restore(kind, repo, current, expected):
    for run, receipt in candidates(current):
        try:
            if kind == 'sdl':
                record = valid_sdl(run, receipt, expected)
                if not record:
                    continue
            else:
                build = valid_browser(run, receipt, repo, expected)
                if not build:
                    continue
        except (OSError, ValueError, KeyError, TypeError):
            continue
        # A failed copy must stop the gate, not leave partial output for a fallback.
        if kind == 'sdl':
            record.pop('client_links', None)
            record['reused_from'] = run.name
            (Path(current) / 'sdl2-provenance.json').write_text(json.dumps(record, indent=2) + '\n')
        else:
            destination = Path(repo) / 'build/browser'
            destination.mkdir(parents=True, exist_ok=True)
            (destination / 'Release').mkdir(exist_ok=True)
            shutil.copytree(build / 'Release/OS999Browser.app',
                            destination / 'Release/OS999Browser.app', symlinks=True)
            for name in ('version_policy_test', 'launch_policy_test'):
                shutil.copy2(build / name, destination / name)
        print(kind + ' cache hit from ' + run.name)
        return True
    print(kind + ' cache miss; building from source')
    return False


def record(kind, repo, current, expected, env):
    if key(kind, repo, env) != expected:
        raise ValueError('cache inputs changed during build')
    current = Path(current)
    if kind == 'browser':
        build = Path(repo) / 'build/browser'
        values = {name: {'sha256': digest(build / name), 'mode': stat.S_IMODE((build / name).stat().st_mode)}
                  for name in ('version_policy_test', 'launch_policy_test')}
        path = current / 'browser-provenance.json'
        value = json.loads(path.read_text())
        value['cache'] = {'key': expected, 'tests': values,
                          'modes': inventory(build / 'Release/OS999Browser.app', include_modes=True)['modes']}
    else:
        path = current / 'sdl2-provenance.json'
        value = json.loads(path.read_text())
        value['cache_key'] = expected
        value['cache_modes'] = inventory(value['prefix'], include_modes=True)['modes']
    path.write_text(json.dumps(value, indent=2) + '\n')


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ('key', 'restore', 'record'):
        raise ValueError('usage: gate-cache.py key|restore|record sdl|browser')
    command, kind = sys.argv[1:]
    repo = Path.cwd()
    current = Path(os.environ['OS999_RECEIPT_DIR'])
    if command == 'key':
        print(key(kind, repo, os.environ))
    elif command == 'restore':
        expected = (current / ('pending-cache-key-' + kind)).read_text().strip()
        return 0 if restore(kind, repo, current, expected) else 1
    else:
        expected = (current / ('pending-cache-key-' + kind)).read_text().strip()
        record(kind, repo, current, expected, os.environ)
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        print('gate cache: ' + str(error), file=sys.stderr)
        sys.exit(2)
