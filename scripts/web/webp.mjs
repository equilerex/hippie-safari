// WebP container edit: drop EXIF and XMP chunks. The picture data is not touched.
const METADATA = ['EXIF', 'XMP '];

function chunks(buffer) {
  if (buffer.toString('ascii', 0, 4) !== 'RIFF' || buffer.toString('ascii', 8, 12) !== 'WEBP') {
    throw new Error('Not a WebP file');
  }
  const list = [];
  for (let at = 12; at + 8 <= buffer.length;) {
    const size = buffer.readUInt32LE(at + 4);
    const end = at + 8 + size + (size % 2);
    list.push({ type: buffer.toString('ascii', at, at + 4), bytes: buffer.subarray(at, end) });
    at = end;
  }
  return list;
}

export const webpChunkTypes = (buffer) => chunks(buffer).map((chunk) => chunk.type);
export const webpMetadata = (buffer) => webpChunkTypes(buffer).filter((type) => METADATA.includes(type));

export function stripWebpMetadata(buffer) {
  const kept = chunks(buffer).filter((chunk) => !METADATA.includes(chunk.type)).map((chunk) => {
    if (chunk.type !== 'VP8X') return chunk.bytes;
    const bytes = Buffer.from(chunk.bytes);
    bytes[8] &= ~0x0c;  // Clear the "has EXIF" and "has XMP" flags
    return bytes;
  });
  const header = Buffer.from('RIFF\0\0\0\0WEBP', 'latin1');
  const result = Buffer.concat([header, ...kept]);
  result.writeUInt32LE(result.length - 8, 4);
  return result;
}
