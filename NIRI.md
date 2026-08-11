# nirisnap — omasnap on niri

A minimal port of [tobi/omasnap](https://github.com/tobi/omasnap) to the
niri compositor. The binary, layer namespace, and paths keep the upstream
`omasnap` name on purpose: the smaller the diff, the cheaper every rebase.

The whole port is the top commit(s) on `niri`; everything below them is
pristine upstream.

## What differs from upstream

- Monitor discovery reads `niri msg --json focused-output` instead of `hyprctl`.
- Notifications use `notify-send` instead of `omarchy-notification-send`.
- The window picker is dormant: niri implements no ext-image-copy-capture
  protocols and its IPC exposes no on-screen geometry for tiled windows
  (`tile_pos_in_workspace_view` is always null for tiled). Region and
  fullscreen capture, the full annotation editor, OCR, and clipboard/save
  output work unchanged. Use niri's native `screenshot-window` for window
  shots. If niri gains those protocols, the dormant upstream code path
  mostly just wakes up.

## Branch model

- `main` — untouched mirror of upstream `tobi/omasnap` main.
- `niri` — default branch: `main` + the port commit(s), rebased on every sync.

## Syncing with upstream

```bash
gh repo sync saifulapm/nirisnap -b main   # fast-forward fork's main from tobi/omasnap
git fetch origin
git rebase origin/main niri
cmake --build build --parallel && QT_QPA_PLATFORM=offscreen ./build/omasnap-smoke /tmp/omasnap-smoke
git push --force-with-lease origin niri
```

Force-pushing `niri` is expected — it is a rebased patch branch, not shared
history.

Two conflict guards, since the port rewrites README.md and deletes
`install-omarchy`:

- `.gitattributes` marks README.md `merge=port`; enable the driver once per
  clone with `git config merge.port.driver 'cp %B %A'`. During the rebase
  `%B` is the port commit's copy, so the niri rewrite always wins and
  upstream README changes never conflict (skim them during review anyway —
  install steps or controls may be worth mirroring).
- If upstream modifies `install-omarchy`, the rebase stops with a
  modify/delete conflict: resolve with `git rm install-omarchy` and continue.

## Versioning

The CMake project version is left exactly as upstream's, so
`omasnap --version` states which upstream base the port is built on. The
port's own revision lives in git tags: `v<upstream-version>-niri.<n>`,
e.g. `v1.0.6-niri.1`. Bump `<n>` only for port-side changes between
upstream releases; when upstream bumps its version, rebase and start over
at `-niri.1`.
