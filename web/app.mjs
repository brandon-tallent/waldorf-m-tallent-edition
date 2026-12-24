// The page: choose Waldorf's download, get the new update file, and send it to an M that can take it over USB.
import {dfuImage, patchDownload} from './patcher.mjs';
import {install} from './update.mjs';

const MAX_PICK_BYTES = 8000000;
const element = id => document.querySelector(`#${id}`);
const [firmware, status, download, next] = ['firmware', 'status', 'download', 'next'].map(element);
const [usb, unsupported, connect, ports, output, input, send, progress, midiStatus] =
  ['usb', 'usb-unsupported', 'connect', 'ports', 'midi-output', 'midi-input', 'send', 'progress', 'midi-status'].map(element);
const patch = JSON.parse(element('firmware-data').textContent);
let file = null, url, access = null, installing = false;

function show(place, text, error = false) {
  place.textContent = text;
  place.dataset.error = String(error);
}
const reason = error => error instanceof Error ? error.message : 'Something went wrong. Try again.';

function enable() {
  send.disabled = installing || !file || !output.value || !input.value;
  for (const control of [firmware, output, input]) control.disabled = installing;
}

firmware.addEventListener('change', async () => {
  const picked = firmware.files[0];
  if (!picked) return;
  firmware.disabled = true;
  download.hidden = next.hidden = true;
  file = null;
  if (url) URL.revokeObjectURL(url);
  show(status, 'Preparing…');
  try {
    if (!globalThis.crypto?.subtle || !globalThis.DecompressionStream) {
      throw new Error('Use a current browser, or open the hosted page over HTTPS.');
    }
    if (picked.size > MAX_PICK_BYTES) throw new Error('Choose M_FW_1_11.zip from Waldorf.');
    file = await patchDownload(new Uint8Array(await picked.arrayBuffer()), patch);
    url = URL.createObjectURL(new Blob([file], {type: 'application/octet-stream'}));
    download.href = url;
    download.hidden = next.hidden = false;
    download.click();
    show(status, 'Your firmware file is ready.');
  } catch (error) {
    show(status, reason(error), true);
  } finally {
    firmware.value = '';
    enable();
  }
});

// A port of update.mjs on a pair of Web MIDI ports.
async function openPort() {
  const to = access.outputs.get(output.value), from = access.inputs.get(input.value);
  if (!to || !from) throw new Error('The MIDI port is gone. Choose it again.');
  await Promise.all([to.open(), from.open()]);
  const queue = [];
  let wake = () => {};
  const received = event => {
    if (event.data[0] !== 0xf0) return;
    queue.push(event.data);
    wake();
  };
  from.addEventListener('midimessage', received);
  return {
    send: bytes => to.send(bytes),
    now: () => performance.now(),
    async receive(ms) {
      if (!queue.length) {
        await new Promise(resolve => {
          const timer = setTimeout(resolve, Math.max(ms, 0));
          wake = () => {
            clearTimeout(timer);
            resolve();
          };
        });
        wake = () => {};
      }
      return queue.shift() ?? null;
    },
    close: () => from.removeEventListener('midimessage', received),
  };
}

function list(select, available) {
  const chosen = select.value, options = [...available.values()].filter(port => port.state === 'connected');
  select.replaceChildren(new Option('Choose…', ''), ...options.map(port => new Option(port.name, port.id)));
  if (options.some(port => port.id === chosen)) select.value = chosen;
  else if (options.length === 1) select.value = options[0].id;
}

connect.addEventListener('click', async () => {
  try {
    access = await navigator.requestMIDIAccess({sysex: true});
  } catch {
    return show(midiStatus, 'The browser did not allow MIDI with System Exclusive messages for this page.', true);
  }
  const refresh = () => {
    if (installing) return;
    list(output, access.outputs);
    list(input, access.inputs);
    enable();
  };
  access.addEventListener('statechange', refresh);
  connect.hidden = true;
  ports.hidden = false;
  show(midiStatus, '');
  refresh();
});

// The input with the name of the chosen output.
output.addEventListener('change', () => {
  const name = output.selectedOptions[0]?.text;
  const same = [...input.options].find(option => option.value && option.text === name);
  if (same && !input.value) input.value = same.value;
  enable();
});
input.addEventListener('change', enable);

send.addEventListener('click', async () => {
  installing = true;
  enable();
  progress.value = 0;
  progress.hidden = false;
  let port;
  try {
    port = await openPort();
    await install(port, dfuImage(file), text => show(midiStatus, text), done => { progress.value = done; });
    show(midiStatus, 'Done. The M runs the new firmware.');
  } catch (error) {
    show(midiStatus, reason(error), true);
  } finally {
    port?.close();
    progress.hidden = true;
    installing = false;
    enable();
  }
});

addEventListener('beforeunload', event => {
  if (installing) event.preventDefault();
});
if (!navigator.requestMIDIAccess) {
  usb.hidden = true;
  unsupported.hidden = false;
}
