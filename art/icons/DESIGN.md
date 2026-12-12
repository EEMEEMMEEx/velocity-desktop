# Velocity OS icons: the glass-desktop set

Velocity OS's own icons come from the glass-desktop alternative set in `art/icons/glass-desktop`:
SVG masters in `svg/{light,dark}/<name>.svg`, with `<name>-small.svg` drawn for 32 px and below, and
the preview sheets (`preview-all.png`, `preview-alt*.png`). App squircles sit on the 824/1024 grid
(80.5 % of the canvas).

They are installed as PNGs in `data/appicons` (shipped to `share/velocityos/appicons`). For each icon:

- `<Name>.png` and `<Name>-dark.png` are the set's 512 px renders.
- `<Name>-small.png` and `<Name>-small-dark.png` are its `-small.svg` rendered at 64 px.

The app loads `-dark` in Dark Mode and `-small` when an icon is drawn at 32 px or less
(`Icons::themeIcon`, `src/sphere/theme.cpp`).

| set file         | installed as        | used for |
|------------------|---------------------|----------|
| `settings-alt`   | `Settings`          | System Settings |
| `files-alt`      | `Files`             | Files |
| `terminal-alt`   | `Terminal`          | Terminal |
| `app-drawer-alt` | `Launchpad`         | the App Drawer (Dock) |
| `disk-utility`   | `Disk Utility`      | Disk Utility |
| `system-monitor` | `Activity Monitor`  | Activity Monitor |
| `camera`         | `Camera`            | Camera |
| `download`       | `Downloads`         | the Dock's Downloads stack |
| `trash-empty`    | `trashempty@2x`     | the Dock's Trash |
| `trash-full`     | `trashfull@2x`      | the Dock's Trash, full |
| `folder`         | `folder default`    | folders in Files and Spotlight |
| `file`           | `file`              | files of no known kind, in Files |
| `executable`     | `executable`        | programs (ELF binaries) in Files |
| `archive`        | `archive`           | zip, tar, gzip, xz, zstd, 7z, rar… in Files |

Not used yet: `photos` (no Photos app), `screenshot`, `warning`, `error`.
The special folders (Home, Desktop, Documents…) still use the theme's own folder icons.
