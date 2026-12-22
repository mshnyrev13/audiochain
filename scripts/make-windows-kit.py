#!/usr/bin/env python3
"""Assemble a complete Windows handoff from reviewed source and release inputs."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent.parent

def digest(path):
    value = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            value.update(chunk)
    return value.hexdigest()

def copy_source(source, destination):
    for path in source.rglob('*'):
        relative = path.relative_to(source)
        if '.git' in relative.parts or path.name == '.DS_Store' or path.is_symlink():
            continue
        if path.is_file():
            out = destination / relative
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, out)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--juce', required=True, type=Path)
    parser.add_argument('--app-zip', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--source-snapshot', action='store_true', help='Source directory is a verified snapshot without Git metadata')
    args = parser.parse_args()
    inputs = json.loads((ROOT / 'Packaging/Windows/release-input.json').read_text())
    if digest(args.app_zip) != inputs['portableSHA256']:
        raise SystemExit('Portable ZIP checksum mismatch')
    if not args.source_snapshot:
        commit = subprocess.check_output(['git', '-C', str(args.source), 'rev-parse', 'HEAD'], text=True).strip()
        if commit != inputs['sourceCommit']:
            raise SystemExit('Application source revision mismatch')
    juce_commit = subprocess.check_output(['git', '-C', str(args.juce), 'rev-parse', 'HEAD'], text=True).strip()
    if juce_commit != inputs['juceCommit']:
        raise SystemExit('JUCE revision mismatch')
    args.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='audiochain-kit-') as temporary:
        package = Path(temporary) / 'AudioChain-Windows-Complete'
        app = package / 'App'
        app.mkdir(parents=True)
        with zipfile.ZipFile(args.app_zip) as archive:
            for info in archive.infolist():
                path = Path(info.filename)
                if path.is_absolute() or '..' in path.parts or info.file_size > 64 * 1024 * 1024:
                    raise SystemExit('Invalid application archive entry')
            archive.extractall(app)
        if (app / 'AudioChain.exe').read_bytes()[:2] != b'MZ':
            raise SystemExit('Windows executable missing')
        copy_source(args.source, package / 'Source/AudioChain')
        copy_source(args.juce, package / 'Dependencies/JUCE')
        (package / 'Dependencies/JUCE-REVISION.txt').write_text('JUCE 9.0.7\n' + juce_commit + '\nhttps://github.com/juce-framework/JUCE\nUnmodified upstream source; AGPLv3 option.\n')
        for path in (ROOT / 'Packaging/Windows').iterdir():
            if path.name == 'release-input.json':
                continue
            if path.is_dir():
                shutil.copytree(path, package / path.name)
            else:
                shutil.copyfile(path, package / path.name)
        manifest = {**inputs, 'exeSHA256': digest(app / 'AudioChain.exe'), 'files': []}
        for path in sorted(package.rglob('*')):
            if path.is_file():
                manifest['files'].append({'path': path.relative_to(package).as_posix(), 'bytes': path.stat().st_size, 'sha256': digest(path)})
        (package / 'MANIFEST.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n')
        name = 'AudioChain-Windows-Complete-' + inputs['version'] + '.zip'
        target = args.out / name
        with zipfile.ZipFile(target, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
            for path in sorted(package.rglob('*')):
                if path.is_file():
                    archive.write(path, 'AudioChain-Windows-Complete/' + path.relative_to(package).as_posix())
        with zipfile.ZipFile(target) as archive:
            if archive.testzip() is not None:
                raise SystemExit('ZIP integrity check failed')
        checksum = digest(target)
        target.with_suffix('.zip.sha256').write_text(checksum + '  ' + name + '\n')
        print(json.dumps({'file': str(target), 'bytes': target.stat().st_size, 'sha256': checksum, 'files': len(manifest['files']) + 1}))

if __name__ == '__main__':
    main()
