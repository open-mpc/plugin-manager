# Open MPC Plugin Manager

> **Repo.** This is the Plugin Manager's own repo since 2026-11 (it lived in `tools/plugin_manager_g2` of
> [open-mpc/mpc-vst-plugins](https://github.com/open-mpc/mpc-vst-plugins), whose history is kept here). It builds with that repo's
> tools: point `MPC_VST` at a checkout of it. CI pins it with `TOOLS_REF` in the workflows. Releases up to 1.1.0 are in the old repo.

Browse the Open MPC catalog and **install, update and remove plugins, add-ins, launcher apps and controller scripts on the MPC itself**.
No computer is needed once it is installed.

**Which version**

| MPC OS | Use |
|---|---|
| **3.11 or later** | **3.0**: a launcher app with a tile in the mode menu. In beta: [3.0.0-beta.1](https://github.com/open-mpc/plugin-manager/releases/tag/plugin-manager-app-v3.0.0-beta.1). |
| **3.10.1** | 2.6.1, the plugin that runs on a track ([releases](https://github.com/open-mpc/plugin-manager/releases)). |

2.6.1 is the last version that runs as a plugin; its documentation is the [README at that tag](https://github.com/open-mpc/plugin-manager/tree/plugin-manager-g2-v2.6.1#readme).

## Install 3.0

1. If you have the 2.x **Plugin Manager app** add-in installed, remove it first (in 2.x, under Addins).
2. Download the zip for your MPC from the release: **aarch64** for MPC Live III, X, Key 61 and Key 37 (second generation), **armv7** for
   first-generation MPC (Live, One, X, Key) and Force. Unzip it: one folder, `plugin-manager`.
3. Copy that folder into a folder called `Launchers` in the root of an SD card or USB drive (or of the internal drive, where your MPC lets a
   computer or its browser do that), and leave the drive in.
4. On the MPC: **Preferences > Enhancements > Enable Enhancements**, and accept the warning. Leave **Launchers** ticked. For plugins to show
   up, tick **External Plugin Support** too.
5. Open the mode menu, go to the page after the last page of modes, and tap **Plugin Manager**.
6. The first run offers to install a small **display add-in** (MPC restarts once). With it, the Manager opens over MPC without stopping it.
   Without it, MPC stops while the Manager is open, so save your project first. It changes how MPC starts and Akai does not support it.

To remove the Manager completely, run `sh <drive>/Launchers/plugin-manager/uninstall.sh` over SSH, then delete the folder.

## What it does

- **Discover:** what you do not have yet. A front page of kinds (Instruments, Effects, MIDI, Addins, Apps, Controllers) and rows of new and
  picked plugins; a grid or list; search, sort, source (open or closed) and A to Z.
- **Manage:** what is installed and what has an update, with the same kinds. **Update all** takes plugins, apps and controller scripts.
- **Plugins and add-ins:** choose what you want, then **Apply**: MPC restarts once. If an install fails, the plugin folder and MPC's settings
  are put back, and a journal finishes or undoes a step the power cut short.
- **Launcher apps and controller scripts:** installed and removed straight away. Controller scripts need MPC's unverified controller scripts
  setting.
- **Data wheel and buttons:** the wheel moves a highlight from card to card and a press opens it. A button that changes MPC's screen (MENU,
  MAIN and the others) closes the Manager. Both need the display add-in.
- **Locations, Patches, Settings:** where plugins go, changes to MPC itself (each confirmed on screen), light or dark, beta plugins, the
  web page server, MPC's image cache.
- **Web page:** with **Background server** on, open `http://<mpc address>:8790/` on a phone or computer on your network. It has no password.
- **Your own zips:** a plugin's package zip in `local-plugins` on a drive is listed and installs without a network.

## Built on poloq's work

**This manager exists because of [poloq](https://github.com/poloq-instruments)'s
[mpc-vst-manager](https://github.com/poloq-instruments/mpc-vst-manager).** poloq did the groundwork that matters most: the idea of a plugin
manager that lives *inside MPC as a plugin*, the whole working application (catalog browser, the download, checksum and install pipeline, the
detached restart that survives stopping MPC, the skin and layout generation, the baked card screenshots), and every release up to 1.2.0 (1.0.1,
1.1.0 and 1.2.0: the details page, search, filter and sort menus, the restart prompt). This project started as a fork of that code, at
`f01948b` (1.2.0, MIT), with poloq's git history kept; nearly everything you see on screen is poloq's design. What we added is described below.
See [Credits](#credits) for the full list and [NOTICE.md](NOTICE.md) for the licences.

## Why an official OpenMPC version

This is the **official OpenMPC plugin manager**. It draws on everything that came before it (poloq's manager above all, plus the ideas in
Eurikon's tool and the reports from people using it on real devices) and is maintained inside the OpenMPC project, so that it **stays aligned with
the project's development**: the catalog, its release rules and the official ways to install, update and remove plugins. It is built to support
**both Gen1 and Gen2** devices: one app, a 32-bit (armv7) build for Gen1 and a 64-bit (aarch64) build for Gen2, released together.

## Requirements and limits

- MPC OS 3.11 or later, Gen1 (armv7) or Gen2 (aarch64). A network connection for the catalog.
- The 3.0 beta has been tested on the host and in emulation; it has not been run on a device as released. Gen1 and Force builds have only been emulated.
- Removing the display add-in needs SSH.
- The web page has no password: anyone on your network can use it while it is on.

## Building and testing

Point `MPC_VST` at a checkout of [open-mpc/mpc-vst-plugins](https://github.com/open-mpc/mpc-vst-plugins) (wrapper and build tools).

```sh
MPC_VST=../mpc-vst-plugins vst/build_themes.sh aarch64      # plugin + light and dark skins into vst/build/ (armv7 for Gen1)
MPC_VST=../mpc-vst-plugins tests/run.sh                     # the offline suite (about 10 minutes; needs Docker and network)
ONLY=safety MPC_VST=../mpc-vst-plugins tests/run.sh         # one section: devices addins links vst2 pick theme safety arch web
ONLY=devices:2/4 MPC_VST=../mpc-vst-plugins tests/run.sh    # a quarter of the fake devices, as CI runs them
```

CI (`.github/workflows/plugin-manager.yml`) runs every section as its own job in parallel. `tests/run_parallel.sh` does the same locally.
The app zips are built by `.github/workflows/plugin-manager-app.yml` (or by hand with `shim/package_launcher.sh`, see its header).

`DESIGN.md` has the design and the evidence behind it (what was seen on a device and what is only offline); `docs/NOTES.md` in mpc-vst-plugins has
the dated device findings. 
## Credits

**poloq, the foundation.** [poloq-instruments/mpc-vst-manager](https://github.com/poloq-instruments/mpc-vst-manager) (MIT): the concept and the
whole original application, releases 1.0.1, 1.1.0 and 1.2.0, the card screenshots, the tested install flow on Gen1 hardware. Without it this
project would not exist. The upstream README and testing guide are kept in `docs/UPSTREAM_README.md` and `docs/UPSTREAM_TESTING.md`.

**jacob-sabella:** addin support for the manager (poloq PR #1: the catalog's `addin` kind, installed under `/data/mpc-addins/<id>` and removed with
its own `uninstall.sh`), the offline addin test fixture, the Key 37 test pass, and the Instruments-browser tile and default preset. For 2.0,
reliability fixes found by running the Manager inside real MPC firmware under [QEngine](https://github.com/Peyton-C/QEngine)
([mpc-compat-tests](https://github.com/jacob-sabella/mpc-compat-tests); #49): MPC OS 3.10.1 install locations (no installs to the data
partition on a unit with a content drive, an attached drive when no internal one can take plugins), full drives and removals that are never
refused for want of room, an interrupted update that no longer blocks later ones, the APPLY press kept while the worker is busy, one press per
touch however long it is held, the catalog retried when it cannot be reached, a read-only addins folder refused up front, the theme kept through
the Manager's own update, and the offline tests on a frozen catalog snapshot; and the matching installer and desktop-app fixes in
open-mpc/mpc-vst-plugins#1079.

**Eurikon** ([plugin-manager-usb-for-open-mpc](https://github.com/Eurikon/plugin-manager-usb-for-open-mpc), MIT, Twisted Cable): ideas, not code.
Refusing to install without a listed content location, snapshot-and-restore around an apply, and a history file came from reading that tool.

**FullPace** (credited as *Padbangers*, poloq PRs #7 and #8): their reworked-screen work informed ours as ideas only. No code was copied, because the
PRs state no licence; any future copy waits for their yes.

**Bug reporters** whose issues on poloq's repo shaped the install-location rules: lionel-lints, camerondphillips, Potreba and djru5h; and the MPC
One user whose `mount` and settings output fixed the One's storage layout.

**Skin art:** the plugin thumbnails are screenshots supplied by each plugin's author in the catalog. Text in the skin is set in
[Titillium Web](https://fonts.google.com/specimen/Titillium+Web) (SIL Open Font License, shipped as `tools/html_art/fonts/OFL.txt`).

**OpenMPC / sd88me:** the Gen2 port (aarch64 build, install-location policy, per-architecture zips, rollback, theme, local zips, register,
history, tests), the OpenMPC look, and the catalog this reads.

"MPC" and "Akai" are trademarks of their owners; this project is not affiliated with Akai Professional. Nothing of Akai's firmware, skins or
images, and none of Steinberg's SDK, is in this repository.

## Licence

MIT (see [LICENSE](LICENSE); poloq's copyright notice is kept). Who wrote what, and what still needs permission, is in [NOTICE.md](NOTICE.md).
