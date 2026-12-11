# Modernization Backlog

SpaceMonger is now buildable with VS2022/CMake, so the useful work is
incremental modernization rather than a full rewrite.

## Next

- [x] Benchmark live-layout mutex hold time and scan throughput before implementing incremental size propagation.
      The opt-in benchmark and run instructions are in
      `docs/LIVE_SCAN_BENCHMARK.md`. On 2026-10-16, a Release x64 run on Windows
      10.0 build 26300 (AMD64 Family 26 Model 68 Stepping 0, AuthenticAMD;
      16 logical processors and 16 default scan workers) used 2,000 directories
      × 1,000 files and three alternating scan-only/live-layout pairs. All six
      samples matched the independent manifest: 2,000,000 files, 2,000 folders,
      and 4,098,266,080 selected logical bytes. Each live sample made two
      cadence-triggered layouts: an empty startup snapshot and one populated
      snapshot (1,339–1,776 treemap nodes), for six calls total and three
      populated calls. Median scan-only throughput was 4,698,800 files/s and
      9,628,466,081 bytes/s (0.426 s); live layout was 4,559,505 files/s and
      9,343,032,495 bytes/s (0.439 s), a −2.96% change and 13 ms longer median
      wall time. Layout held the tree mutex for 12.778 ms total over six calls
      (2.130 ms mean, 6.276 ms max; p95 bucket upper bound 4.194 ms) and waited
      0.019 ms total (0.016 ms max; p95 upper bound 0.004096 ms). Empty startup
      calls rounded to 0.000 ms hold; populated calls averaged about 4.26 ms.
      Worker mutation totals were derived from the verified file+folder count:
      6,006,000 acquisitions per mode across three runs. Instrumentation timed
      one deterministic mutation in 256 per worker. Scan-only sampled 23,489
      locks (71.703 ms wait, 3.053 µs mean, 0.500 ms max, p95 ≤16.384 µs; hold
      4.555 ms total, 0.194 µs mean, 0.078 ms max, p95 ≤0.512 µs). Live sampled
      23,488 locks (78.088 ms wait, 3.325 µs mean, 0.452 ms max, p95 ≤16.384 µs;
      hold 4.888 ms total, 0.208 µs mean, 0.085 ms max, p95 ≤0.512 µs).
      Fixture creation took 162.884 s, cleanup 67.131 s, and approximate
      temp-volume free-space change was 7.303 GB. Defer incremental propagation:
      the measured live-layout difference was 13 ms per scan on this host, while
      populated layout lock hold averaged 4.26 ms per call. This result
      is limited to this machine and deterministic fixture. Alternating order
      reduces but does not remove cache/order effects; larger-than-2M and
      real-drive workloads remain unverified.
- [ ] Resolve existing x64 conversion warnings in DriveDialog.cpp and Freedoc.cpp.
- [ ] Verify failed/partial-scan dialogs, cancellation, and mixed-DPI behavior interactively.

## Recovered From The Original 2.1 Binary (2026-11-14)

Behavioral analysis of the original Sixty-Five SpaceMonger 2.1 binary (SHA-256
`1052ab5a75743d8a6ce3d28bcfb2b0043457e5fe0b5ceb4b91449e39138613c4`, VC6, build
20060908) produced the following additions, all traceable to observations in
the shipped binary:

- [x] **Command line**: the original's embedded usage text documents
      `spacemonger [options] [path]` with a config-file option and window
      show-state options. Reimplemented as a pure parser (`CmdLine.h`) with
      `--maximized/--minimized/--hidden`, `-c/--config FILE`, `--help`, and an
      immediate-scan positional path. Partially advances the folder/UNC
      scanning item below: any path (folder or share) can now be scanned, but
      there is still no interactive folder picker.
- [x] **Roving (portable) mode**: the original's install.txt documents a
      marker-file switch between installed and roving modes. Reimplemented
      with the same outcome: a `SpaceMonger.ini` next to the executable (or
      `--config FILE`) moves settings from the registry into that file, with
      no change to the single-file distribution constraint. INI store and
      validation covered by `SettingsStore_test`.
