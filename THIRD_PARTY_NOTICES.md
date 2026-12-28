# Third-Party Notices

DosGameLauncher bundles or depends on the following third-party components.
This file summarizes their licenses and distribution boundaries. It is provided
for informational purposes; the original license texts shipped with each
component take precedence.

## Bundled in source

### miniz 3.0.x (`third_party/miniz/`)
- Author: Rich Geldreich <richgel99@gmail.com>
- License: **Unlicense / public domain** (see the "unlicense" statement at the
  end of `third_party/miniz/miniz.h`).
- Use: ZIP archive CRC validation and extraction (with Unicode path support).
- A minimal `miniz_export.h` export-macro shim is added for the Windows build.

## Runtime / build dependencies (not bundled in source)

### Qt 6.8 (`Widgets`, `Network`, `Concurrent`, `Svg`)
- License: **LGPL-3.0** or **GPL-3.0** (commercial licenses also available from
  The Qt Company). See https://www.qt.io/licensing/.
- Use: GUI, networking, SVG icon rendering; Qt runtime DLLs are deployed via
  `windeployqt` in the portable package.
- Distribution: when distributing the portable build, include the Qt runtime
  libraries, keep their license/copyright notices, and provide a way to relink
  against a modified LGPL Qt (per LGPL-3.0 section 4 / 6).

### DOSBox-X
- License: **GPL-2.0-or-later** (see https://github.com/joncampbell123/dosbox-x).
- Use: launched as a separate process to run DOS games; **not** statically
  linked into this application. The portable package downloads `dosbox-x.exe`
  at runtime into `dosbox/` on first game launch, or the user can point to an
  existing installation.
- Distribution boundary: this launcher communicates with DOSBox-X only through
  a generated `.conf` file and command-line arguments, so the launcher itself is
  not a derivative work of DOSBox-X. If you redistribute `dosbox-x.exe` inside
  your own package, you must comply with its GPL-2.0-or-later terms (provide the
  corresponding source and license notice).

## Game assets and metadata

- Game catalog (`games.json`), descriptions and cover images are fetched at
  runtime from the [rwv/chinese-dos-games](https://github.com/rwv/chinese-dos-games)
  project and the `dos.lol` services. Their respective authors retain all
  rights; this program does not redistribute those assets in its source tree.
- Game ZIP packages are downloaded from their upstream hosts or supplied by the
  user; this program does not include any game binaries.
