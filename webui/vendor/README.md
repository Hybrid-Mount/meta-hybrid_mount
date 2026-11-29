# Wear component archive

`hanhanawa-wear-m3e-vue-0.2.0.tgz` is the Apache-2.0
`@hanhanawa/wear-m3e-vue` package built from `Hanhanawa/wear-m3e-vue` on GitHub,
commit `07d0d198fd092e157854ee03ce6b3524215734b9` (`main`, version `0.2.0`).
The archive includes the license, declarations, styles, runtime and integration guide.
The lockfile pins this local artifact; builds do not require a sibling checkout.

To replace it after updating the library, run `corepack pnpm install --frozen-lockfile`,
`corepack pnpm build` and `corepack pnpm pack` in the library checkout, copy the resulting archive here,
and update the file dependency with `corepack pnpm add ./vendor/<archive>.tgz`.
Run the add command from `webui` so Corepack selects the project's pnpm version.
Then run `corepack pnpm test`, `corepack pnpm test:wear` and
`WEBUI_FLAVOR=wear corepack pnpm build` there to check the installed artifact.