- [x] **Emergency Mode**: original strings ("SpaceMonger is starting in
      Emergency Mode", "There was an error while starting SpaceMonger")
      describe a safe-mode offer at startup. Reimplemented: when three or more
      stored settings fields are invalid, the program offers "continue with
      default settings (nothing is saved)" or exit. First launches with no
      stored configuration never trigger it.
- [x] **Map/Disconnect Network Drive**: the original 2.1 imported
      `WNetConnectionDialog`/`WNetDisconnectDialog` from MPR.dll. Both dialogs
      are now in the treemap context menu.
- [x] **Crash log**: the original shipped an external `anticrash.dll` whose
      crash.log we analyzed (an unguarded NULL dereference in the original's
      HTML help renderer, and its GetVersionEx version lie). Reimplemented
      standalone in `CrashLog.h`: unhandled exceptions write `crash.log` beside
      the executable (%TEMP% fallback) with registers, instruction bytes, and
      stack, using RtlGetVersion for accurate OS reporting. Covered by
      `CrashLog_test` with a fabricated EXCEPTION_POINTERS replicating the
      original's crash shape.

## Recently Completed

- [x] **Save/Load Scan Results (snapshots)** (2026-12-11)
      The scanned tree can now be written to a self-contained `.smsnap` file
      and reopened without rescanning: `FolderSnapshot.{h,cpp}` serialize the
      `CFolder` tree (names, logical and allocated sizes, timestamps, already in
      display order) plus the scanned root path, cluster size, volume
      free/used/total space, and file/folder/byte counters.  The right-click
      menu gains "Save Scan Results..." and "Open Scan Results...";
      `CFolderTree::LoadSnapshot` swaps the loaded tree into the document and
      the normal view/sidebar/location-bar refresh path takes over, so zoom,
      tooltips, hit-testing and every other view feature work unchanged.  The
      store is versioned and validates magic, version, entry counts, name
      lengths and depth before rebuilding; damaged or newer files are rejected
      without disturbing the current tree.  Covered by `FolderSnapshot_test`
      (round trip, truncated file, future version).
- [x] Fix live snapshot ownership on allocation failure and exception paths; add allocation-failure regression coverage.
- [x] Make allocated-size API initialization safe for concurrent scan workers.
- [x] Report failed roots and partial scans, including access-denied directories and depth-limit truncation.
- [x] Reconcile current documentation and explicitly select C++17 in CMake.
- [x] Replace stale VS Code tasks with CMake configure/build/test tasks.
- [x] Remove local absolute compiler and SDK paths from VS Code C/C++ settings.
- [x] Document the VS Code workflow in BUILDING.md.
- [x] Fix GDI / HICON leak in CDriveDialog with proper CDriveInfo RAII destruction.

## Filesystem Scanning

- [x] Move scan traversal away from ANSI-only Win32 calls.
- [x] Add long-path-safe path construction before touching recursive scanning.
- [x] Add tests around path joining and file-size accounting before changing scan
      behavior.
- [x] Review reparse-point handling for modern Windows symlinks, mount points,
      and cloud placeholders.
- [x] **Multi-Threaded / Asynchronous Scanning**
      Implemented in AsyncScanEngine with background directory workers and a UI message loop. Throughput depends on the filesystem and live-layout work; measure before claiming a speedup.
- [x] **Live Progressive Treemap Rendering During Scan**
      Implemented with a 250 ms minimum interval and change detection. Snapshots own their copied names; layout work still holds the tree mutex.

## Code Health & Architecture

- [x] **Extract Treemap Layout Engine into a Pure Module**
      Implemented in TreemapLayout.cpp with headless layout and hit-testing regression coverage.
- [x] Replace fixed-size buffers and unsafe formatting calls in narrow passes.
- [ ] Decide whether unused `CFolder` mutation methods (`DelFile`, `RenameFile`, `FindFile`) should be implemented or removed.
- [x] **Full Unicode Migration (`_UNICODE` / `UNICODE`)**
      The app and test targets now build with `UNICODE` / `_UNICODE`; paths, scan progress/details, treemap titles and tooltips, drive labels, dialogs, and shell operations use wide strings and APIs. Added a filesystem-backed scanner regression using CJK, Greek, and Cyrillic names. Registry value names remain compatible, and the existing two-letter language preference stays an ANSI value to preserve its stored format.
- [x] Investigate C++ exceptions occasionally thrown in `FolderView` layout calculation for degenerate aspect ratios.

## Performance Optimizations

- [x] Allocate CFolder entry arrays lazily, starting at eight entries and doubling as needed.
- [x] Implement an Arena Allocator (Memory Pool) for filenames to prevent tiny heap fragmentation during large drive scans.
- [x] Use adaptive sorting in `CFolder::Finalize` (e.g., `std::sort` for small folders instead of an 8-pass Radix sort).
- [x] Store internal strings as `wchar_t*` instead of `char*` to eliminate `PathUtil::WideToAnsi` conversion overhead during scanning.
- [ ] **Incremental Live-Scan Size Propagation (replace `ComputeLiveSizes` full-tree walk)**
      *Background:* `AsyncScanEngine::GenerateLiveLayout` calls `ComputeLiveSizes`, which recursively recomputes folder sizes for the entire partially scanned tree on every 250 ms render tick while holding `m_treeMutex` — an O(N) walk that blocks all scan workers for its duration. Fine for typical disks at 4 Hz, but on multi-million-file scans the walk grows linearly and increasingly stalls scanning. The fix is incremental propagation: have workers bubble size deltas up the parent chain (atomics or per-folder accumulation) as files are discovered, so the render tick only reads already-current sizes instead of recomputing them from scratch.
      *Decision (2026-10-16):* Defer implementation based on the 2,000,000-file benchmark above: live layout changed median throughput by −2.96% and added 13 ms to median scan time; populated layout lock hold averaged about 4.26 ms per call. Revisit with larger varied fixtures or real-drive evidence. This run does not establish behavior for larger or real-drive workloads.
- [ ] **Modernize `CFolder` Data Layout (Struct of Arrays -> Contiguous Structures)**
      *Background:* `CFolder` currently manages five separate heap-allocated pointer arrays (`names`, `children`, `sizes`, `actualsizes`, `times`) through manual `malloc`/`free` and reallocation in `MoreEntries()`. Refactoring this into a single contiguous struct (e.g., `struct FolderEntry`) or an arena-backed contiguous array improves CPU cache locality during treemap layout traversal and sorting passes, while replacing error-prone manual memory management with clean RAII semantics.
- [x] Add a line-ending policy with `.gitattributes`.

## Platform & UI Modernization

- [x] **Treemap clickable during scans (original 2.1 parity)** (2026-11-15)
      The original 2.1 binary contains no EnableWindow calls at all, so its
      map window is never disabled while a scan runs. OnFileRefresh no longer
      disables the view: live nodes can be selected, hovered, tipped, and
      right-clicked mid-scan (the live-layout data layer and the scanActive
      menu/command gating from the interactive-treemap entry below already
      support this). Zoom is refused while CFolderTree::m_scanning is set
      (ZoomIn / ZoomToFolder), because each live frame rebuilds the layout
      from the engine root and would clobber a zoom within 250 ms; display
      toggles made mid-scan (G/F/map mode) take effect on the next live
      frame instead of blanking it. SetDocument now also clears the
      selection, closing a stale-pointer path when a scan fails before its
      first live frame.
- [x] **Left toolbar strip in the treemap + five size-map modes** (2026-11-15)
      The original 2.1's vertical strip on the treemap's left edge: cursor and
      zoom-to-region tools (drag a rectangle to zoom into the folder under
      it), zoom-out, refresh, up/down (zoom out/in), Show unscanned/hidden
      space (G) and Show free space (F) toggles, and the five map modes as a
      radio group — Physical (allocated sizes), Logical (apparent sizes),
      Union (every file equal), Log (logarithmic), Folder (folders large,
      files small) — implemented as a TreemapConfig size-metric hook so the
      mode also drives the split ordering. Layout gains config.offsetX so the
      strip shifts the treemap right. Hand/Search/Grid buttons are drawn
      grayed pending their features (pan/search/zoom-levels). Map mode and
      the unscanned toggle persist in the registry and roving INI. Physical
      mode equals Logical while a scan runs (live sizes fill both arrays).
- [x] **Interactive treemap during scans + original 2.1 right-click menu** (2026-11-15)
      Live-scan nodes now carry real tree pointers (top-level entries remapped
      onto the scan root), so the treemap stays fully interactive while a scan
      runs: hover, selection (re-resolved by name across live frames), title
      bar, info tips, and the right-click menu all work mid-scan; tree-mutating
      commands gray out while scanning and accelerators route through the scan
      pump. The context menu matches the original 2.1 layout — Zoom To Fit,
      Refresh, Zoom To Container, Zoom Back/Forward (new zoom-history stacks),
      Open, Open Container, Open in Notepad, Hide (layout re-partitions around
      hidden entries via a TreemapConfig filter hook; a rescan restores them),
      Copy/Move (folder picker + IFileOperation, tree sizes updated on move),
      Delete, Scan Folder, Copy Names to Clipboard, Properties — plus our
      drive commands at the bottom, with accelerators Shift-Z, Shift-F5, /,
      [, ], Ctrl-O, H, C, Del, Alt-Enter via a new accelerator table routed
      through CSpaceMonger::PreTranslateMessage.
- [x] **Scan status row (original 2.1 single-line style)** (2026-11-14)
      Replaced the floating scan-progress dialog with an embedded bottom row
      in the main frame: classic segmented progress bar on the left, bold
      "Scanning" plus the current path on the right. The chevron expands a
      second line with the file/folder counts and a Cancel button; Esc also
      cancels. `CFolderDialog`, `IDD_SCAN_DIALOG`, and the four scan-animation
      bitmaps were removed (`m_scan_animation` had no remaining consumer).
      During a scan the frame itself stays enabled while the view, sidebar,
      and toolbar are individually disabled, so the row's Cancel button works.
- [x] **Left Sidebar (Drives / Folder Tree / Favorites / Recent)** (2026-11-14)
      Rebuilt from the original 2.1 UI: a vertical tab strip docked left of
      the treemap. Drives lists every ready drive with its shell display name
      and icon (a click selects, double-click scans — same interaction as the
      Select Drive dialog); Folder Tree mirrors the scanned tree and
      zooms the treemap to the selected folder (`CFolderView::ZoomToFolder`);
      Favorites and Recent are persistent path lists (PathList.h, '|' delimited)
      stored with the other settings in both the registry and the roving INI.
      List management is covered by `PathList_test`; UI by
      `tools/smoke-sidebar.ps1`.
- [ ] **TreeMap / Statistics main-area tabs** (original 2.1 parity): the
      original shows TreeMap and Statistics as tabs above the main view. The
      Statistics view (file-type/size distribution) still needs behavioral
      analysis of the original binary.
- [x] **Location bar** (original 2.1 parity) (2026-11-15)
      The path row under the toolbar: a "Location" label with the classic
      separator glyph, followed by an editable dropdown showing the folder
      currently scanned. Typing a path and pressing Enter (or picking one from
      the dropdown, which lists `settings.recent`) scans that folder through
      `CSpaceMonger::ScanPath`, the same funnel the sidebar uses; an invalid
      path reports `scan_path_error_format` and restores the previous text,
      Escape reverts. The row is disabled while a scan runs, like the sidebar
      and toolbar, and scales with DPI. The combo's edit control is subclassed
      (`CLocationEdit`) so Enter/Escape reach the bar instead of the frame's
      single-key accelerators. Input normalization (quotes from Explorer's
      "Copy as path", forward slashes, `%VARS%`, bare drive letters) lives in
      `LocationPath.h` and is covered by `LocationPath_test`.
- [x] **64-bit (x64) and ARM64 Build Support**
      Implemented Win32, x64, and ARM64 build presets and CI builds. CI executes tests on x86/x64; ARM64 currently has build coverage only.
- [x] **High-DPI Support (Per-Monitor V2) & Classic 3D Character Preservation**
      *Background:* SpaceMonger retains its authentic, beloved 1990s retro 3D beveled toolbar buttons and crisp pixel typography while adding modern `PerMonitorV2` DPI awareness, long path support, and flicker-free button state updates.
- [ ] **Dark Mode Theme**: Optional Dark Mode palette for the treemap background, borders, and tooltip windows.
- [ ] **Custom Folder & UNC Path Scanning**: Add modern folder picker (`IFileOpenDialog` with `FOS_PICKFOLDERS`) to support scanning specific folders, mount points, and network shares.
- [ ] **Filters and Exclusions (Low Priority)**: Add the ability to ignore certain paths (e.g., `.git`, `node_modules`) or filter by file extensions.

## Project Hygiene

- [x] Decide whether the original VC6 workspace files remain historical
      artifacts or should move under a legacy folder.
- [x] Add a CI workflow once the required Windows/MFC environment is confirmed.

## Architectural Decisions

- **Keep Incremental C++ Modernization (2026-07-03):** Decided to stick with C++ and MFC modernization instead of doing a full rewrite (e.g. in Rust, C#). SpaceMonger's strength is its tiny executable size (< 1MB), lack of dependencies, and extreme snappiness. Upgrading scanning to wide/Unicode APIs solves the primary compatibility issues with modern OS installations (long paths, reparse points) while retaining these benefits.
- **Strict Single-File Executable Distribution (2026-08-13):** Distribution must strictly remain a single standalone `.exe` file (`SpaceMonger.exe`), with zero installer and no required `.zip` wrapping or accompanying files. Release notes and documentation live on the official website (https://andedammen.dk/spacemonger) and GitHub Releases rather than bundled text files.
- **Preserve Authentic 3D Retro Aesthetic (2026-08-13):** Do not impose flat, modern ComCtl32 v6 themes that strip the classic 3D embossed button borders or introduce blue hover boxes. SpaceMonger's charm lies in its clean, distinct 1990s aesthetic (beveled 3D buttons, crisp "Small Fonts" bitmap font, solid classic UI).

