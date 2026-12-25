// SPDX-License-Identifier: GPL-3.0-only

function validateReleaseAssets(draft, assets, tag, expected) {
  if (!draft.draft || draft.tag_name !== tag) {
    throw new Error('Expected a draft for the current release tag; refusing to publish');
  }
  const digests = new Map(expected.map(p => [p.name, p.sha256]));
  // Four architecture splits and the universal update package.
  if (digests.size !== 5 || expected.length !== digests.size || assets.length !== digests.size ||
      new Set(assets.map(a => a.name)).size !== digests.size) {
    throw new Error('Expected all five distinct module ZIPs');
  }
  for (const asset of assets) {
    const digest = digests.get(asset.name);
    if (!/^[a-f0-9]{64}$/.test(digest ?? '') || asset.state !== 'uploaded' ||
        asset.digest !== `sha256:${digest}`) {
      throw new Error('Uploaded package identity or digest differs from validated packages');
    }
  }
}

module.exports = { validateReleaseAssets };
