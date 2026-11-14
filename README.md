# SpaceMonger

SpaceMonger is a native Windows disk-space visualizer with a classic MFC
interface, background scanning, and a live treemap.

Download the standalone executable from
[the release website](https://andedammen.dk/spacemonger).
No installer or companion files are required.

- [Build and test instructions](BUILDING.md): Visual Studio 2022, CMake, and Win32/x64/ARM64 presets.
- [User guide and limitations](README.TXT): usage, disk accounting, and partial scan results.
- [Backlog and architectural decisions](BACKLOG.md): priorities and distribution/UI constraints.
- [License](LICENSE.txt).

The build explicitly selects C++17 and Unicode. Filesystem paths and names
remain wide strings through the MFC UI and Windows shell actions. Treemap names
keep the classic Small Fonts face where it supports their characters and use
an installed Unicode font for unsupported scripts. Live updates run at most
every 250 ms and skip unchanged scans. Failed roots are reported as errors;
unreadable or depth-limited subtrees produce a non-modal partial-result notice.
Partial whole-drive scans also show an “Unavailable (estimate)” treemap block
for the unaccounted volume-used space.

## Command line and portable mode

### Sidebar

The main window has the original's left sidebar with four vertical tabs:

- **Drives**: every ready drive with its shell name and icon; single click
  scans it.
- **Folder Tree**: the scanned tree; selecting a folder zooms the treemap
  there.
- **Favorites**: right-click to add the current location or remove entries.
- **Recent**: the last ten successful scans; click to rescan.

Favorites and Recent persist with the other settings (registry or roving INI).

### Command line

Features recovered from the original Sixty-Five SpaceMonger 2.1 binary and
reimplemented for this project (see BACKLOG.md for the analysis notes):

```
spacemonger [options] [path]

  -c, --config FILE     Store settings in FILE instead of the registry or
                        the default SpaceMonger.ini.
  --maximized           Start with the main window maximized.
  --minimized           Start with the main window minimized.
  --hidden              Start with the main window hidden.
  -h, --help            Display a help dialog and exit.
```

A trailing path (drive root, folder, or network share) is scanned
immediately after startup. Settings live in the registry by default; if a
`SpaceMonger.ini` sits next to the executable, the program switches to
roving (portable) mode and keeps all settings in that file instead — copy
the folder to a USB drive and it will not touch the host machine's registry.
If the stored configuration is damaged at startup, the program offers the
original's Emergency Mode: continue with default settings (nothing is
saved), or exit. Unhandled exceptions write a diagnostic `crash.log`
beside the executable (falling back to %TEMP%), like the original's
anticrash.dll but with accurate OS version reporting.

Historical implementation records:

- [Treemap design](docs/superpowers/specs/2026-08-15-treemap-layout-engine-design.md)
- [Treemap plan](docs/superpowers/plans/2026-08-15-treemap-layout-engine.md)
- [Live-scan design](docs/superpowers/specs/2026-08-15-live-progressive-treemap-scan-design.md)
- [Live-scan plan](docs/superpowers/plans/2026-08-15-live-progressive-treemap-scan.md)

These records describe the original work; implementation-status notes identify
subsequent decisions.
