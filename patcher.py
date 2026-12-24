#!/usr/bin/env python3
"""Makes the Waldorf M Tallent Edition from your own copy of Waldorf's firmware 1.11.

patcher.py DOWNLOAD PATCH [-o M_Host_Firmware.dfu]

DOWNLOAD is Waldorf's M_FW_1_11.zip or the M_Host_Firmware.dfu in it. web/patcher.mjs does the same in a browser.
"""
import argparse
import base64
import hashlib
import io
import json
import struct
import sys
import zipfile
import zlib
from pathlib import Path

FORMAT = 'wmpatch 1'
HOST_FILE = 'M_Host_Firmware.dfu'
IMAGE_BASE = 0x08008000
# The boot loader takes a file whose image ends at or below this address.
IMAGE_LIMIT = 0x0803FFFC

# DfuSe file: a prefix, one target with one element, a suffix with Waldorf's USB IDs.
DFU_VENDOR = 0x12E6
DFU_PRODUCT = 0x0025
DFU_SPEC = 0x011A
DFU_PREFIX_BYTES = 11
DFU_TARGET_BYTES = 274
DFU_ELEMENT_BYTES = 8
DFU_SUFFIX_BYTES = 16
DFU_NAME_BYTES = 255
DFU_NAME = b'firmware'
# The boot loader shows this when it finds the file. It has room for Waldorf's number only, so it is the 1.11 that the
# patch stands on. The System pages show the whole version.
DFU_VERSION = 0x0111
CRC_FINAL = 0xFFFFFFFF


def dfu_image(data):
    """The image in a DfuSe file with one target of one element at IMAGE_BASE."""
    start = DFU_PREFIX_BYTES + DFU_TARGET_BYTES
    if len(data) < start + DFU_ELEMENT_BYTES + DFU_SUFFIX_BYTES or data[:5] != b'DfuSe':
        raise ValueError(f'This is not a {HOST_FILE}.')
    address, size = struct.unpack_from('<II', data, start)
    image = data[start + DFU_ELEMENT_BYTES:start + DFU_ELEMENT_BYTES + size]
    if address != IMAGE_BASE or len(image) != size:
        raise ValueError(f'This is not a {HOST_FILE}.')
    return image


def dfu_file(image):
    element = struct.pack('<II', IMAGE_BASE, len(image)) + image
    target = b'Target' + struct.pack('<BI', 0, 1) + DFU_NAME.ljust(DFU_NAME_BYTES, b'\0') + struct.pack('<II', len(element), 1)
    total = DFU_PREFIX_BYTES + len(target) + len(element) + DFU_SUFFIX_BYTES
    data = b'DfuSe' + struct.pack('<BIB', 1, total, 1) + target + element
    data += struct.pack('<HHHH', DFU_VERSION, DFU_PRODUCT, DFU_VENDOR, DFU_SPEC) + b'UFD' + bytes([DFU_SUFFIX_BYTES])
    return data + struct.pack('<I', zlib.crc32(data) ^ CRC_FINAL)


def read_download(data):
    """The host image in Waldorf's zip or in the update file."""
    if data[:2] == b'PK':
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            found = [n for n in z.namelist() if n.rsplit('/', 1)[-1] == HOST_FILE and not n.startswith('__MACOSX')]
            if len(found) != 1:
                raise ValueError(f'There is no {HOST_FILE} in this zip file.')
            data = z.read(found[0])
    return dfu_image(data)


def apply_patch(patch, stock, under=None):
    """The patched image. UNDER replaces the stock bytes that the patch neither writes nor copies."""
    if patch.get('format') != FORMAT:
        raise ValueError('This patcher does not know the format of the patch.')
    firmware = patch['firmware']
    if hashlib.sha256(stock).hexdigest() != firmware['image_sha256']:
        raise ValueError(f"This is not Waldorf's firmware {firmware['version']}.")
    size = patch['image_bytes']
    if not len(stock) <= size <= IMAGE_LIMIT - IMAGE_BASE:
        raise ValueError('The patch does not fit the Waldorf M.')
    image = bytearray(under or stock) + bytes(size - len(stock))

    def put(address, data):
        at = address - IMAGE_BASE
        if at < 0 or at + len(data) > size:
            raise ValueError('The patch writes outside the image.')
        image[at:at + len(data)] = data

    for w in patch['writes']:
        put(w['address'], base64.b64decode(w['data']))
    for c in patch['copies']:
        put(c['to'], stock[c['from'] - IMAGE_BASE:c['from'] - IMAGE_BASE + c['bytes']])
    return bytes(image)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('download', type=Path)
    ap.add_argument('patch', type=Path)
    ap.add_argument('-o', '--out', type=Path, default=Path(HOST_FILE))
    args = ap.parse_args()
    try:
        if args.out.exists() and args.out.samefile(args.download):
            raise ValueError("Choose another name for the new file: this one is Waldorf's.")
        image = apply_patch(json.loads(args.patch.read_text()), read_download(args.download.read_bytes()))
    except (OSError, ValueError, zipfile.BadZipFile) as e:
        sys.exit(f'patcher: {e}')
    args.out.write_bytes(dfu_file(image))
    print(f'{args.out}: {len(image)} bytes, {IMAGE_LIMIT - IMAGE_BASE - len(image)} free')


if __name__ == '__main__':
    main()
