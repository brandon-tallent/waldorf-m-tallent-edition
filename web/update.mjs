// Installs a firmware image over USB MIDI. PROTOCOL.md has the messages. A port has send(bytes), receive(ms), which
// resolves to the next System Exclusive message or null, and now() in ms.
import {crc32, require} from './patcher.mjs';

const HEAD = [0xf0, 0x7d, 0x4d], EOX = 0xf7;
const BLOCK = 0x01, BEGIN = 0x10, REPLY = 0x11, CRC_QUERY = 0x12, CRC_REPLY = 0x13, INSTALL = 0x14;
const READY = 0, STORED = 1, VERIFIED = 2, OUT_OF_ORDER = 3, INSTALLING = 8;
const ERRORS = {5: 'The M could not write its flash. Nothing was installed.',
  6: 'The firmware arrived damaged. Nothing was installed. Try again.',
  10: 'This M has no room for an update over USB. Install from the SD card.'};
const BLOCK_BYTES = 256, LENGTH_DIGITS = 4, CRC_DIGITS = 5, BLOCK_DIGITS = 2;
const REPLY_MS = 1500, TRIES = 5, RESTART_MS = 40000, POLL_MS = 1000;
const NO_REPLY = 'The M does not answer. Check the ports. The first installation has to be from the SD card.';

const digits = (value, count) => Array.from({length: count}, (_, i) => Math.floor(value / 2 ** (7 * (count - 1 - i))) & 0x7f);
const number = bytes => bytes.reduce((sum, digit) => sum * 128 + digit, 0);
const message = (command, ...body) => Uint8Array.from([...HEAD, command, ...body, EOX]);

// Seven bytes in eight: their high bits, the first in bit 0, then the low seven bits of each.
function pack(bytes) {
  const out = [];
  for (let i = 0; i < bytes.length; i += 7) {
    const group = Array.from(bytes.subarray(i, i + 7));
    out.push(group.reduce((high, byte, j) => high | byte >> 7 << j, 0), ...group.map(byte => byte & 0x7f));
  }
  return out;
}

// The arguments of the next message `command` within `ms`, or null.
async function answer(port, command, ms) {
  for (const end = port.now() + ms; port.now() < end;) {
    const bytes = await port.receive(end - port.now());
    if (bytes && [...HEAD, command].every((byte, i) => bytes[i] === byte)) return Array.from(bytes.slice(4, -1));
  }
  return null;
}

async function ask(port, bytes, tries = TRIES) {
  for (; tries > 0; tries--) {
    port.send(bytes);
    const reply = await answer(port, REPLY, REPLY_MS);
    if (reply) return {block: number(reply.slice(0, BLOCK_DIGITS)), status: reply[BLOCK_DIGITS]};
  }
  return null;
}

// `show` takes a text, `progress` a number from 0 to 1.
export async function install(port, firmware, show, progress) {
  const image = new Uint8Array(Math.ceil(firmware.length / BLOCK_BYTES) * BLOCK_BYTES).fill(0xff);
  image.set(firmware);
  const crc = crc32(image), blocks = image.length / BLOCK_BYTES, length = digits(image.length, LENGTH_DIGITS);
  const refuse = status => { throw new Error(ERRORS[status] ?? `The M refused the update (status ${status}).`); };

  show('Sending. Leave the M on.');
  const ready = await ask(port, message(BEGIN, ...length, ...digits(crc, CRC_DIGITS)), 2);
  require(ready, NO_REPLY);
  if (ready.status !== READY) refuse(ready.status);
  for (let index = 1, verified = false; !verified;) {
    const data = image.subarray((index - 1) * BLOCK_BYTES, index * BLOCK_BYTES);
    const reply = await ask(port, message(BLOCK, ...digits(index, BLOCK_DIGITS), ...pack(data)));
    require(reply, 'The M stopped answering. Nothing was installed. Try again.');
    if (reply.status === OUT_OF_ORDER && reply.block >= 1 && reply.block <= blocks) {
      index = reply.block;
      continue;
    }
    if (reply.status !== STORED && reply.status !== VERIFIED) refuse(reply.status);
    if (reply.block !== index) continue;
    progress(index / blocks);
    verified = reply.status === VERIFIED;
    index++;
  }

  show('Installing. Leave the M on until it has restarted.');
  port.send(message(INSTALL));
  const started = await answer(port, REPLY, REPLY_MS);
  if (started && started[BLOCK_DIGITS] !== INSTALLING) refuse(started[BLOCK_DIGITS]);
  for (const end = port.now() + RESTART_MS; port.now() < end;) {
    try {
      port.send(message(CRC_QUERY, ...length));
    } catch {
      // The USB port is away while the M restarts.
    }
    const running = await answer(port, CRC_REPLY, POLL_MS);
    if (!running) continue;
    require(number(running.slice(LENGTH_DIGITS)) === crc, 'The M runs another firmware than the one sent. Install from the SD card.');
    return;
  }
  throw new Error('The M has not answered since the installation. Switch it off and on, then look at the first line of its System page.');
}
