// The texts that pass on the screen while the box waits: /splashes.txt, one per line, a line that
// starts with # is a heading. The rules are those of src/SplashList.cpp.
export const TEXTS_FILE = '/splashes.txt';
export const MAX_TEXT_LETTERS = 99;
export const MAX_TEXTS_BYTES = 24000;

// What phones type, as the font of the screen has it
export const tidyText = (text) => text.replace(/[‘’]/g, "'").replace(/[“”„]/g, '"').replace(/[–—]/g, '-').replace(/…/g, '...')
  .replace(/[\s\u00a0]+/g, ' ').trim();

export function textProblem(text) {
  if (!text) return 'Write something first.';
  if (text.startsWith('#')) return 'A text cannot start with #.';
  const strange = [...new Set(text.match(/[^\x20-\x7e\u00a1-\u00ff]/gu) ?? [])];
  if (strange.length) return `The screen cannot show ${strange.join(' ')}`;
  if (text.length > MAX_TEXT_LETTERS) return `${text.length} letters, the screen takes ${MAX_TEXT_LETTERS}.`;
  return '';
}

// Headings with their texts. Texts before the first heading are under ''.
export function readTexts(content) {
  const groups = [{ heading: '', texts: [] }];
  for (const line of content.replace(/^\ufeff/, '').split(/\r?\n/).map((text) => text.trim())) {
    if (line.startsWith('#')) groups.push({ heading: line.replace(/^#+\s*/, ''), texts: [] });
    else if (line) groups.at(-1).texts.push(line);
  }
  return groups[0].texts.length || groups.length === 1 ? groups : groups.slice(1);
}

export const writeTexts = (groups) => groups
  .map(({ heading, texts }) => [...(heading ? [`# ${heading}`] : []), ...texts].map((line) => `${line}\n`).join(''))
  .filter(Boolean).join('\n');
