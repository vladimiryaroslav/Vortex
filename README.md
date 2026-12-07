<p align="center">
  <img src="docs/screenshot-library.png" alt="Vortex library" width="900">
</p>

<h1 align="center">Vortex</h1>

<p align="center">
  A native Windows game launcher. Scans your drives, finds the games you already
  own, and launches them from one library — regardless of which storefront put
  them there.
</p>

<p align="center">
  <img alt="Version" src="https://img.shields.io/badge/version-1.0.0-7B5CFF">
  <img alt="Platform" src="https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-0A0B0E">
  <img alt="License" src="https://img.shields.io/badge/license-MIT-3DDC97">
  <img alt="Dependencies" src="https://img.shields.io/badge/dependencies-none-3DDC97">
  <img alt="C++" src="https://img.shields.io/badge/C%2B%2B-17-00599C">
</p>

---

Vortex is a single native executable written in C++17 with Win32, Direct2D and
DirectWrite. No Electron, no web runtime, no third-party libraries, no
installer, no telemetry. The UI direction takes inspiration from
[Hydra Launcher](https://hydralauncher.gg); the implementation is native.

## Features

- **Discovers games you already have** — Steam libraries on any drive, Epic
  manifests, GOG/EA/Ubisoft registry entries, Riot/Battle.net/Amazon folders and
  plain `Games` folders on every fixed drive.
- **Executable heuristic** for loose game folders: scores candidates by size,
  folder/token name match, depth and known installer/tool names, so it picks
  `cs2.exe` over `vconsole2.exe` and `HITMAN3.exe` over a mod tool.
- **Launches the right way** — `steam://rungameid/…` and Epic URIs when the
  store owns the game, direct `CreateProcess` otherwise.
- **Real platform icons** - bundled high-resolution brand marks (Steam, Epic, GOG, EA, Ubisoft, Riot, Battle.net, Amazon), the genuine File Explorer folder icon for local games, and the installed launcher's own icon as a fallback.
- **A real library** — cover-art grid, search, store filters, favorites, hidden
  games, manual entries, custom covers and context-menu actions.
- **Xbox detection with an honest answer** — Xbox / Microsoft Store installs are
  detected and flagged in-app, never added to the library, because Microsoft
  does not allow direct launching of UWP titles.
- **Native window** — frameless, DPI-aware, resizable and snap-friendly, with a
  consistent border that doesn't flash on focus.
- **Background work** — scanning and cover downloads never block the UI.

<table>
  <tr>
    <td><img src="docs/screenshot-settings.png" alt="Settings and supported stores" width="460"></td>
    <td><img src="docs/screenshot-xbox.png" alt="Xbox detection notice" width="460"></td>
  </tr>
</table>

## Supported stores

| Store | Discovery | Launch method |
|---|---|---|
| **Steam** | `SteamPath` registry key, `libraryfolders.vdf`, `appmanifest_*.acf` | `steam://rungameid/<appid>` |
| **Epic Games** | `EpicGamesLauncher\Data\Manifests\*.item` | `com.epicgames.launcher://…` |
| **GOG** | `GOG.com\Games` registry (32/64-bit) | direct executable |
| **EA / Origin** | `Origin Games` / `Electronic Arts\EA Games` registry | direct executable |
| **Ubisoft Connect** | `Ubisoft\Launcher\Installs` registry | direct executable |
| **Riot Games** | `C:\Riot Games` | direct executable |
| **Battle.net** | `Battle.net` install folder | direct executable |
| **Amazon Games** | `Amazon Games` folders | direct executable |
| **Local folders** | drive scan (`Games`, `SteamLibrary`, `Epic Games`, `GOG Games`, `XboxGames`, …) | direct executable |
| **Xbox / Microsoft Store** | `XboxGames` folders | **not supported** — detected and flagged, never added |

## Install

### Installer (recommended)

Download `VortexSetup-<tag>.exe` from [Releases](../../releases) and run it.
The installer:

- installs to `C:\Program Files\Vortex`
- creates a Start menu shortcut called **Vortex** — search "Vortex" to launch it
- registers Vortex in **Settings → Apps**, including an uninstaller
- bundles the application, so the install needs no internet connection

It requests administrator rights through UAC. The build is not code-signed, so
Windows SmartScreen may ask you to confirm before running it.

To remove Vortex: **Settings → Apps → Vortex → Uninstall**, or run
`C:\Program Files\Vortex\Uninstall.exe`.

### Portable

Every release also ships `Vortex-<tag>-portable.zip` — extract it anywhere and
run `Vortex.exe`. Nothing is written outside `%APPDATA%\Vortex`.

### Build from source

Requirements:

- Windows 10/11
- Visual Studio 2022 (or Build Tools) with the **Desktop development with C++**
  workload and a Windows SDK

```bat
build.bat
```

`build.bat` locates `vcvars64.bat` through `vswhere`, compiles the app with the
static CRT (`/MT`), then embeds it into the installer. Outputs:

- `build\Vortex.exe` — the application
- `build\VortexSetup.exe` — the installer (embeds the app)

## Usage

On first launch Vortex scans every fixed drive automatically. Common launcher
folders are always inspected; add extra folders in **Settings → Scan locations**
if your games live somewhere unusual.

| Action | How |
|---|---|
| Launch a game | Double-click a card, press **Enter**, or right-click → **Launch** |
| Search | **Ctrl+F**, or click the search field |
| Filter by store | Store chips above the grid, or the Stores list in the sidebar |
| Favorites | Right-click → **Add to favorites** |
| Hide / restore | Right-click → **Hide from library**; restore in Settings |
| Custom cover | Right-click → **Set cover…** |
| Rescan | **F5** or the Scan button |
| Close menus | **Esc** |

### CLI

```bat
Vortex.exe --scan
```

Runs a headless scan with your saved roots, prints a summary and writes
`vortex-scan.txt` plus `%APPDATA%\Vortex\scan-report.txt`. Handy for debugging
what Vortex sees.

## How discovery works

1. **Known launchers first.** Steam is read from the registry plus every library
   listed in `libraryfolders.vdf`; real names and app ids come from the
   `appmanifest_*.acf` files. Epic is read from its JSON manifests. GOG, EA and
   Ubisoft come from their install registries.
2. **Drive scan.** For every fixed drive, Vortex checks the usual suspects:
   `Games`, `SteamLibrary`, `Steam`, `Epic Games`, `GOG Games`, `Riot Games`,
   `XboxGames`, `EA Games`, `Origin Games`, `Ubisoft`, `Amazon Games`,
   `Battle.net`, and the matching `Program Files` subfolders.
3. **Executable heuristic.** Each candidate folder is walked (up to four levels,
   skipping redistributables, tools, crash handlers and engine folders). Every
   `.exe` is scored on size, how well its name matches the folder (including
   token matches such as `HITMAN3` vs `HITMAN - World of Assassination`), depth,
   and penalties for uninstallers, launchers, diagnostics and helpers. The best
   candidate above a threshold wins.
4. **Merge and de-duplicate.** The same game found twice is merged by install
   path, preferring launcher metadata (Steam/Epic/GOG) over a bare folder find.
   `steam_appid.txt` inside a folder promotes it to a proper Steam entry.
5. **Xbox is detected, not added.** Folders with `AppxManifest.xml` /
   `MicrosoftGame.config` are reported in a notice and kept out of the library.

## Data and privacy

Everything is local:

- Config — `%APPDATA%\Vortex\config.ini`
- Library cache — `%APPDATA%\Vortex\library.cache`
- Cover art — `%APPDATA%\Vortex\covers\<game-id>.jpg`

The only network request Vortex makes is fetching Steam cover art from Valve's
public CDN (`cdn.cloudflare.steamstatic.com`) when a Steam game has no cached
cover. There is no account, no telemetry and no update ping.

## Cover art

Steam games get `library_600x900` covers automatically (falling back to the
header image), cached locally. For everything else, right-click a game →
**Set cover…**, or drop a `<game-id>.jpg` / `<game-id>.png` into the covers
folder. Game ids are the 64-bit FNV-1a hash of the lowercase install path and
are printed in the scan report.

## Limitations

- Windows 10/11 x64 only — the UI is Direct2D, not a web view.
- Fixed drives are scanned; network shares and removable media are not.
- Xbox / Microsoft Store / UWP titles cannot be launched directly and are
  intentionally not supported.
- Games that require their store client to be running may still need it open.
- Automatic covers are Steam-only; other stores fall back to generated art.

## Releases

Pushing a tag such as `v1.0.0` runs
[`.github/workflows/release.yml`](.github/workflows/release.yml), which builds on
`windows-latest` and attaches two assets to the GitHub Release:

- `VortexSetup-<tag>.exe` — the installer
- `Vortex-<tag>-portable.zip` — the bare application plus docs

Every push and pull request is also built by the CI workflow.

## Project layout

```
build.bat                 one-command build (app + installer)
res/                      icon, version info, installer resources, icons
src/common.h              shared types, palette, geometry helpers
src/util.cpp              strings, paths, hashing, UTF-8
src/config.*              config + library cache
src/scanner.*             store detection, drive scan, executable heuristic
src/covers.*              WinHTTP worker queue for cover art
src/render.*              Direct2D/DirectWrite renderer, icons, bitmaps
src/app.h                 app state and hit-test rectangles
src/ui.cpp                layout, drawing, input
src/main.cpp              window, message loop, app actions
src/setup.cpp             installer / uninstaller
docs/                     README screenshots
```

## Contributing

Issues and pull requests are welcome. Two rules keep the project what it is:

1. **No third-party runtime dependencies.** Native Win32/Direct2D only.
2. **Test on Windows 10 and 11** — include what you tested if you touch the
   window, DPI or rendering code.

Keep commits focused, match the existing style, and describe behaviour changes
clearly.

## Credits and trademarks

- UI inspiration: [Hydra Launcher](https://hydralauncher.gg) — direction only,
  no code shared.
- Platform artwork in `res/icons/` was supplied for this project and is used solely to identify the stores it launches; every mark remains the property of its owner. If you fork or redistribute Vortex, check each platform's trademark/asset guidelines or drop in your own artwork.
- Launcher icons are extracted at runtime from the official clients installed on
  the user's machine when available; local games use the Windows shell's folder
  icon.
- Built with the Windows SDK (Direct2D, DirectWrite, WIC, WinHTTP, Win32).

Steam, Epic Games, GOG, EA, Ubisoft, Riot Games, Battle.net, Amazon Games, Xbox,
Microsoft and all related names and logos are trademarks or registered
trademarks of their respective owners. Vortex is an independent project and is
not affiliated with or endorsed by any of them. Marks are used only to identify
the platforms being launched.

Want a different mark for a store? Replace the corresponding PNG in
`res/icons/` (white artwork on transparency) and rebuild — the resources are
wired in `res/vortex.rc`. Icons of installed launchers are read from the
clients themselves at runtime, so no assets are needed when the store is
installed.

## License

[MIT](LICENSE) © 2026 Xryn — free to use, modify and redistribute. Credit is
appreciated.
