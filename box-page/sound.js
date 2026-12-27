// The box plays 16-bit PCM WAV. Everything else is converted here, the box is too slow for it.
export const CLIP_RATE = 22050;

export function readWavHeader(buffer) {
  const view = new DataView(buffer);
  const tag = (at) => (at + 4 <= view.byteLength ? String.fromCharCode(...new Uint8Array(buffer, at, 4)) : '');
  if (tag(0) !== 'RIFF' || tag(8) !== 'WAVE') return null;
  let format = null;
  for (let at = 12; at + 8 <= view.byteLength;) {
    const size = view.getUint32(at + 4, true);
    if (tag(at) === 'fmt ' && at + 24 <= view.byteLength) {
      format = {
        pcm: view.getUint16(at + 8, true) === 1, channels: view.getUint16(at + 10, true),
        rate: view.getUint32(at + 12, true), bits: view.getUint16(at + 22, true),
      };
    }
    if (tag(at) === 'data') return format && { ...format, dataBytes: Math.min(size, view.byteLength - at - 8) };
    at += 8 + size + (size % 2);
  }
  return null;
}

export function fitsTheBox(header) {
  return Boolean(header) && header.pcm && header.channels === 1 && header.rate === CLIP_RATE && header.bits === 16 && header.dataBytes > 0;
}

export function writeWav(samples) {
  const buffer = new ArrayBuffer(44 + samples.length * 2);
  const view = new DataView(buffer);
  const tag = (at, text) => [...text].forEach((letter, i) => view.setUint8(at + i, letter.charCodeAt(0)));
  tag(0, 'RIFF');
  view.setUint32(4, buffer.byteLength - 8, true);
  tag(8, 'WAVEfmt ');
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true);
  view.setUint16(22, 1, true);
  view.setUint32(24, CLIP_RATE, true);
  view.setUint32(28, CLIP_RATE * 2, true);
  view.setUint16(32, 2, true);
  view.setUint16(34, 16, true);
  tag(36, 'data');
  view.setUint32(40, samples.length * 2, true);
  samples.forEach((sample, i) => {
    const limited = Math.max(-1, Math.min(1, sample));
    view.setInt16(44 + i * 2, Math.round(limited * 32767), true);
  });
  return buffer;
}

// A Blob the box can play. Throws when the browser cannot read the file.
export async function toClip(file) {
  const buffer = await file.arrayBuffer();
  if (fitsTheBox(readWavHeader(buffer))) return new Blob([buffer]);
  const Context = window.OfflineAudioContext ?? window.webkitOfflineAudioContext;
  const sound = await new Context(1, 1, CLIP_RATE).decodeAudioData(buffer);  // Also changes the rate
  const mixer = new Context(1, Math.max(1, sound.length), CLIP_RATE);
  const source = mixer.createBufferSource();
  source.buffer = sound;
  source.connect(mixer.destination);
  source.start();
  return new Blob([writeWav((await mixer.startRendering()).getChannelData(0))]);
}
