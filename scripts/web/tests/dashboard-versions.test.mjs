// Phones keep versioned files for a year, so a stale version would hide a changed file
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { createHash } from 'node:crypto';

const logs = new URL('../../../sd-card-sample/logs/', import.meta.url);

test('no id of the dashboard is used twice', () => {
  const page = fs.readFileSync(new URL('index.html', logs), 'utf8');
  const ids = [...page.split('<script>')[0].matchAll(/\sid="([\w-]+)"/g)].map((match) => match[1]);
  assert.deepEqual(ids.filter((id, i) => ids.indexOf(id) !== i), []);
});

test('every dashboard file is asked for with the version of its contents', () => {
  const page = fs.readFileSync(new URL('index.html', logs), 'utf8');
  const links = [...page.matchAll(/(?<!\.)\.\/([\w-]+\.(?:js|webp))\b(?:\?v=(\w+))?/g)];
  assert.ok(links.length >= 3);
  for (const [, name, version] of links) {
    const hash = createHash('sha256').update(fs.readFileSync(new URL(name, logs))).digest('hex').slice(0, 8);
    assert.equal(version, hash, name);
  }
});
