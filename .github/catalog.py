"""Release checks and generation of the one file submitted to the Catalog."""

import os
import re
import subprocess
import sys
from pathlib import Path

APP = Path('firmware')
ORIGIN = 'https://github.com/mtoolstec/fz-laser-rangefinder.git'


def git(*args):
    return subprocess.check_output(['git', *args], text=True).strip()


def fam_version(text):
    match = re.search(r'''(?m)^\s*fap_version\s*=\s*['"](\d+\.\d+)['"]''', text)
    if not match:
        raise SystemExit('Expected fap_version="major.minor" in application.fam')
    return match[1]


def notes(version):
    if version != fam_version((APP / 'application.fam').read_text()):
        raise SystemExit('Release version must match firmware/application.fam')
    changelog = (APP / 'CHANGELOG.md').read_text()
    section = re.search(rf'(?ms)^v{re.escape(version)}:\n(.*?)(?=^v\d+\.\d+:|\Z)', changelog)
    if not section or not section[1].strip():
        raise SystemExit(f'Missing v{version}: notes in firmware/CHANGELOG.md')
    return section[1].strip()


def prepare(path, version):
    import yaml
    from PIL import Image

    changes = notes(version)
    sha = git('rev-parse', 'HEAD')
    if path.exists():
        previous = yaml.safe_load(path.read_text())['sourcecode']['location']
        old_sha = previous['commit_sha']
        if previous['origin'].removesuffix('.git') != ORIGIN[:-4] or not re.fullmatch('[a-f0-9]{40}', old_sha):
            raise SystemExit('Unexpected upstream source. Review the existing app ID.')
        old = fam_version(git('show', f'{old_sha}:firmware/application.fam'))
        if tuple(map(int, version.split('.'))) <= tuple(map(int, old.split('.'))):
            raise SystemExit(f'Catalog already has {old}. Increase fap_version.')

    images = sorted((APP / 'screenshots').glob('[0-9][0-9].png'))
    if not images:
        raise SystemExit('Add a landscape qFlipper capture at firmware/screenshots/01.png')
    for image in images:
        with Image.open(image) as im:
            if im.format != 'PNG' or im.width % 128 or im.height * 2 != im.width:
                raise SystemExit(f'Expected an original landscape qFlipper PNG: {image}')
            im.verify()

    manifest = {
        'sourcecode': {'type': 'git', 'location': {
            'origin': ORIGIN, 'commit_sha': sha, 'subdir': 'firmware',
        }},
        'description': '@README.md',
        'changelog': '@CHANGELOG.md',
        'screenshots': [p.relative_to(APP).as_posix() for p in images],
    }
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(yaml.safe_dump(manifest, sort_keys=False))
    body = Path('.github/catalog-pr.md').read_text()
    (Path(os.environ['RUNNER_TEMP']) / 'catalog-pr.md').write_text(
        body.format(version=version, sha=sha, changes=changes))


if __name__ == '__main__':
    if sys.argv[1:] == ['version']:
        subject = git('log', '-1', '--format=%s')
        if subject.startswith('release:'):
            match = re.fullmatch(r'release: (\d+\.\d+)', subject)
            if not match:
                raise SystemExit('Expected release: major.minor')
            notes(match[1])
            print(f'version={match[1]}')
    elif len(sys.argv) == 4 and sys.argv[1] == 'prepare':
        prepare(Path(sys.argv[2]), sys.argv[3])
    else:
        raise SystemExit('Use version or prepare MANIFEST VERSION')
