# nirisnap

A native Wayland screenshot and annotation overlay for the
[niri](https://github.com/YaLTeR/niri) compositor — a minimal port of
[tobi/omasnap](https://github.com/tobi/omasnap). It captures the focused
monitor before mapping an exclusive layer-shell surface, so the editor never
appears in its own screenshot. The editor retains annotations as movable,
resizable vector layers and preserves the monitor's native pixels on scaled
displays.

[![Looping omasnap demonstration](assets/omasnap.gif)](assets/omasnap.mp4)

The binary keeps the upstream `omasnap` name — the port is a deliberately
tiny patch on top of upstream so it can be rebased cheaply. See
[NIRI.md](NIRI.md) for the branch model, sync workflow, and versioning.

## Features

- Freeform region and full-monitor capture modes.
- Select/move/resize layers, mouse-wheel scaling, and eight external
  recropping handles.
- Arrows, straight lines, smoothed freehand strokes, translucent highlighter
  strokes, rectangles, numbered markers, and editable Neucha text.
- Per-layer preset or custom colors, undo/redo history, OCR-region capture,
  mesh-gradient backdrops, and rendered drop shadows.
- Pin a finished capture as a bottom-right always-on-top layer surface,
  launched from the same executable and visible on every workspace.
- Crash-resistant working snapshots under `/run/user/<UID>/omasnap/`
  (falling back to a private `/tmp/omasnap-<UID>/`), written immediately
  after selection and overwritten after every completed edit. Saving moves
  that file into `~/Pictures/Screenshots`; clipboard output streams the
  same PNG.
- Verified PNG clipboard output through `wl-copy`/`wl-paste`, plus
  timestamped files under `~/Pictures/Screenshots` by default.
- Correct native-pixel export on fractional or integer-scaled monitors.

## Platform scope

The supported target is **Wayland + niri**. Monitor discovery reads
`niri msg --json focused-output`; `grim` captures the monitor before the
layer maps; the renderer, layer surface, and clipboard use standard Wayland
protocols.

Upstream's clean window-surface capture is dormant on niri: it needs the
`ext-image-copy-capture-v1` / `ext-image-capture-source-v1` protocols, which
niri does not implement, and niri's IPC exposes no on-screen geometry for
tiled windows. Region and full-monitor capture, and the entire annotation
editor, work unchanged. For window shots, use niri's built-in
`screenshot-window` action; if niri gains those protocols, the upstream code
path is still here waiting.

Runtime commands used by the application:

- `niri`
- `grim`
- `wl-copy` and `wl-paste`
- `tesseract`
- `notify-send`; notification failure does not invalidate output.

## Install on niri

### Fedora

```bash
sudo dnf install cmake gcc-c++ qt6-qtbase-devel layer-shell-qt-devel \
  wayland-devel wayland-protocols-devel grim wl-clipboard tesseract libnotify
```

```bash
git clone https://github.com/saifulapm/nirisnap.git
cd nirisnap
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --parallel
cmake --install build
```

The install step places:

- `~/.local/bin/omasnap`
- `~/.local/share/applications/omasnap.desktop`
- `~/.local/share/licenses/omasnap/Neucha-OFL.txt`

Ensure `~/.local/bin` is on `PATH`, then verify:

```bash
omasnap --version
```

### Other distributions

Any distro works given the same dependency set: CMake, a C++23 compiler,
Qt 6.8+ base (with pkg-config files), KDE's layer-shell-qt, wayland-client
headers with `wayland-scanner`, the wayland-protocols XMLs, plus the runtime
commands listed above. On Arch:

```bash
sudo pacman -S --needed base-devel cmake pkgconf qt6-base layer-shell-qt \
  wayland wayland-protocols grim wl-clipboard tesseract tesseract-data-eng \
  libnotify
```

### niri binding

In `config.kdl`:

```kdl
binds {
    Print { spawn "omasnap"; }
    // or any key you like, e.g. the macOS-style region slot:
    Mod+Shift+4 hotkey-overlay-title="Screenshot: Region (omasnap)" { spawn "omasnap"; }
}
```

Reload with `niri msg action load-config-file` (needed if your config is
symlinked) and press the key.

## CLI capture modes

Running without arguments opens freeform region selection:

```bash
omasnap
omasnap --capture-region
omasnap --capture-fullscreen
```

Compatibility positional names `region`, `fullscreen`, and `smart` (maps to
region) are also accepted. These options choose what is initially selected;
the editor still controls whether the result is copied, saved, or both.

### Edit an existing image

Point omasnap at any readable image (a path or file URL) and it opens
straight into the annotation editor with the whole image selected, skipping
the screen-capture step:

```bash
omasnap ~/Pictures/Screenshots/screenshot-2026-08-11_10-00-00.png
omasnap --file /path/to/capture.png
```

A saved capture's notification carries a click-to-edit action (through the
qshell notification server's `qshell-exec` hint), reopening the finished
screenshot in the editor. Clipboard-only captures are not retained on disk
and therefore have no delayed edit action.

Environment overrides:

```bash
OMASNAP_SCREENSHOT_DIR="$HOME/Pictures/Captures" omasnap
OMASNAP_OCR_LANGS="eng+deu" omasnap
```

Install the corresponding Tesseract language data before adding a language
to `OMASNAP_OCR_LANGS`.

## Controls

### Capture selection

| Input | Action |
|---|---|
| Drag | Select a region |
| `Ctrl+A` | Select the full focused monitor |
| `Esc`, `Esc` | Dismiss |

### Annotation editor

| Input | Action |
|---|---|
| `V` | Select/move/resize layers; wheel scales the selected layer |
| `A` | Arrow |
| `L` | Straight line |
| `F` | Freehand stroke |
| `H` | Highlighter |
| `C` | Numbered marker |
| `R` | Rectangle |
| `T` | Neucha text |
| `O` | Drag an OCR region and copy recognized text |
| `B` | Cycle backdrop |
| `1`–`6` | Set annotation color |
| Wheel | Scale selected layer or change active tool size |
| Double-click text | Reopen text editing |
| `Delete` | Delete selected layer |
| `Ctrl+Z` | Undo |
| `Ctrl+Shift+Z`, `Ctrl+Y` | Redo |
| `Ctrl+C` | Copy PNG only |
| `Ctrl+S` | Save PNG only |
| `Enter` | Copy and save |
| `P` | Pin the capture on screen and close the editor |
| `Esc` | Return to Select; press again to close |

Creation tools return to Select after one placement without selecting the
new layer. In Select mode, arrows and lines show only their two endpoint
handles; other layers show a selection boundary. The eight blue/white
handles outside the image recrop its corners or edges.

## Development and verification

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
QT_QPA_PLATFORM=offscreen ./build/omasnap-smoke /tmp/omasnap-smoke
```

The smoke executable exercises startup modes, capture selection, temporary
snapshot updates, annotation tools, undo/redo, vector movement and scaling,
text editing, OCR, native-DPI output, and external crop handles.

## Acknowledgements

nirisnap is a port of [omasnap](https://github.com/tobi/omasnap) by Tobias
Lütke; the capture and annotation workflow is his, inspired in turn by
[Shottr](https://shottr.cc/), [Satty](https://github.com/Satty-org/Satty),
and [Flameshot](https://github.com/flameshot-org/flameshot).

The bundled Neucha font is distributed under the SIL Open Font License; its
license is in `assets/OFL.txt` and is installed with the application.
