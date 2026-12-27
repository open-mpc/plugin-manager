# Open MPC Plugin Manager

Browse the Open MPC catalog on the MPC itself, and install, update and remove plugins, add-ins, launcher apps and controller scripts there.
You need a computer once, to copy the Manager onto a drive.

![Scrolling the front page, opening Instruments and using the scroll buttons](docs/app/browse.gif)

## Which version

| MPC OS | Use |
|---|---|
| 3.11 or later | 3.0, a launcher app with a tile in the mode menu. [Download 3.0.1](https://github.com/open-mpc/plugin-manager/releases/tag/plugin-manager-app-v3.0.1). |
| 3.10.1 | 2.6.1, the plugin that runs on a track ([releases](https://github.com/open-mpc/plugin-manager/releases)). |

2.6.1 is the last version that runs as a plugin. Its documentation is the [README at that tag](https://github.com/open-mpc/plugin-manager/tree/plugin-manager-g2-v2.6.1#readme).

## Install 3.0

**From the 2.x Manager:** open Addins and install **Plugin Manager 3** (with the 2.x Plugin Manager App add-in it shows as an update). MPC restarts
once and Plugin Manager is in the mode menu.

**By hand:**

1. Download `Plugin-Manager-Launcher-3.0.1-mpc.zip`, one zip for every MPC and the Force. Unzip it and you get one folder, `plugin-manager`.
2. Copy that folder into a folder called `Launchers` in the root of an SD card or USB drive, and leave the drive in. MPC lets no program run
   from such a drive, so the first tap of the tile copies the app to the internal storage and runs it from there. The root of the internal
   drive works too, if your MPC lets a computer or its browser write there.
3. On the MPC, go to **Preferences > Enhancements**, turn on **Enable Enhancements** and accept the warning. Leave **Launchers** ticked. Tick
   **External Plugin Support** as well, or MPC won't show the plugins you install.
4. Open the mode menu, go to the page after the last page of modes, and tap **Plugin Manager**.
5. The first run offers to install a small display add-in, which restarts MPC once. With it, the Manager opens over MPC while MPC keeps
   running. Without it, MPC stops while the Manager is open, so save your project first. The add-in changes how MPC starts, and Akai does not
   support it.

To remove the Manager completely, run `sh <drive>/Launchers/plugin-manager/uninstall.sh` over SSH, then delete the folder.

## Using it

### Discover

Discover lists what you don't have yet. The front page has the six kinds (Instruments, Effects, MIDI, Addins, Apps, Controllers) and rows of
picks, trending and new plugins. Drag to scroll, or use the buttons at the right edge to move by a row, by a page, or to the top or bottom.

| Front page | A kind, as a grid (there is a list too) |
|---|---|
| ![The front page](docs/app/home.png) | ![Instruments as a grid](docs/app/grid.png) |

**FILTERS** opens a full-page sheet with every filter on it, each a row of choices: sort, type, style, tag, developer, source (open or closed)
and first letter. A choice in one row updates the others. A long row ends in **+ more**, which opens its full list. The button at the bottom says
how many results are left.

| Filters | A plugin's page |
|---|---|
| ![The filter sheet, on Developer](docs/app/filters.png) | ![A plugin's page](docs/app/details.png) |

### Installing

Plugins and add-ins are queued. Pick what you want, then tap **APPLY**, and MPC restarts once for all of it. If an install fails, the plugin
folder and MPC's settings are put back. If the power goes in the middle, a journal finishes or undoes the step.

![Filtering by developer, then queueing an add-in](docs/app/install.gif)

Launcher apps and controller scripts install and uninstall straight away. Controller scripts need MPC's setting for unverified controller
scripts.

Some controller scripts come with a program or a native library. They are under **Controllers** too, with a ROOT or NATIVE tag, and go through
**APPLY**. A new install asks you to confirm. It says what the script includes, what that asks the system for and which MPC OS versions it was
tested on. They also need MPC's setting for unverified controller scripts.

You can also install a plugin without a network. Put its package zip in `local-plugins` on a drive and it is listed with the rest.

### Manage

Manage shows what is installed and what has an update. **UPDATE ALL** takes plugins, apps and controller scripts.

| Manage | The dark theme |
|---|---|
| ![Installed plugins, two with updates](docs/app/manage.png) | ![The front page in the dark theme](docs/app/dark.png) |

### The other tabs

- Locations is where plugins get installed.
- Patches are changes to MPC itself. Each one is confirmed on screen first.
- Settings has the light or dark theme, beta plugins, the web page server and MPC's image cache.

### Data wheel and buttons

The wheel moves a highlight from card to card, and pressing it opens the card. MENU, MAIN and the other buttons that change MPC's screen close
the Manager. Both need the display add-in.

### Web page

With **Background server** on, open `http://<mpc address>:8790/` on a phone or computer on your network. The page has no password, so anyone on
your network can use it while it is on.

## Requirements and limits

- MPC OS 3.11 or later, Gen1 (armv7) or Gen2 (aarch64), and a network connection for the catalog.
- 3.0.0 has been run on a Live III and in the emulator for both generations. An earlier build has run on a Key 37 (Gen1). On a Force on 3.11 it has
  only run in emulation.
- Removing the display add-in needs SSH.

## Building and testing

This repo builds with the tools in [open-mpc/mpc-vst-plugins](https://github.com/open-mpc/mpc-vst-plugins), so point `MPC_VST` at a checkout
of it. CI pins that repo with `TOOLS_REF` in the workflows.

```sh
MPC_VST=../mpc-vst-plugins vst/build_themes.sh aarch64      # plugin + light and dark skins into vst/build/ (armv7 for Gen1)
MPC_VST=../mpc-vst-plugins tests/run.sh                     # the offline suite (about 10 minutes; needs Docker and network)
ONLY=safety MPC_VST=../mpc-vst-plugins tests/run.sh         # one section: devices addins links vst2 pick theme safety arch web
ONLY=devices:2/4 MPC_VST=../mpc-vst-plugins tests/run.sh    # a quarter of the fake devices, as CI runs them
```

CI (`.github/workflows/plugin-manager.yml`) runs every section as its own job in parallel, and `tests/run_parallel.sh` does the same locally.
The app zips are built by `.github/workflows/plugin-manager-app.yml`, or by hand with `shim/package_launcher.sh` (see its header).

`DESIGN.md` has the design and the evidence behind it, including what was seen on a device and what has only run offline. The dated device
findings are in `docs/NOTES.md` in mpc-vst-plugins.

The Manager has had its own repo since 2026-11. Before that it was `tools/plugin_manager_g2` in mpc-vst-plugins, and that history is kept here.
Releases up to 1.1.0 are in the old repo.

## Where it came from

This started as a fork of [poloq](https://github.com/poloq-instruments)'s
[mpc-vst-manager](https://github.com/poloq-instruments/mpc-vst-manager) at `f01948b` (1.2.0, MIT), with poloq's git history kept. A plugin
manager that lives inside MPC was poloq's idea, and so was the whole working application: the catalog browser, the download, checksum and
install pipeline, the detached restart that survives stopping MPC, the skin and layout generation, and the baked card screenshots. poloq made
every release up to 1.2.0 (1.0.1, 1.1.0 and 1.2.0), which added the details page, search, the filter and sort menus and the restart prompt.
Without that work this project would not exist.

This is the official OpenMPC version. It is maintained inside the OpenMPC project so that it keeps up with the catalog, its release rules and
the official ways to install, update and remove plugins. The Gen1 and Gen2 builds are released together. It also draws on ideas in Eurikon's
tool and on reports from people using it on real devices. The licences are in [NOTICE.md](NOTICE.md).

## Credits

**poloq** ([mpc-vst-manager](https://github.com/poloq-instruments/mpc-vst-manager), MIT): the concept and the whole original application,
releases 1.0.1, 1.1.0 and 1.2.0, the card screenshots, and the install flow tested on Gen1 hardware. The upstream README and testing guide are
kept in `docs/UPSTREAM_README.md` and `docs/UPSTREAM_TESTING.md`.

**jacob-sabella:** addin support for the manager (poloq PR #1: the catalog's `addin` kind, installed under `/data/mpc-addins/<id>` and removed with
its own `uninstall.sh`), the offline addin test fixture, the Key 37 test pass, and the Instruments-browser tile and default preset. For 3.0, the
filter sheet, the developer filter, larger text and the scroll buttons. For 2.0, reliability fixes found by running the Manager inside real MPC firmware under [QEngine](https://github.com/Peyton-C/QEngine)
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
