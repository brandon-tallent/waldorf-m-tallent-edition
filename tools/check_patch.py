#!/usr/bin/env python3
"""Applies the patch to Waldorf's download with patcher.py and, when node is installed, with web/patcher.mjs, and
checks that both give the same file.

check_patch.py M_FW_1_11.zip
"""
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import patcher

PATCH = ROOT / 'build/waldorf-m.wmpatch'
NODE_CHECK = '''
import {readFileSync, writeFileSync} from 'node:fs';
import {patchDownload} from '%s';
const [patch, download, out] = process.argv.slice(2);
writeFileSync(out, await patchDownload(new Uint8Array(readFileSync(download)), JSON.parse(readFileSync(patch, 'utf8'))));
'''


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    image = patcher.apply_patch(json.loads(PATCH.read_text()), patcher.read_download(Path(sys.argv[1]).read_bytes()))
    file = patcher.dfu_file(image)
    print(f'patcher.py: {len(image):,} bytes, SHA-256 {hashlib.sha256(image).hexdigest()[:16]}')
    node = shutil.which('node')
    if not node:
        print('node is not installed: the browser patcher was not checked')
        return
    with tempfile.TemporaryDirectory() as scratch:
        script, out = Path(scratch) / 'check.mjs', Path(scratch) / patcher.HOST_FILE
        script.write_text(NODE_CHECK % (ROOT / 'web/patcher.mjs').as_uri())
        subprocess.run([node, script, PATCH, sys.argv[1], out], check=True)
        if out.read_bytes() != file:
            sys.exit('web/patcher.mjs gives another file')
    print('web/patcher.mjs: the same file')


if __name__ == '__main__':
    main()
