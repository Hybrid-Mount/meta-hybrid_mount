// SPDX-License-Identifier: GPL-3.0-only
const assert = require('node:assert/strict');
const test = require('node:test');
const { validateReleaseAssets } = require('./release-assets.cjs');
const expected = [
  'Hybrid-Mount-6.2.6-2000-universal.zip',
  'Hybrid-Mount_Wear-6.2.6-2000-universal.zip',
  'Hybrid-Mount_Normal-6.2.6-2000-riscv64.zip',
  ...['Normal', 'Wear'].flatMap(flavor => ['arm64', 'armv7', 'x86_64'].map(
    target => `Hybrid-Mount_${flavor}-6.2.6-2000-${target}.zip`,
  )),
].map((name, i) => ({ name, sha256: String(i).repeat(64) }));
const draft = { draft: true, tag_name: 'v6.2.6' };
const assets = expected.map(p => ({ name: p.name, digest: `sha256:${p.sha256}`, state: 'uploaded' }));

test('all validated package digests may be published in any order', () => {
  validateReleaseAssets(draft, assets, 'v6.2.6', expected);
  validateReleaseAssets(draft, [...assets].reverse(), 'v6.2.6', expected);
});

test('missing, extra, duplicate, unfinished or altered assets block publication', () => {
  for (const candidate of [
    assets.slice(1), [...assets, assets[0]], assets.with(1, assets[0]),
    assets.with(2, { ...assets[2], state: 'new' }),
    assets.with(3, { ...assets[3], digest: assets[0].digest }),
    assets.with(4, { ...assets[4], name: 'unknown.zip' }),
  ]) {
    assert.throws(() => validateReleaseAssets(draft, candidate, 'v6.2.6', expected));
  }
});

test('a published release, wrong tag or incomplete expectations block publication', () => {
  assert.throws(() => validateReleaseAssets({ ...draft, draft: false }, assets, 'v6.2.6', expected));
  assert.throws(() => validateReleaseAssets(draft, assets, 'v6.2.7', expected));
  assert.throws(() => validateReleaseAssets(draft, assets, 'v6.2.6', expected.with(1, expected[0])));
  assert.throws(() => validateReleaseAssets(draft, assets.slice(1), 'v6.2.6', expected.slice(1)));
});
