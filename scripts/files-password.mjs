// The password of the files page of the box, which the notes of tracks/ use too
import fs from 'node:fs';

const settings = new URL('../local.ini', import.meta.url);
const PUBLIC_DEFAULT = 'hippie-safari';  // Same as in platformio.ini
export const filesPassword = () => (fs.existsSync(settings) && fs.readFileSync(settings, 'utf8').match(/^files_password\s*=\s*(.*\S)/m)?.[1]) || PUBLIC_DEFAULT;
