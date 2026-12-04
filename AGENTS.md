# Arrange — agent notes

Qt Quick app (qmake6, C++17) for arranging Hyprland monitors. QML is the UI;
`Backend` owns the editable model, `hyprctl`, file writes, and the apply/revert
timer. The app writes Hyprland's Lua monitor config; it is not a general
display-server tool.

## Commands

- `bin/build` — qmake6 + make into `build/arrange`.
- `bin/test` — build and run every test offscreen. It does not forward test
  filters. For one test, build once, then:
  `QT_QPA_PLATFORM=offscreen ./build/tests/arrange_tests hdrAndColorSettings`
- `ARRANGE_TEST_SHOTS=/tmp/arrange-shots bin/test` — also save the QML test
  screenshots: main, popup, help, pending, color, color-hdr.
- `bin/install-user` — passwordless install under `~/.local`.
- `bin/install` — build the Arch package and install with `makepkg -fsi`; needs
  sudo.
- Version is in `src/main.cpp` and `pkgbuild/PKGBUILD`; bump both together.

## Safety

- Tests must use a fake `hyprctl` and a temp config. Never point Apply/Revert
  at the live session: a bad monitor rule can blank the only display. The
  user-facing 20-second revert is not a test harness.
- The loaded monitor file is detected from `hyprland.lua` (on this machine
  `~/.config/hypr/config/monitors.lua`); do not hardcode the usual
  `~/.config/hypr/monitors.lua` fallback.
- Do not touch `~/.config/hypr` from tests or unattended commands. The README
  screenshots use a fake `HOME` plus `ARRANGE_HYPRCTL`.

## Hyprland 0.57 quirks

- `hyprctl keyword monitor ...` is unsupported (`unknown request`). Monitor
  changes are generated as `hl.monitor({...})` in the Lua file and applied with
  `hyprctl reload`.
- Runtime window control uses Lua dispatchers, e.g.
  `hyprctl dispatch 'hl.dsp.window.float({ window = "address:0x…", action = "enable" })'`,
  then `hl.dsp.window.resize(...)` and `hl.dsp.window.center(...)`.
  `float` without `action` toggles; keep `action = "enable"` so a window already
  floated by a user rule is not unfloated.
- `hyprctl monitors all -j` includes disabled outputs. `hardwareDetails.hdr`
  is HDR capability, not whether HDR is active. `currentFormat` containing
  `2101010` means 10-bit.
- Valid `cm` values: `auto`, `srgb`, `dcip3`, `dp3`, `adobe`, `wide`, `edid`,
  `hdr`, `hdredid`. HDR is `hdr`/`hdredid`; write `cm`, `bitdepth`,
  `sdrbrightness`, `sdrsaturation`.
- `cm=hdr` is HDR **output**, not proof that a video is HDR. YouTube/browser
  content can remain SDR through a tone-mapped PQ output. The UI must say
  "HDR output", and docs must not promise content HDR. `setHdr()` defaults to
  `cm=hdr`, 10-bit, SDR brightness ≥1.2; `hdredid` is a trap (EDID primaries)
  and the UI warns; `resetToSdr()` restores sRGB.
- Fullscreen video can drop HDR through direct scanout or AutoHDR. The global
  `render.direct_scanout` / `render:cm_auto_hdr` options are outside the
  app-managed monitor block; do not edit them implicitly. Document the test
  instead. 4K30 is a red flag for HDMI bandwidth/choppiness.
- Do not self-float or call window resize/center dispatchers. Arrange is a
  normal tiled window and follows Hyprland's layout; `Main.qml` switches to a
  compact layout below 1024 px (`SettingsPanel.narrow` below 973 px). Test the
  narrow mode at 625×665.

## Apply/revert invariants

- `apply()` captures the current live layout via `monitors all -j` before
  writing the new block.
- `revert()`, a failed apply, and closing while pending all call
  `restoreLiveLayout()`: it writes a block for the **previous live layout** and
  reloads. Do not replace it with "restore the old file": the file can be stale
  and may turn off every screen. The tests
  `applyWritesBlockAndRevertRestoresTheLiveLayout` and
  `failedApplyRestoresTheLiveLayout` lock this behavior in.
- Replace only the marked block `-- >>> arrange >>>` … `-- <<< arrange <<<`.
  Preserve all other lines, write atomically with `QSaveFile`, and keep the
  one-time `.arrange-backup`.
- `hyprctl configerrors` is checked after every reload; a failure triggers the
  same safe restore path.

## Qt/QML gotchas

- `Screen` objects live in a `QList`. Never hold a `Screen&` across
  `pushHistory(m_screens)`: the undo copy shares the list, and writing through
  the old reference corrupts the snapshot. Take the reference after pushing
  (see `setScale`/`setHdr`).
- Add new QML and catalog files to `src/resources.qrc`, or they won't exist at
  runtime. Add new C++ files to `arrange.pro` and `tests/arrange_tests.pro`.
- QML tests find controls through the visual tree with
  `findItem(window->contentItem(), objectName)`. Repeater delegates have no
  QObject parent, so `findChild` misses them. Add `objectName` to new
  interactive elements.
- `SettingCombo` and `SettingSlider` use a `Binding` so the control writing
  `currentIndex`/`value` doesn't break the model binding. Keep that pattern.
- C++ owns state, files, `hyprctl`, and timers; QML only lays out and calls
  `Q_INVOKABLE`s. Don't move apply/revert/write logic into QML.
- Accent, corner radius and language come from Omarchy at runtime (`Theme`,
  `Translator`); never hardcode them. Every visible string needs a key in both
  `src/i18n/zh-TW.json` and `zh-CN.json`; `en.json` carries plural forms.

## Tests and fixtures

- The fake `hyprctl` in `tests/arrange_tests.cpp` answers `monitors`, `reload`
  and `configerrors`. Extend it when adding a new `hyprctl` call. The narrow
  window is covered by a resize + screenshot in the QML test.
- The QML smoke test loads `qrc:/Main.qml`, picks a resolution, drags a screen,
  opens Color & HDR, toggles HDR, and checks the pending card. It runs offscreen
  with `QT_QUICK_BACKEND=software`.
- Screenshots and test data must stay synthetic: no real usernames, home
  paths, monitor serials or model names.

## Packaging

- Qt 6.12 includes the Wayland platform plugin in `qt6-base`. Do not add a
  `qt6-wayland` dependency here; pacman cannot resolve it on this machine.
- `bin/install` builds `pkgbuild/arrange-<version>-1-<arch>.pkg.tar.zst` and
  installs it; `bin/install-user` copies the binary, desktop entry, icon and
  license under `~/.local`.
- Keep `pkgbuild/arrange.desktop`, `pkgbuild/arrange.svg`, and `LICENSE` in the
  package.
