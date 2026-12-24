// The browser's patcher.py: makes the new update file from the owner's copy of Waldorf's, on their computer.
const FORMAT = 'wmpatch 1';
export const HOST_FILE = 'M_Host_Firmware.dfu';
const IMAGE_BASE = 0x08008000;
const IMAGE_LIMIT = 0x0803fffc;           // the boot loader takes an image that ends at or below this address
const MAX_FILE_BYTES = 1000000;

// DfuSe file: a prefix, one target with one element, a suffix with Waldorf's USB IDs.
const DFU_VENDOR = 0x12e6, DFU_PRODUCT = 0x0025, DFU_SPEC = 0x011a;
const DFU_VERSION = 0x0111;               // shown by the boot loader, which has room for Waldorf's number only
const DFU_PREFIX_BYTES = 11, DFU_TARGET_BYTES = 274, DFU_ELEMENT_BYTES = 8, DFU_SUFFIX_BYTES = 16, DFU_NAME_BYTES = 255;
const DFU_NAME = 'firmware';

// Zip records (PKWARE APPNOTE): signatures and the sizes of their fixed parts.
const ZIP_LOCAL = 0x04034b50, ZIP_CENTRAL = 0x02014b50, ZIP_END = 0x06054b50;
const ZIP_LOCAL_BYTES = 30, ZIP_CENTRAL_BYTES = 46, ZIP_END_BYTES = 22;
const ZIP_STORED = 0, ZIP_DEFLATED = 8;

export function require(condition, message) {
  if (!condition) throw new Error(message);
}
const viewOf = bytes => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
const textBytes = text => new TextEncoder().encode(text);

export async function sha256(bytes) {
  const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  return Array.from(hash, byte => byte.toString(16).padStart(2, '0')).join('');
}
const CRC_TABLE = Uint32Array.from({length: 256}, (_, n) => {
  for (let bit = 0; bit < 8; bit++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1;
  return n >>> 0;
});
export function crc32(bytes) {
  let crc = 0xffffffff;
  for (const byte of bytes) crc = CRC_TABLE[(crc ^ byte) & 0xff] ^ (crc >>> 8);
  return ~crc >>> 0;
}
// The CRC of a DfuSe file: CRC-32 without the final inversion.
const dfuCrc = bytes => ~crc32(bytes) >>> 0;
const fromBase64 = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));

