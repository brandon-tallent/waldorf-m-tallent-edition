#!/usr/bin/env python3
"""Packs the patch and the installer page.

package_release.py M_FW_1_11.zip

The released patch names the hash of the image it must give, so this needs Waldorf's download once. Nothing of it goes
into the package.
"""
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import patcher

PATCH = ROOT / 'build/waldorf-m.wmpatch'
PAGE_NAME = 'waldorf-m-tallent-edition-patcher.html'
MODULES = ('patcher.mjs', 'update.mjs', 'app.mjs')
SCRIPT_MARKER = '<!-- PATCHER_SCRIPT -->'
VERSION_MARKER = '{{VERSION}}'


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    patch = json.loads(PATCH.read_text())
    patch['version'] = version = (ROOT / 'VERSION').read_text().strip()
    image = patcher.apply_patch(patch, patcher.read_download(Path(sys.argv[1]).read_bytes()))
    patch['result'] = {'image_sha256': hashlib.sha256(image).hexdigest()}
    dist = ROOT / 'dist'
    dist.mkdir(exist_ok=True)
    (dist / PATCH.name).write_text(json.dumps(patch, indent=1) + '\n')

    web = ROOT / 'web'
    # One script for the page: the modules in the order they use each other, without their imports and exports.
    script = '\n'.join(re.sub(r'^import .*\n|^export ', '', (web / name).read_text(), flags=re.M) for name in MODULES)
    payload = json.dumps(patch, separators=(',', ':')).replace('<', '\\u003c')
    script = (f'<script id="firmware-data" type="application/json">{payload}</script>\n'
              f'<script type="module">\n{script}\n</script>')
    template = (web / 'patcher.template.html').read_text()
    if template.count(SCRIPT_MARKER) != 1 or VERSION_MARKER not in template:
        sys.exit('the page template needs one script marker and the version')
    html = template.replace(VERSION_MARKER, version).replace(SCRIPT_MARKER, script)
    (ROOT / 'patcher.html').write_text(html)
    (dist / PAGE_NAME).write_text(html)
    files = {name: hashlib.sha256((dist / name).read_bytes()).hexdigest() for name in (PATCH.name, PAGE_NAME)}
    (dist / 'manifest.json').write_text(json.dumps(
        {'format': 1, 'firmware': patch['firmware']['version'], 'version': version, 'result': patch['result'], 'files': files},
        indent=2) + '\n')
    print(f'Packed version {version} in {dist}. It holds none of Waldorf\'s firmware.')


if __name__ == '__main__':
    main()