async function inflate(packed) {
  const stream = new Blob([packed]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}

// The host file in Waldorf's zip.
async function unzipHost(zip) {
  const damaged = 'This zip file is damaged. Download it again.', view = viewOf(zip);
  let end = zip.length - ZIP_END_BYTES;
  while (end >= 0 && view.getUint32(end, true) !== ZIP_END) end--;
  require(end >= 0, damaged);
  let at = view.getUint32(end + 16, true), found = null;
  for (let n = view.getUint16(end + 10, true); n > 0; n--) {
    require(at + ZIP_CENTRAL_BYTES <= zip.length && view.getUint32(at, true) === ZIP_CENTRAL, damaged);
    const nameBytes = view.getUint16(at + 28, true);
    const name = new TextDecoder().decode(zip.subarray(at + ZIP_CENTRAL_BYTES, at + ZIP_CENTRAL_BYTES + nameBytes));
    if (name.split('/').pop() === HOST_FILE && !name.startsWith('__MACOSX')) {
      require(!found, `There is more than one ${HOST_FILE} in this zip file.`);
      found = {method: view.getUint16(at + 10, true), packed: view.getUint32(at + 20, true),
               size: view.getUint32(at + 24, true), local: view.getUint32(at + 42, true)};
    }
    at += ZIP_CENTRAL_BYTES + nameBytes + view.getUint16(at + 30, true) + view.getUint16(at + 32, true);
  }
  require(found, `There is no ${HOST_FILE} in this zip file.`);
  require(found.size <= MAX_FILE_BYTES && found.local + ZIP_LOCAL_BYTES <= zip.length &&
    view.getUint32(found.local, true) === ZIP_LOCAL, damaged);
  const start = found.local + ZIP_LOCAL_BYTES + view.getUint16(found.local + 26, true) + view.getUint16(found.local + 28, true);
  const packed = zip.slice(start, start + found.packed);
  require(found.method === ZIP_STORED || found.method === ZIP_DEFLATED, damaged);
  return found.method === ZIP_STORED ? packed : inflate(packed);
}

// The firmware image in a DfuSe file.
export function dfuImage(file) {
  const start = DFU_PREFIX_BYTES + DFU_TARGET_BYTES, wrong = `This is not a ${HOST_FILE}.`;
  require(file.length >= start + DFU_ELEMENT_BYTES + DFU_SUFFIX_BYTES &&
    new TextDecoder().decode(file.subarray(0, 5)) === 'DfuSe', wrong);
  const view = viewOf(file), size = view.getUint32(start + 4, true);
  require(view.getUint32(start, true) === IMAGE_BASE && start + DFU_ELEMENT_BYTES + size <= file.length, wrong);
  return file.slice(start + DFU_ELEMENT_BYTES, start + DFU_ELEMENT_BYTES + size);
}

function dfuFile(image) {
  const total = DFU_PREFIX_BYTES + DFU_TARGET_BYTES + DFU_ELEMENT_BYTES + image.length + DFU_SUFFIX_BYTES;
  const file = new Uint8Array(total), view = viewOf(file);
  file.set(textBytes('DfuSe'));
  view.setUint8(5, 1);
  view.setUint32(6, total, true);
  view.setUint8(10, 1);
  let at = DFU_PREFIX_BYTES;
  file.set(textBytes('Target'), at);
  view.setUint8(at + 6, 0);
  view.setUint32(at + 7, 1, true);
  file.set(textBytes(DFU_NAME), at + 11);
  view.setUint32(at + 11 + DFU_NAME_BYTES, DFU_ELEMENT_BYTES + image.length, true);
  view.setUint32(at + 15 + DFU_NAME_BYTES, 1, true);
  at += DFU_TARGET_BYTES;
  view.setUint32(at, IMAGE_BASE, true);
  view.setUint32(at + 4, image.length, true);
  file.set(image, at + DFU_ELEMENT_BYTES);
  at += DFU_ELEMENT_BYTES + image.length;
  [DFU_VERSION, DFU_PRODUCT, DFU_VENDOR, DFU_SPEC].forEach((word, k) => view.setUint16(at + 2 * k, word, true));
  file.set(textBytes('UFD'), at + 8);
  view.setUint8(at + 11, DFU_SUFFIX_BYTES);
  view.setUint32(at + 12, dfuCrc(file.subarray(0, at + 12)), true);
  return file;
}

async function applyPatch(patch, stock) {
  require(patch.format === FORMAT, 'This patcher does not know the format of the patch.');
  require(await sha256(stock) === patch.firmware.image_sha256, `This is not Waldorf’s firmware ${patch.firmware.version}.`);
  const size = patch.image_bytes;
  require(size >= stock.length && size <= IMAGE_LIMIT - IMAGE_BASE, 'The patch does not fit the Waldorf M.');
  const image = new Uint8Array(size);
  image.set(stock);
  const put = (address, data) => {
    const at = address - IMAGE_BASE;
    require(at >= 0 && at + data.length <= size, 'The patch writes outside the image.');
    image.set(data, at);
  };
  for (const write of patch.writes) put(write.address, fromBase64(write.data));
  for (const copy of patch.copies) put(copy.to, stock.subarray(copy.from - IMAGE_BASE, copy.from - IMAGE_BASE + copy.bytes));
  if (patch.result) require(await sha256(image) === patch.result.image_sha256, 'The new firmware failed its check.');
  return image;
}

// `download` is M_FW_1_11.zip or the M_Host_Firmware.dfu in it. Returns the new M_Host_Firmware.dfu.
export async function patchDownload(download, patch) {
  const file = download[0] === 0x50 && download[1] === 0x4b ? await unzipHost(download) : download;
  return dfuFile(await applyPatch(patch, dfuImage(file)));
}
