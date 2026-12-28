# OpenMPC Plugin Manager VST: design

Status 2026-10-27. Evidence tags: **device** = seen on hardware (Live III, MPC 3.10.0.49, unless stated), **offline** = read
from source or images, **inference** = my reasoning, not checked. Facts about this repo's own code were read from
`src/manager.c` at `f01948b`; the manager was not run.

## 1. Goal and non-goals

Goal: browse, install, update and remove catalog plugins and addins from the MPC screen, on Gen2 first.
- **Right target, never silent.** Install only where MPC will give the plugin its skin, and say on screen when that is not possible.
- **Gen2 native.** aarch64 build, `/data/Settings`, `/nvme/Synths`, `pluginList-arm-64bit`, a restart that really restarts.
- **Safe.** A failed install leaves `MPC.settings` and the plugin folder as they were.
- **Coexists with poloq's manager** (own uid and id, own work folder), so both can be installed while this one matures.

Non-goals: no root route (that is the stick and the desktop app's job); no edits to `SynthContentLocations` (decided with
the user 2026-10-27: too much risk for a few edge cases); no takeover of MPC's screen.

## 2. What we start from

poloq's manager is one C file (`src/manager.c`, 1658 lines) that builds as a VST2 plugin through `mpc-vst-plugins`'
wrapper. It reads the device on open (`probe_device()`), fetches the catalog, queues installs, writes `apply.sh` and runs it
under `systemd-run` so stopping MPC does not kill it, then restarts MPC. Its test harness (`tests/run.sh`) builds the
file against fake devices (`tests/devices/*.sh`) in a `gcc:12` container.

### 2.1 Open work on poloq's repo (no reply from poloq for weeks) and what we do with it

| # | What | Disposition |
|---|---|---|
| PR #12 (ours) | Gen2: `/nvme`, `/data/Settings`, `pluginList-arm-64bit`, restart on aarch64, aarch64 build target | **Take as is** (5 files, +39/-16; includes `tests/devices/gen2.sh`). Branch `ref/pr12-gen2` |
| #9 | exFAT SD rejected; silent fall back to an unwritable internal path; state file in the wrong place | **Fix in section 5**: gate on writable + exec, not on filesystem name; report the reason; state file beside the settings |
| #10 | only the internal drive is offered | **Fix in section 5**: let the user pick among usable `SynthContentLocations` |
| #6 + PR #7 | catalog capped at 64 entries (`MAXPKG`); live catalog has 111+ | **Take the idea** (growable list, cached view). Author's licence unstated: re-implement or ask (see NOTICE.md) |
| #5 (and closed #4) | a plugin whose zip ships no `mpc-plugin.json` drops out of INSTALLED after an update | **Fix in section 6**: write the manifest from the catalog entry after a successful apply |
| PR #8 | reworked screen: category tabs, scrolling list, info overlay, search, thumbnails (+8658/-1045, 135 files) | **Later (M5)**. Read for ideas; ask FullPace before copying; credit as Padbangers |
| #3 | MPC OS 2.x support | **Out of scope for G2**. Plugins load on 2.x but skins do not draw (docs/OS2_SKINS.md in mpc-vst-plugins) |
| #13 (ours, 2026-10-27) | say on screen when the target is not a content location | **Implemented by design in section 5** |
| #11 (ours) | rebuild against the wrapper's Q-Link/automation fix | **Free**: we build against the current wrapper |

## 3. Gen2 facts the design relies on

- **Settings** at `/data/Settings/<profile>/MPC.settings`; Gen1 has `/media/az01-internal/Settings/...` (device, both).
- **Plugin list key** `pluginList-arm-64bit` on Gen2, `pluginList-arm` on Gen1 (device).
- **Storage on a Live III** (device): `/synths` (nvme0n1p1, exfat, **read-only**), `/nvme` (nvme0n1p2, exfat, **rw**, user drive),
  USB `/media/<label>` (vfat, **noexec** on the unit tested 2026-10-22). The only writable, exec-capable place is `/nvme/Synths`.
  Plugins loaded from there draw their skin once `/nvme/Synths` is a content location.
- **A fresh Gen2 may not list `/nvme/Synths`** (offline: stock data dump of 2026-10-09 lists `/synths/Synths`, `/synths/Expansions`,
  `/usr/share/Akai/Content/Synths` and two removable drives). On such a unit the writable drive is not a content location, so every install lands without a skin. Who added `/nvme/Synths` on the tested unit is unknown.
- **Skin rule** (device, MPC 3.10.0.49): the plugin loads from its `file=` path anywhere; its skin is found only through a listed
  `Synths` folder. A trailing `/` on the entry works, and MPC keeps it on save. Untested: a space in the path, a leaf not
  named `Synths`, a clean-quit rewrite of the file.
- **Restart**: `systemctl stop|start acvs` (or `inmusic-mpc` on Hakai firmware). On 3.10 the unit still runs from the
  3.9.1 rootfs with the 3.10 `MPC` bind-mounted over it (device); the restart is unchanged.
- **Root filesystem is dm-verity read-only on Gen2** (device): nothing outside `/data`, `/nvme`, `/media` can be written. This
  is why the addins folder stays `/data/mpc-addins`.
- **No filtering by filesystem type was found in MPC** (offline, strings only: no `noexec`, `/proc/mounts` or `exfat` strings in
  the four `MPC` binaries). `noexec` still blocks loading a `.so` (kernel behaviour).
- **exFAT has no symlinks or exec bits** (inference): `install.sh` restores exec bits and symlinks from a `MODES` file. A package
  with symlinks may fail on exFAT; the desktop app already refuses such a target for a package that needs links (section 4b). Needs a device test before we promise exFAT for everything.

## 4. Review of Eurikon's installer

Read: README, DEVELOPER_FAQ, CHANGELOG, file list (`src/main.cpp`, `backend.cpp`, `sd_install.cpp`, `manager_update.cpp`,
`startup/hotplug.cpp`, `startup/bootstrap.sh`, `tools/deploy.cpp`). Source files not read line by line yet.

**What it is:** a standalone SDL2 application, not a plugin. It is launched from a USB stick or SD card (autorun on 3.9.1; a
"helper" imported into MPC Documents plus Shift+Menu on 3.10), stops MPC, takes the screen, and returns to MPC after five idle minutes.
Its own tests are on a Live II (Gen1) only; our Live III run of 2026-10-27 found 3.9.1 works and 3.10 does not open (docs/NOTES.md, mpc-vst-plugins).

| Idea | Verdict for G2 | Why |
|---|---|---|
| Runs outside MPC (own screen, own process) | **Not adopted** | Takes over the screen, auto-exits, restarts MPC on return (30 s+ on Gen1), and its launch routes are firmware-specific. A plugin stays in the user's project flow. |
| Writes installs through package scripts with `-y -n -t <target>` and `MPC_SETTINGS` set | **Same as poloq** | Both use the package's own `install.sh`. We keep that contract. |
| Requires a settings file, a writable+exec target **and a registered content location** before it lets you install | **Adopt** | It refuses where poloq falls back silently: exactly the skin problem of section 5. |
| `tools/deploy.cpp`: snapshot payload, registry and settings; verify; restore on failure | **Adopt the idea** | Its own FAQ says the default bundle lacks it and script failure can leave partial changes. We add a settings snapshot + restore around the apply. See 7. |
| `plugin-history.json` (schema 1: id, version, installed flag, timestamp), atomic save (temp, fsync, rename), refuses to overwrite invalid data | **Adopt** | History survives a plugin being removed or a zip losing its manifest (#5). Small and independent of the UI. |
| Per-source `local-plugins/` folder (install a zip you put on the drive) | **Adopt later (M4)** | Offline installs; checksum shown, not trusted. |
| Hotplug watcher for USB/SD | **Skip** | Needed for a launcher on removable media, not for a plugin in MPC. |
| Manager self-update from the screen | **Adopt later (M4)** | poloq's manager updates through the catalog like any plugin; keep that, check the hash. |
| 5 min idle exit, restart on crash | **Skip** | Plugin lifetime is MPC's. |
| Install target fixed to `/sdcard/Expansions` | **Not adopted** | Expansions is Akai's content tree; we use `Synths` folders (section 5). Our skin evidence is for `Synths`. |

## 4b. Review of our desktop installer (`mpc-vst-plugins` `tools/desktop`)

Read: its README (all of it), `backups.go`, `remove.go` heads, and a count of what poloq's `manager.c` has (grep, 2026-10-27).
The desktop app runs on a computer over SSH; the manager runs on the device. Same `install.sh` contract, so the safety work
below transfers. What the desktop app does that poloq's manager does **not** (grep found no trace in `manager.c`):

| Desktop feature | In poloq's manager? | Verdict for G2 |
|---|---|---|
| **Zip inspected before it is accepted**: one top folder, the manifest present, no path that leaves the folder, links that stay inside, at most 2 GB unpacked | No: `unzip -q -o` straight into the work folder, after the sha256 check | **Adopt (M3).** The hash proves the file is the catalog's, not that the catalog's zip is well-formed. Do it on the device before `unzip` runs as root |
| **Refuses a target that cannot store symlinks** when the package needs them (FAT, exFAT, NTFS), and a target without room | Space only (64 MB). No link check | **Adopt (M2).** Matters on Gen2: `/nvme` is exFAT (device). Probe with a real `ln -s` in the target and read the package's `MODES` file; say "this plugin needs a drive that stores links" on screen. Plain plugins are unaffected |
| **glibc and OS compatibility** from the catalog (`os_compat`, `max_glibc`): "will not load" / "may show an empty page"; warns, never blocks | No | **Adopt (M3).** Read the device's glibc once; reuse the catalog fields |
| **`<Synths>/.mpc-store`** records what was installed, shared with `mpc-store.sh update` | No: own `.pluginmgr-installed` | **Adopt (M3).** Keep both files in step so a plugin installed by the desktop app or `mpc-store.sh` shows as INSTALLED in the manager and the other way round |
| **Register every plugin folder** (`sync.sh`): folders copied by hand, or dropped from the list by MPC because a card was out at startup, get registered again; the list is backed up first | No | **Adopt (M4)** as an on-screen "N folders are not in MPC's list: register". Same script, same backup |
| **Removal keeps the user's own files** (manifest `user_data`: ROMs, kits, dumps) and refuses what it cannot identify | Runs the package's `uninstall.sh`; no `user_data` handling | **Adopt (M3).** Delete the folder except `user_data`; unknown folders are listed, not removable |
| **Backup pruning** (`MPC.settings.bak-*`: keep the newest N, never the newest, only files named like that) | No: backups pile up | **Adopt (M4)**, on screen, never while MPC is being stopped |
| **Knows whether a release's installer understands `-n`** (`defer` in the catalog) and says how many restarts it will cost | No | **Adopt (M3).** One restart per batch is a user-visible promise |
| **Embedded copies of `plugin_list.awk` / `sync.sh` with a test that they equal the release copies** | n/a | **Adopt** the test: the manager must not drift from the installers |
| Device patches (`patches.json`), firmware-built stick, SSH setup, reconnect/keepalive, drive picker | n/a | Not for a plugin on the device |

Result: the desktop app is better on **package safety, link-capable targets, compatibility warnings, and tidiness**. Poloq's
manager is better on **being on the device** (no computer). G2 takes both.

## 5. Install-target policy (the core fix; closes #9, #10, #13)

Candidates are the **`SynthContentLocations` entries** read from `MPC.settings`, nothing else.
1. Normalise each entry: strip CR and trailing `/` (MPC accepts the slash, device).
2. A candidate is **usable** when it, or its parent if it does not exist yet, is on a mount that is `rw` and not `noexec` and has
   at least 64 MB free. **No filesystem-name whitelist** (poloq's `bad_fs()` accepts only ext3/ext4/f2fs/btrfs, which is why the
   Gen2 `/nvme` exFAT drive and #9's exFAT card are rejected). Keep the leaf rule (`.../Synths`) until the leaf test is done.
3. Show every candidate with its reason when unusable ("read-only", "noexec", "factory content", "under 64 MB").
4. **Pick**: internal storage first (`/nvme`, `/sdcard`, `/media/az01-internal`, or any location on an internal device: `/dev/nvme*`, `/dev/mmcblk0*`, `/dev/loop*`, which is how an MPC One Gen2's `/storage/Synths` (a loop image on eMMC; `/synths` there is read-only) is told from its SD card and USB sticks; the user's own mount and `SynthContentLocations` output, 2026-10-28, offline test `one-gen2-storage`; the symlink rule below applies, `/storage` being exFAT), then others; the user can change it from the
   screen (closes #10), and the place confirmed on the restart prompt is remembered (`.openmpcpm-target` beside the theme preference; used when that folder is still a usable location, kept when it is not); an existing install of a plugin updates in place.
5. **No usable listed location: stop, do not fall back.** Show "Can't install: none of MPC's content locations is writable"
   with the list and reasons, and write the same to `device.txt`. (poloq falls back to its own folder, an installed plugin's
   folder, or a hard-coded default; none of those is checked against the list, and the note goes only to a log file.)
   An **Advanced** switch for an unlisted folder was considered and **not built** (decision 2026-10-28): it would install plugins MPC draws no skin for, and adding a
   location to `MPC.settings` was already ruled out as too risky for a few edge cases. Instead the banner says what is wrong in plain words ("None of MPC's 3 Synths folders can take a plugin", "MPC lists no Synths folder to install into") and `device.txt` has each location's reason.
6. The state file (`.pluginmgr-installed`) sits next to the settings profile, not under the target, so a read-only or
   removed target cannot break it.

## 6. Catalog and the installed list (closes #6, #5)

- Growable arrays; no `MAXPKG`. Cached filtered view rebuilt on refresh, tab or filter change.
- Choose the zip by device architecture from the catalog's `assets.aarch64` / `assets.armv7`; a Gen2-only plugin
  (`gen2_only`) is hidden or marked on Gen1; a plugin with no build for this device is greyed, never queued. Catalog contract: `mpc-vst-plugins` docs/CATALOG_SPEC.md.
- After a successful apply write `mpc-plugin.json` into the plugin folder from the catalog entry (installed version, catalog
  format), so a zip without one still shows as INSTALLED (#5; the version string must match a catalog release).
- Keep `plugin-history.json` as a second source for "was installed".

## 6b. The catalog browser screen (your idea, 2026-10-27)

Wanted: **thinner rows so more fit on a page, a small thumbnail on each row, and a tap on the thumbnail opens a bigger preview.**
Today (poloq 1.2.0, `f01948b`; read, not run): 3 cards per page (`#define ROWS 3`, 118 px tall in a 1280 x 628 plugin area). **Each card
already carries a baked screenshot** (184 x 92, `images/shots/<id>.png`, 84 ids at this commit), picked by `when=r<N>_shot:<id>`
buttons that `vst/shots.py` writes into `layout.conf` (255 lines = 85 ids x 3 rows) and `src/shots.h`; a tap on it (`r1_open`) opens the
details page with a bigger picture (270 x 135, `d_shot`). A plugin added to the catalog after `shots.py` ran "keeps its initials".
So your idea is mostly a **density** change, not a new feature: more, thinner rows, a smaller thumbnail, and a preview that opens on a tap.

Constraints:
- **A skin cannot load a picture from the network.** Every picture is baked into the plugin (see 6c for swapping during a restart).
- The per-id `when=` buttons make `layout.conf` grow with rows x ids: 5 rows would be about 425 lines for 85 ids. Poloq's PR #8 instead bakes a
  filmstrip (frames stacked down one PNG, 140 x 69 per frame, frame 0 generic, at most 127 plugins; big picture 560 x 275, 44 frames per
  strip because a strip may be at most 12288 px). Pick one after measuring MPC's load time for the layout on the Live III.
- A plugin newer than the build shows initials or the generic frame until the next build or thumbnail pack (6c).

Design:
1. **Row**: thumbnail (about 70x35, scaled from the 140x69 frame or its own smaller frame), name, one line of author · tags, badges,
   one action button. Target 5 rows per page; set the row height from the list area once the offline skin preview shows the text fits.
2. **Preview**: tap the thumbnail, or the info icon, for an overlay: the big picture, description, version/size/CPU, INSTALL/UPDATE/REMOVE, BACK. PR #8 already has such an overlay; reimplement unless FullPace agrees to a copy (NOTICE.md).
3. **Budget**: thumbnails as a filmstrip cost the same per row, but each page now drives more widgets (5 rows x image, text, button). Check MPC's screen-thread cost on the Live III before M5 is called done (docs/BENCH.md in `mpc-vst-plugins` has the method).
**Built 2026-10-28 (offline: engine, 105 params, layout, tests pass; the populated rows not yet seen on a device):** `ROWS 5`, rows 74 px apart and 70 tall (`vst/make_rows.py` writes the row layout and params, so a row is described once), a 112 x 56 thumbnail (the baked 184 x 92 ones scaled down; `vst/shots.py` now makes them at that size, 159 catalog screenshots) with the name and one meta line beside it, the channel/CPU badges on the first line and old-install/tested on the second, version and the update's `from` to the right of them, a 150 x 44 action button. The row's size and info lines are gone (the details view still has them). The tap on the thumbnail or title still opens the details view (the overlay below is that view). **Still to measure:** the screen-thread cost of 5 rows (budget item 3).
4. Do this **after** M2 and M3: it changes no behaviour, and the target policy matters more than the picture.

**Cost found on the Live III (device, 2026-10-28):** every thumbnail button is a component on every row, and each skin load makes MPC write cache files to a RAM disk it never empties (NOTES, same date). With 159 ids x 5 rows one load cost 250 to 830 MB and filled the 3.9 GB volume after about ten loads (black patches in the header); with only the 39 ids that have an aarch64 zip a load adds about 14 MB. `vst/shots.py --gen2` bakes that lean set. **Decision 2026-10-28 (the owner's): one big skin for Gen1 and Gen2**, every catalog screenshot (162 ids, about 19 MB zipped, 3.4k components), because on the Force (Gen1) most plugins would otherwise show initials; the Force's cache RAM disk held 0 files with the manager open. The Live III cost is mitigated, not removed: the manager empties the image cache whenever it restarts MPC itself (`apply.sh`, nothing has the files open then) and warns at 85% full; a reboot is still the only other way to empty it. A filmstrip per row (PR #8's way) would cut it further; not needed yet.

### Free closed-source plugins (2026-12-12; offline: `tests/run.sh` section `closed`, page-renderer and web page screenshots; no device run)
The behaviour and the warning's wording are agreed in mpc-vst-plugins `docs/CLOSED_SOURCE.md`. What is specific to the Manager:
- **Feed.** `catalog-closed.json` is read beside whichever catalog address answered. Missing or unreadable: the open plugins alone.
  An installed plugin whose `mpc-plugin.json` says `"source": "closed"` is marked too (also a zip in `local-plugins`).
- **Hiding.** Not installed and External Plugin Support not on: hidden. With Support switched off, `VST2 Plugins` folders are read for
  closed plugins only, so an installed one stays under Installed and Updates and its update stays in that folder.
- **Warning.** `cwarn` holds the plugin's id while the prompt is open; only `cwarn_go` / `cwarn_cancel` are taken. The web page asks with
  the browser's own dialog and sends `accept=closed`; `/api/queue` refuses a new closed install without it.
- **Screen.** The header made room for the third dropdown: narrower tabs, A-Z, search and the tag / search chip moved left.
  On a card the badge sits where "Old install" does; a closed plugin never shows that one.

### Controller scripts with a helper (2026-12-27; offline: `tests/run.sh` section `devaddins`; no device run)
The helper is a program the script starts or a native library it loads. The package (`"layout": "devices"`) and its installer are described in
mpc-vst-plugins `docs/ADDINS.md`. Specific to the Manager:
- **Shelf (2026-12-28; offline: section `devaddins`; no device run).** As on the catalog site: an entry that says `"controller": false` (Step Lock) is
  no controller mapping and is listed, counted, searched and filtered as an add-in, under **Addins**; what follows about the Controllers shelf is for
  the others. A Lua-only script of `controllers.json` with `"kind": "script"` (DupeTrack) is under Addins too. Either still installs into `Devices`.
- **Feed.** `catalog-devices.json`, read like `catalog-closed.json`. Only entries with `"layout": "devices"` and a plain folder name are listed,
  with the Lua-only scripts of `controllers.json` on the **Controllers** shelf, installed or not. A search finds them from anywhere; All, Addins
  and the home page's new and popular rows leave them out. In every feed, an entry whose id or version is not one plain word (letters, digits,
  `-_+.`) is left out: both go into folder names and `apply.sh`. A 2.x or 3.0 Manager does not read the file. A zip in `local-plugins` with that
  layout is treated the same.
- **Label.** The row says "Lua only", "Includes a native library" or "Runs a program as root", in the website's words, and the tag is NATIVE or
  ROOT. It is a library when the manifest's `native` lists only `.so` files and the flags have no "runs programs", else a program: an entry that
  lists nothing gets the stronger warning (`helper`, `helper_txt`).
- **Two kinds of install.** A Lua-only script is copied at once. One with a helper goes through the queue and APPLY like a plugin.
- **Hiding.** Not installed and MPC OS older than the entry's `min_os`: hidden. Installed: listed, with no update offered.
- **Where.** The first of `/nvme`, `/sdcard`, `/storage`, `/data/UserData` with an `MPC Documents` or `Force Documents` folder: the order the
  Lua-only scripts use, so one shelf has one place (`install.sh` alone looks at `/data/UserData` before `/storage`). With both on one drive, the
  MPC's model decides. An update stays where the script is. `install.sh` gets the folder with `-t`. Installed ones are found by the
  `mpc-plugin.json` their installer leaves in `Devices/<folder>/`. A copy under another folder name is not counted, and on a drive with both
  documents folders only this model's is read.
- **Copied in by hand.** `install.sh` refuses a folder it did not make. When the script's own folder is in `Devices` without `mpc-plugin.json`
  but with `.lua`, `.ini` or `.so` files, a new install stops at the tap and the status line names the folder to move (`by_hand`).
- **Edited scripts.** An update keeps the user's copy beside the new one. An uninstall deletes it, so REMOVE says which file was changed.
- **A drive that can't run programs.** `install.sh` installs on a noexec drive with a warning in `apply.log`; the status line repeats it.
- **A queued update** whose folder or drive has gone by the next REFRESH leaves the queue: it would be a new install without the question.
- **Not used.** `LD_PRELOAD`, `/data/mpc-addins`, Addin Restore and the newer `addin-lib.sh`: MPC loads these scripts itself.
- **Package check.** The unpacked `mpc-plugin.json` must have the entry's id, folder and layout, or APPLY stops before MPC does.
- **Safe copy.** In memory, as for any small folder. A folder too big for that gets no copy on the drive, since MPC and the installer would find
  every script twice in `Devices`; the installer keeps the old files until the new ones are in place.
- **Rollback.** What was in the script's place before the install stays there, a file or a link included (`had` in `item_run`).
- **Question.** A new install asks first, with `cwarn` like a closed-source plugin: what the helper is and that it has root's rights, what it
  asks the system for, UNVERIFIED CONTROLLER SCRIPTS, and the MPC OS versions it was tested on. The web page asks the same and sends
  `accept=root`. The Manager never turns that enhancement on. After an install the status line says to check it.

## 6c. Thumbnails that are newer than the build

**Done 2026-10-29 (offline; first real run pending):** a weekly check, `.github/workflows/plugin-manager-g2-thumbs.yml` running `vst/thumbs_check.sh`, regenerates the thumbnails from the live catalog, keeps every image already in the repo as it is (the encoder differs between machines) and, when there are new plugins, pushes a branch and opens a PR, or an issue with a compare link because this repo does not let Actions create pull requests. A person merges it and runs the release workflow. The proper fix (a thumbnail pack the catalog serves and the manager installs into its own skin at apply, with generic numbered slots in the layout) is designed above and not built. (loading images "from the network")

**Thumbnail pack, design of 2026-11-30 (the owner asked for a button that brings the latest screenshots without a release).** Replaces the
"generic numbered slots" idea: spare slot buttons would each be a component on every row, and components are what fill the Live III's image
cache (6b). What the skin really depends on is the option *count*: a `when=r1_shot:<id>` button compiles to
`IndexedEnabling/<option index>/<option count>/Parameter <n>` in `TUI.json` (mpc-vst-plugins `tools/shadow_skin.py` `cond`). So:
1. **Fixed capacity (phase 1, in a release).** `r<N>_shot` has "none" + 1023 options and `d_shot` "hidden", "none" + 1023 (`vst/shots.py`
   `CAP`, `src/manager.c` `SHOT_CAP`), the ids first and `slot-<n>` padding after them. The skin still has one button per real thumbnail.
   `shots.py` also writes `vst/openmpc_shots.txt` (the ids in option order) and `build_themes.sh` puts it in every skin folder; the engine
   reads it at start from the skin MPC loaded (the app's daemon: from the skin its page draws), else uses the compiled `SHOTS`. Test:
   `shots` in `tests/drive.c`, run by `ONLY=theme`.
2. **The pack (phase 2, CI).** For the latest release, CI checks out its tag, adds the thumbnails for catalog plugins that are new since
   (as `thumbs_check.sh`, keeping every tracked image), rebuilds only the two skins, and diffs them against the skin folders in the release
   zip. Skin file names are hashes of each look's description, not of the pixels, so an unchanged look keeps its name. The pack is a zip of
   the files that differ by name or sha256 (the new `TUI.json`, `openmpc_page.txt`, `openmpc_shots.txt`, the new images) plus each theme's
   whole manifest (`name sha256` for every file the new skin needs). It is uploaded to the release as `thumbs-pack.zip` and
   `thumbs-pack.json` (version, revision, id count, the zip's sha256), replaced on each weekly run. Nothing is deleted: a file that nothing
   references costs disk space only, not image cache, and an older pack applied on top is still a superset.
3. **REFRESH THUMBNAILS (phase 3, device).** The manager reads `thumbs-pack.json` for its own `PM_VERSION` with the catalog and offers
   the pack (SETTINGS row and web page) when its revision is newer than the skin's `.thumbs-rev`. The press queues a step for the next apply,
   run while MPC is stopped and journalled like the theme swap: for each of `.dark` and `.light`, copy to `.thumbs.new`, unzip that theme's
   files over it, check the manifest with `sha256sum -c`, then swap; the active `Plugin Skins` is copied from the wanted theme. Any failure
   keeps the old skins. A self-update brings a new release's skin, which has those thumbnails baked in anyway.
4. **The app (phase 4, built 2026-11-30, offline).** The app draws from its own copy of the skin (`pm-skin.tar`, unpacked into
   `/run/openmpc-pm-app` by `pm-app-start.sh` at MPC's start). APPLY also keeps the unpacked pack and its revision in `<APP_DIR>/thumbs`
   (swapped in whole) whenever the app is installed, and the engine offers the pack while either target (this plugin's skins, the app's
   store) is behind it (`tp_targets`; the app's own engine has only the store). At MPC's start `pm-app-start.sh` sees a kept revision the
   skin in `/run` lacks, stops the daemon (it reads the id list and page table once), unpacks the tar again, lays `common/` and the
   skin's theme over it, checks the manifest and starts the daemon on it. A pack that does not fit (an older one after the app was updated)
   leaves the packaged skin and is noted in `/run/openmpc-pm-app/thumbs.misfit`, so it is not retried at every start. Test: `ONLY=theme`.

**Built 2026-11-30 (offline, test `ONLY=theme`; not on a device):** phases 1 to 3. `src/manager.c` reads `THUMBS_URL` (the release's
`thumbs-pack.json`) on each refresh (`tp_load`) and offers it while its `rev` is above the skin's `.thumbs-rev`; SETTINGS row THUMBNAILS
(`set_thumbs_txt`, `set_thumbs_btn`, `thumbs_can`; the six SETTINGS rows are now 72 px tall, 78 apart) and the web page's `/api/thumbs?on=`
queue it; `prepare` downloads the zip by its sha256, checks it like a package zip and unpacks it to `WORK/thumbs` before MPC stops; `apply.sh`
does the per-folder copy, overlay, `sha256sum -c` and swap, journalled as `thumbs` with the folder as its act (`recover.sh` puts back a
folder cut off between the renames); a failure writes `thumbs|fail|...` and keeps every folder. CI: the `pack` job in
`.github/workflows/thumbs.yml` (not yet run). Only plugins new since the release get a picture: changed screenshots of existing ones are
not picked up, as in `thumbs_check.sh` (the encoder differs between machines). The first release with the fixed capacity has no pack until the job runs once after it.

**Device run 2026-11-30 (Live III, MPC OS 3.10.1, aarch64; Force, armv7; both with 2.1.0's other files):** a build of this branch with
the pack URLs pointed at `file:///tmp/pmtest/` (the release URL needs a release with the capacity). The 1024-option skin draws the cards'
and the details' thumbnails as before (307 ids), and the image cache took about 250 MB on one load, as before. A real pack (the 52 catalog
plugins with screenshots newer than the build, 1004 files, 14.4 MB) was offered as "52 NEW", queued by GET and applied by APPLY. On the device,
BusyBox `unzip` and `sha256sum -c` checked it, and the 3 skin folders were updated in 8 s (Live III, NVMe) and 79 s (Force, SD card). After
the restart, the new plugins showed their screenshots on cards and in the details, older ones kept theirs (the ids moved), and SETTINGS read
UP TO DATE. After that run: shared files go in `common/` once (14.4 to 13.3 MB: the thumbnail buttons differ by theme), and `shots.py`
keeps the existing id order and appends new ids, so the detail images (`sh_mode_0_<n>.png`, numbered by option) are not renumbered
(80 of them changed per theme in that run).

Costs: thumbnails show after the restart an apply does; the Live III image cache grows with real thumbnails only, as it does with
releases; the first pack after a release carries the whole `TUI.json` (about 12 MB, about 140 KB compressed). Not yet tested on a device: a skin
built with 1024-option shot parameters, and a swapped `TUI.json` with new ids (the image swap alone was verified on 2026-10-27, below).

A skin cannot fetch an image, and **MPC keeps skins in memory: re-inserting a plugin does not reload a changed skin, only an MPC
restart does** (device, verified 2026-10-04, `mpc-vst-plugins` SKILL.md step 5). So a downloaded picture cannot appear while the
manager is open. There is no way to push pixels either (README Limitations: only pre-drawn images and filmstrips).

What can work (all inference until tested):
1. **Baked strip + generic frame** (section 6b): no network; entries newer than the build show frame 0. First release.
2. **Thumbnail pack published with the catalog.** CI builds the filmstrip and an ids list (frame order) next to `catalog.json`; the
   manager downloads both, checks their sha256, and swaps the strip into its own skin folder **inside the apply, while MPC is stopped**,
   so the new thumbnails show after the restart the apply already does. No plugin rebuild per catalog entry.
3. **Safety**: swap with `x.new` then `mv`; keep the old strip for rollback (section 7); refuse a strip taller than 12288 px (stock sliders misbehave over it) or any image over 16384 px (`PORTING.md`); the ids list must match the frame count, else keep the baked strip.

**Device result 2026-10-27 (Live III, MPC 3.10.0.49):** with MPC stopped, a skin's 78 x 9984 filmstrip was replaced by a colour-swapped copy; after
the restart the knob drew with the new colours (the user's eye), then the original went back by hash. So swapping an image during a restart
works (mpc-vst-plugins docs/NOTES.md, same date). Not yet tested: the largest strip MPC accepts on Gen2, a swap with the plugin open, Gen1.

## 6d. Look and theme (your request, 2026-10-28)

Look: follow the catalog site (`mpc-vst-plugins` `tools/catalog_site/site.css`): warm light grey page `#e9e7e2`, panels `#f7f6f3`, text `#1b1c1f`,
red `#d63a30`, amber `#e0a100`. The dark theme stays as poloq drew it (`#0c0c0d` page), which is also the default.

Switch: **a theme setting that takes effect at the next restart.** An MPC skin is static pictures plus a layout, and a live switch would
double every picture and conditional widget. Instead the plugin folder ships both skins as `Plugin Skins.dark` and `Plugin Skins.light`,
and the manager copies the chosen one over `Plugin Skins` during the restart an apply already does (staged as `.new`, then `mv`). Device-verified
precedent: a replaced skin image shows after a restart (mpc-vst-plugins docs/NOTES.md, 2026-10-27).

Built so far (offline, 2026-10-28): `vst/make_light.py` makes the light skin from the dark one by a colour map by role (the dark skin is unchanged);
built in a scratch copy, rendered with `tools/studio.py preview`, and the restart prompt and header compare well side by side.
Screenshots stay as they are, as does the text over their baked dark corner chip (`*_kindtxt`).

Built (offline, 2026-10-28): the switch and everything behind it. A THEME pill in the header (`theme_btn`, live text `DARK` / `LIGHT  after restart`)
toggles the wanted theme, saved in `<settings base>/.openmpcpm-theme`; a pending theme counts as one queued change, so APPLY, the restart prompt (`Theme: light`)
and the restart flow carry it, and a theme-only apply is just the swap plus a restart. `apply.sh` stops MPC, then stages `Plugin Skins.<theme>` as `.skin.new`
and swaps it over `Plugin Skins` (the old one goes last). The theme in place is read from the file `.theme` inside the skin folder, so a self-update (which brings
the packaged dark skin) shows the pending change again instead of lying. The control is hidden unless both `Plugin Skins.dark` and `.light` are in the plugin
folder. `vst/build_themes.sh` builds both and lays them out; tests: fake plugin folder (`PM_OWN`), `theme` mode in `tests/drive.c`, and `run.sh` runs the generated
`apply.sh` and checks the swap.

Colours reviewed (offline, 2026-10-28, `studio.py preview` dark vs light): cards, the detail panel, INSTALL / UPDATE / queued / disabled buttons, the
"Old install" badge, the progress bar and the restart prompt read well; the "tested" badge border was too pale in light and is fixed in the map (`2f5e46` -> `5fae88`;
rebuild to see it). The live text could not be judged (the preview shows placeholders), only its colours. Logo: the four-square mark is poloq's, so the header and
the browser tile now use the catalog site's brand instead: a red dot with its soft halo and the letter-spaced wordmark (`OPEN MPC - PLUGIN MANAGER G2`).

Device finding (Live III, MPC 3.10.0, 2026-10-28): the manager opened, found `/nvme/Synths` (problem: none), showed 128 plugins and 11 updates with 3 cards per page, and the
THEME pill **flickered**: one tap sent `set theme_btn=1` twice (trace in the manager's log, no release in between), so the theme flipped and flipped back. Fixed: a second
press within 700 ms is ignored. Default is now **light** (no saved choice and the packaged `Plugin Skins` is the light skin; `build_themes.sh` lays it out so).

Not done / not verified: (1) live text colours on device; (2) **a device run**: whether MPC is happy with the extra `.theme` file and the `Plugin Skins.light/.dark` siblings, and that the swapped skin
shows after the restart (the swap itself is the 2026-10-27 device result, for one image); (3) **release packaging**: check that `release.py` ships the two extra
folders; (4) size: each skin is 7.8 MB, so the package grows by about 16 MB.

## 7. Apply and rollback

1. Queue on screen; **APPLY** asks, then writes `apply.sh` (poloq behaviour, kept).
2. `systemd-run` (or the cgroup-v2 fallback) detaches from MPC, stops MPC, **snapshots** `MPC.settings` and each touched plugin folder to a work folder on the same drive.
3. Runs each package's `install.sh -y -n -t <target>` or `uninstall.sh`, checks the exit status and that the plugin-list entry exists (`file=` and `uid`).
4. On any failure: restore the settings and the folders, mark the item failed with the log tail on screen, start MPC.
5. On success: refresh the manifest and history, start MPC.

Since 2.0.0 (roadmap items 1 to 3 and #49; the update screen tried on a Live III, the rest offline and emulator only):
- **Snapshots.** Sized by what the files hold (`ls -lR`), not by `du`: on an exFAT card with big clusters the Manager's 70 MB read as 932 MB. A folder of 48 MB or less (`PM_SNAP_KB`; up to 192 MB when MPC's freed memory has room for twice it) is copied to RAM. A removal too big for that, or with no room in RAM, gets no copy and is never refused for it: removing is how a user makes room on a full drive. If it fails, the folder stays as the uninstaller left it, `MPC.settings` goes back and the message does not claim it was put back. A bigger install is not copied when its installer stages the new folder beside the old one and swaps it in at the end (every `install.sh` since 2026-09-29, told by `STAGE=` in it); the old folder stays in place until that swap, and if such an install fails after it the files in place are kept and `MPC.settings` is put back. Only an older installer gets a copy on the drive: made as `.pm-safe-<id>.part/<folder>` and renamed to `.pm-safe-<id>` when whole, so a `.pm-safe-<id>` is always complete. `heal()` in `apply.sh` puts a whole one back and drops a `.part` (also `.pm-snap-<id>` copies from 1.3.7 and older).
- **Journal.** `apply.sh` writes `<base>/.openmpcpm-journal` on the settings drive (not `/tmp`, which a reboot empties): its own pid, then `begin`/`end` per step (tab-separated). It is deleted before MPC starts. `src/recover.sh` (embedded as `src/recover_sh.h`, `vst/gen_recover.py`) finishes or undoes a step that began and never ended. A whole `.pm-safe-<id>` copy is put back; otherwise a folder in place is kept as it is, and a missing one is put back from the safety copy, the installer's `.<folder>.old` or the failed folder; leftovers are removed; a cut-off skin swap is put back. It only renames and deletes, so it is safe with MPC running. The Manager runs it at start, and `apply.sh` runs it first. It does nothing while the `apply.sh` that wrote the journal still runs (the background server refreshes during an apply). What it did shows once: `The last update did not finish. <name>: interrupted ...`.
- **Progress.** `apply.sh` writes `/tmp/openmpc-pm/progress` (step, of, act, id, version) before each step. While a journal exists, `/api/state` carries it as `apply` and the web page shows the step.
- **Update screen.** `src/splash.c` (`openmpc-pm-splash`, static, in the `bgserver/` and `bgserver-gen1/` payloads; `vst/build_splash.sh`) draws that progress on the MPC's own display while MPC is stopped. `apply.sh` runs a copy in `/tmp/openmpc-pm` (a self-update replaces the plugin folder) with `/tmp/openmpc-pm/names` (id, name) once MPC is stopped, and stops it, plus `az0x-splashctl drop-display`, before it starts MPC. MPC fails to start ("Failed to initialise display") while anything else holds the display, so:
  - Where Akai's `az0x-splash` runs (Gen2 MPC OS 3.x: `/usr/bin/az0x-splashctl`, `/run/az0x-splash-control`), each frame is a 1280x800 landscape PNG shown with `az0x-splashctl show-image --drop`: Akai's splash turns it for the panel and lets go of the display at once, so nothing is held between frames. The default `--keep` blocks MPC until `drop-display` (Live III, 2026-11-21).
  - Elsewhere it takes DRM master itself (or gives up at once), sets the panel's mode with one dumb buffer and draws portrait panels turned 90 degrees as force-shadow does, or 270 where the device tree says the panel is mounted the other way: its rotation is 90 on the MPC X, X SE and XL and 270 on every other model (`inmusic,panel-rotation` on Gen1, the panel node's `rotation` on Gen2; read from the MPC OS 3.10.0 update images, 2026-12-12). Before that the update screen was upside down on an X and an XL (user report); the fix is checked offline only. `PM_SPLASH_ROT` overrides. The `az0x-splash` route needs no turning from us: its binary handles both mountings through the DRM "panel orientation" property.
  - Either way it exits when MPC runs (an older installer can start it), when `apply.sh` dies, when the progress file goes and after an hour. `--ppm OUT[.png]` renders one frame offline (tests/run.sh `splash`).
  - Verified on the Live III (3.10.1) by hand: frames, the pulse at about 80 ms a frame, and MPC starting straight after `--drop` frames. The direct-display path still needs a device without `az0x-splash`.

The restart path must not be compiled out on aarch64 (poloq's `#ifdef __arm__` turned the apply into a dry run: PR #12 fixes it; keep a test that fails if the aarch64 build takes the dry-run branch).

## 8. Testing

Offline, in the existing harness plus new fake devices (each built from a real `MPC.settings` layout, CRLF included):

| Fake device | Case |
|---|---|
| `gen2` (from PR #12) | Live III 3.9.1: no `/sdcard`, `/data/Settings`, `/nvme` exFAT rw |
| `gen2-310` | `/nvme/Synths` **not** listed; listed read-only `/synths/Synths`; USB noexec. Expect "Can't install", no fallback |
| `gen2-nvme-listed` | `/nvme/Synths/` with a trailing slash, CRLF. Expect target `/nvme/Synths` |
| `exfat-sd` (#9) | exFAT card rw+exec listed; internal path unwritable. Expect the card |
| `two-targets` (#10) | two usable locations; pick changes the target |
| `catalog-111` (#6) | fixture with 120 entries; all shown |
| `no-manifest-zip` (#5) | zip without `mpc-plugin.json`; still INSTALLED after update |
| `apply-fails` | package script exits 1 mid-way; settings and folder restored |
| `aarch64-restart` | aarch64 build must call `systemctl`, not the dry run |

Real device, Live III on 3.9.1 and 3.10 (the unit is the user's live setup: ask before every restart, back up first):
adapt `docs/UPSTREAM_TESTING.md`, plus: unlisted target shows the banner; a listed one draws the skin; a failed install rolls back.

## 9. Plan

| Step | Content | Exit test |
|---|---|---|
| M0 | Baseline: run `tests/run.sh` on poloq's code as is | **2026-10-27 (offline): the fake devices and the addin flow pass; the wrapper host test did not.** It failed two checks on poloq's unmodified `f01948b` against today's wrapper (`tick 1 steps one option` and the parameter-0 toggle), and `run.sh` hid that (a pipe). **Fixed in M1** (below). Needs network, Docker `gcc:12` and the `mpc-vst-plugins` checkout next to this folder |
| M1 | Merge PR #12; rename (id, uid, work folder); build aarch64; clean host test | **done 2026-10-27 (offline).** aarch64 build OK; `tests/run.sh` exits 1 when the host test fails (`pipefail`); with the `mpc-vst-plugins` change (branch `host-test-live-params`: `"live": true` params, option tests skip parameter 0) the host test passes and `run.sh` exits 0. Until that change is merged, run with `MPC_VST` pointing at a checkout that has it |
| M2 | Section 5 target policy + fake devices | **M2a done 2026-10-27 (offline):** no filesystem whitelist (rw + not noexec + not tmpfs/ramfs/squashfs/erofs/iso9660/cramfs); no fallback, only usable `SynthContentLocations` entries (problem "No install location", every location and its reason in `device.txt`); `tests/devices/*.expect` are checked, new fake devices `gen2-310-unlisted`, `gen2-nvme-slash` (CRLF + trailing slash), `exfat-sd` (#9), `volatile-location`; a fake `/tmp/pm-mounts` (test builds only) stands in for `/proc/mounts`. **M2b-1 done 2026-10-27 (offline):** a package whose `MODES` lists a symlink is refused, before MPC is stopped, when the target cannot store links (`Linky: needs a drive that stores symbolic links, and <target> does not. Nothing on the MPC was changed.`); test fixture `Linky` + `PM_NOLINKS` hook. **M2b-2 done 2026-10-28 (offline: engine, layout, and an offline skin render of the prompt with `studio.py preview`; not seen on a device):** the restart prompt shows `Install to: <place>  (1 of 2)` and a CHANGE button when more than one usable location exists; CHANGE re-prepares (downloads are cached) and reopens the prompt; fake device `two-targets`, `pick` test. **M3 part 1 done 2026-10-28 (offline, tests `safety`, `arch`; not run on a device):** the zip is inspected before it is unpacked (no absolute or `..` names, no backslashes, under 600 MB unpacked; on devices these checks only ran from 0.2.5, since BusyBox `unzip` has no `-Z`: docs/NOTES.md 2026-10-31), its manifest `arch` must match the device (refused before MPC stops, so the three wrong-arch updates of 2026-10-28 now say why on screen), each install/update/remove runs inside `item` in `apply.sh`, which snapshots the plugin folder and `MPC.settings`, restores both on a non-zero exit, and writes `id|ok|` or `id|fail|<last line>` to `/tmp/openmpc-pm/result`; after the restart the manager shows `Last apply: N done, M failed and put back as they were. <name>: <reason>` once; the catalog picks the zip by `assets.aarch64`/`assets.armv7` (device: acid-303, commander, tr-mpc queued correctly). **M3 part 2 done 2026-10-28 (offline, test `safety`):** a package that needs a newer glibc than the device (`max_glibc` in its manifest) or lists only another MPC OS (`os_compat`) is refused before MPC stops; the device's glibc is read at run time (`device.txt` has it) and MPC OS 2.x/3.x is *inferred* from it (below 2.39 reads as 2.x), because neither `/etc/os-release` (the Yocto base, 5.0.17) nor `MPC.settings` (stale, 3.9.1.2 on a 3.10 device) gives the MPC OS version (device, read 2026-10-28). **M3 part 3 done 2026-10-28 (offline, test `safety`):** the rollback copy of a plugin folder over 48 MB (`PM_SNAP_KB`) goes to a hidden `.pm-snap-<id>` beside it on its own drive after a free-space check (a copy in RAM could exhaust it), is removed on success, and an old one left by an interrupted update stops that plugin's next update; declared `user_data` is already kept by the package's own `uninstall.sh` (read from tools/release/uninstall.sh, not run). **M3 part 4 done 2026-10-28 (offline, test `safety`):** MPC starts once per apply: after each item `apply.sh` stops an MPC that an older installer without `-n` started again, and starts it at the end. Tests: `ONLY=<section> tests/run.sh` runs one section in about 25 s; the full run is about 9 minutes (it was about 25 until a quietly failing install step, which waited out a 120 s timeout on every device, was fixed on 2026-10-28). **M3 still to do:** `.mpc-store` sharing only (`user_data` is kept by the package's own uninstaller, and MPC now starts once per apply). **M2 finished 2026-10-28 (offline):** the red banner and the status line say what is wrong in plain words (device tests `no-synths-location.banner`, `volatile-location.banner`), and the Advanced switch for an unlisted folder was decided against (section 5); only device runs remain |
| M3 | Section 6 (catalog size, manifest), section 7 (rollback), and the 4b items marked M3 (zip inspection, glibc notes, `.mpc-store`, `user_data`, `-n` count) | `catalog-111`, `no-manifest-zip`, `apply-fails` pass |
| M4 | History file, local zips, self-update, register orphan folders, backup pruning (4b) | offline pass. **Done 2026-10-28 (offline, test `safety`):** `plugin-history.json` beside the state file (one line per plugin: id, version, installed, time; atomic; a file that is not ours is left alone; its version is a second source for an install the state file lacks); backup pruning (after a successful apply with MPC running, keep the newest 10 `MPC.settings.bak-*`, touch nothing else; automatic rather than a screen button, so it also runs for backups other installers made). **Local zips done 2026-10-28 (offline, test `safety`):** `<parent of a usable content location>/local-plugins/<name>.zip` becomes a card ("by local zip", its own sha256 on the card; nothing checks it against the catalog) and installs by the same steps as a catalog package. **Register orphan folders built 2026-10-28 (offline, test `safety`; not yet run on a device):** a folder in a usable content location with a `plugin-meta.xml` whose `file=` exists but whose file and uid no entry has is a card in INSTALLED ("not in MPC's list"); REGISTER queues it, and `apply.sh` adds the entry with the installer's own `plugin_list.awk` (embedded in `src/plugin_list_awk.h`, `vst/gen_awk.py`) inside `item`, which snapshots `MPC.settings` first. The Live III had no orphan (device: every folder in `/nvme/Synths` had an entry; both USB sticks are `noexec` vfat and not content locations), so a test folder was made there on 2026-10-28. **Still to do:** self-update |
| M5 | Screen rework: thin rows, thumbnails, preview (section 6b; ask FullPace before copying PR #8) | device run |
| Device | Live III 3.9.1, then 3.10; Gen1 (Force) regression | table in docs/ with dates |

## 10. Open questions and risks

- **Does `systemd-run` detach work on Gen2 3.10?** poloq's code has an "untested" cgroup fallback; only Gen1 was run. Device test needed before M3 is called done.
- **Leaf name**: must the location end in `Synths`? Untested on a device.
- **How is the manager itself installed on Gen2 3.10?** There is no autorun route; use `mpc-vst-plugins`' desktop app (its plugin manager stick opened on a stock 3.10 Live III, 2026-10-29, through the helper imported once into MPC Documents).
- **Licence of PR #7/#8 code**: ask before copying (NOTICE.md).
- **Name**: "MPC" is Akai's mark; the project already uses it descriptively. Keep "OpenMPC" wording off logos and the plugin's skin art.
- **exFAT and symlinks** (section 3): test a package that ships a symlink on `/nvme`.
- **Catalog id**: poloq's manager is catalog id `plugin-manager`; this one needs its own id and uid, and a catalog entry only after a device pass.

## 11. Bottom tabs: LOCATIONS, PATCHES, SETTINGS (your idea, 2026-11-07)

Status: design only, on `local/post-launch`. Nothing here is built. Keep MPC OS 3.10.1 details out of public branches until Akai publishes.

### Goal
Today the whole manager is one skin tab (`[tab PLUGINS]` in `vst/layout.conf`), so storage, drive choice, theme and device state are squeezed
into the header and the restart prompt. MPC draws one bottom tab per `[tab X]` of the layout (the DX7's VOICE, CARTS, ALGO ...). Add tabs, all
touch-driven like the existing page, to give those things room and to add features.

### Tabs
| Tab | Content |
|---|---|
| **BROWSE** (today's PLUGINS, renamed) | Unchanged: Discover / Installed / Updates, search, filter, sort, queue, APPLY. **The status line and the drive readout stay here.** Locations behind the readout opens the LOCATIONS tab's content as before (the INSTALL TO menu stays). |
| **LOCATIONS** | One card per listed content location and usable drive (see below). |
| **PATCHES** | Device patches from `catalog/patches.json` (docs/PATCHES.md). Add-ins stay in BROWSE's kind filter (the catalog already lists them). |
| **SETTINGS** | Theme (off the header), catalog mirror, channel, web page on/off, auto-check, pinned versions. |

Left out on purpose: a per-plugin compatibility page (the cards keep their badges), Files/ROMs (next phase), About.

### LOCATIONS
Data the manager already has (`probe_device`, `device.txt`): `loc[]`, `usable[]`, `uname[]`, `vdrv[]`. New: a `statvfs` per location, the
filesystem name and mount flags from `/proc/mounts`, a count and size of plugin folders, and the image-cache fill.
Per card: name, mount point, filesystem, total / used / free (bar), writable, exec, listed in `SynthContentLocations`, plugins on it
(count, size; tap for the list), verdict in words with the reason (same strings as the red banner), and the default marker.
Actions: **Make default** (the remembered install-to place), **Register with MPC** (add a writable exec drive to `SynthContentLocations`
through the same settings backup and rollback as an install), **Move plugins here** (3.10.1 VST2 Plugins migration, existing code), **Rescan**.
Footer: image-cache RAM-disk fill and the `MPC.settings` path with its backup count.
Register edits `MPC.settings`, so it is queued and applied with APPLY like everything else; nothing changes on a tap.

### PATCHES
Cards from `patches.json`: title, summary, author, licence, what it `modifies`, the `backup` path, `restarts_mpc`, `reversible`.
Per patch the device's state comes from the script's own `status` (`state=stock|patched|old-patch|unsupported`), not from the manager.
A patch whose `supports.mpc_md5` / `arch` does not match this device is greyed out with the reason and has no button.
Stages follow docs/PATCHES.md: (a) list + compatibility, (b) read-only `status`, (c) Apply / Undo. **(c) is gated on one real-device
apply, which the owner offered on their own unit (2026-11-07).**
Apply flow (stage c): tap APPLY PATCH, a summary (modifies, backup, restarts MPC), the typed confirmation replaced by a two-step on-screen
confirm like the restart prompt, then the manager runs the script **detached from MPC** (as installs already do via systemd-run / the
detached restart), because the script stops MPC and the manager lives inside it. Output goes to `manager.log`; after the restart the status
line reports the result, and UNDO is the same call with `uninstall`. One patch at a time, never part of the plugin queue or UPDATE ALL.
The script is downloaded and its sha256 checked **before** MPC is stopped; a patch pinned to this repo is also compared with `patch_check.py` rules.
**Built (2026-11-15, offline only):** a patch with `restarts_mpc` now gets APPLY / UNDO too (before, it had no button, though the pill said CAN APPLY:
a Discord report on the 16-pad patch). The first tap shows on the status line what the second does ("stops MPC and starts it again: save your
project first. Changes ..."), and the window for the second tap is 12 s instead of 6. The checked script goes to `<work>/patch-run.sh`, started
with `systemd-run` like `apply.sh`: `install|uninstall --confirmed` with a clean environment and a 300 s watchdog, then `status`, written to
`<work>/patch-result`; on the device it also starts `acvs` if the script left MPC stopped. The manager MPC loads next reports it once (claimed by
rename, like the apply result) and shows its card. Full output: `<work>/patch-<id>.log`. Test: `prestart` in `tests/drive.c` (`ONLY=pick`).
T6 on a device, 2026-11-15 (Live III, MPC OS 3.10.1, manager 1.3.0): APPLY of the 16-pad patch (detached restart, result shown after), reboot with Addin Restore 1.2.0 (one automatic restart, patch active) and UNDO by SSH passed; three bugs found and fixed (see HANDOFF 0c). The on-screen UNDO was repeated with the fixed script on 2026-11-16 (device) and passed, as did APPLY with the Addin Restore companion.
**`also_installs` (2026-11-15, offline only):** a patch can name patches that go on with it on one CPU (catalog key, docs/PATCHES.md in
mpc-vst-plugins). The first tap names them ("Also installs "MPC Add-Ins patch for 3.10" (keeps it after a reboot)"; titles are cut at
their first colon, since the status line holds 160 characters). On the second tap, before anything restarts, each is checked and
installed or updated (`install --confirmed`, they never restart MPC); if one fails, the main patch is not run and the status line says
why. UNDO leaves them. Used by the 16-pad patch on Gen2: Addin Restore 1.2.0 runs its `reapply` at every MPC start, so the patch survives
a reboot. `old-patch` (an older version of a patch) now offers APPLY, which updates it in place. The web card says what APPLY also
installs. Tests: `prestart` (companion updated first), `pcompfail` (it fails: no restart, nothing else changed), `webpatch` (`also`).

### SETTINGS
Persisted in the manager's work folder next to the theme file; every key has a default, a missing file changes nothing.

### Build notes
- Tabs: add `[tab LOCATIONS]` etc. to `layout.conf`; per-tab state is computed in `manager.c` like the existing parameters. Append new
  parameters to the end of `params.json` (and `params.lock`) so saved projects keep their mapping; check `params.lock` rules first.
- Shared state: locations and patches are read once per refresh by the worker thread; pages only display copies.
- Screen cost: each tab adds widgets. Bench on the Live III (`docs/BENCH.md`) before a release; the BROWSE page must not get slower.
- The web page (port 8790) gets the same pages later; the device screen is the first target.

### Milestones
| Step | Content | Exit test |
|---|---|---|
| T1 | Rename `PLUGINS` to BROWSE if MPC allows it without breaking saved projects; add an empty LOCATIONS tab | offline skin render; opens on the Live III |
| T2 | LOCATIONS read-only (cards, bars, verdicts, cache fill) | offline fake devices (`tests/devices`); Live III + Force |
| T3 | LOCATIONS actions (default, register, move, rescan) | fake-device tests incl. rollback; one real Register |
| T4 | SETTINGS | persists across a restart |
| T5 | PATCHES list + status (stages a, b) | offline; Live III shows `stock` for drum-pad |
| T6 | PATCHES apply / undo (stage c) | one apply and one undo on the owner's device, MPC restart agreed first |

## Q-Link browsing in 2.0.0; data wheel later (#11)
Built: `wsel` (whole number 0-1023, `nudge_pct` 10 so a wheel click is one step) is the highlighted card's position in the visible list; it rolls over the
pages, clamps to the list, and is ignored while the details, the keyboard, a dropdown, a card menu, the restart prompt or a prepare/restart owns the
input (`wheel_ok`). `wsel_open` (a trigger) opens the highlighted plugin's details like a tap on its card. The highlighted card is the card selection (the tile's
red outline, `card<r>_on`, polled every 10 ms; a frame drawn as a `when=` picture sat under the cards and never showed, Live III 2026-11-22; `hl1`..`hl5` stay as parameters); a touch on a card or thumbnail sets `wsel` too, the page buttons move it with the page, and a new tab/filter/sort clears it. The
parameters are appended after the old ones (`params.lock`); `hl*` are named outside the `r<N>_` pattern so `make_rows.py` leaves them alone.
On the PLUGINS page Q-Link 1 scrolls the cards (`wsel`, counted in half cards so two ticks move one card: one per tick felt touchy on a Live III) and Q-Link 2 the pages (`qpage`, two ticks per page; the selection goes to the page's first card). The skin numbers the first column for the Force's grid (slots 13, 9, 5, 1), so it is bound symmetrically (`wsel,qpage,qpage,wsel`): knob 1 is cards and knob 2 pages whichever end MPC counts from. Device (Live III, 2026-11-22, input trace): the Q-Links reach `wsel` one step per tick both ways and the selection follows. **The data wheel does not work yet:** MPC gives the wheel only to a control that was touched, and the 8x8 invisible `wheel` control cannot be; with the other controls not taking focus (`vst/skin_wheel.py`, kept so the wheel's push cannot press the last-touched button) it reaches nothing. Next: let the card itself carry `wsel` (Data handle) with its tap on a second handle, so tapping a card hands the wheel to the list. With no cards listed `wsel` keeps the value it was set to (an ordinary parameter, which the wrapper's host test needs). The wheel parameters are not automatable. Offline test: `wheel` (in `ONLY=regress`).
**Skin side (built, not seen on a device):** layout line `wheel ... key=wsel press=wsel_open` is a new kind in mpc-vst-plugins' `tools/shadow_skin.py` (branch `wheel-focus-11`): an 8 x 8 invisible control with hardware focus, `Data` = `wsel` (the wheel edits it), `Press` = `wsel_open`, and `Enter Pressed` -> `Toggle Switch` on `Press`. The Manager's skin builds with it (`TUI.json` checked); it needs that generator change merged first.
**Needs a device:** that MPC really gives the wheel focus to it at start, and sends the push.
Unknowns to check on a Live II/III: initial focus, touch/wheel switching, that the host nudges from the value `get_param("wsel")` returns,
and that a wheel turn is not also delivered twice. Second feature, not started: pressing the focused screenshot in the details opens a larger image.
Future (not started): filtering by the catalog's existing tags, for example hiding plugins that need the user's own files/ROMs (`requires_user_files`).

## The Manager in an MPC mode slot (2026-11-22, Live III device-tested; branch claude/pm-mode-page)
The Mode Slot addin (mpc-vst-plugins `tools/mpc_patch/modeslot`) turns MPC's unused mode 0x2090 into an "Open MPC" MENU
tile whose page an outside process draws: it shows `/run/openmpc-page/frame.png` and sends touches on
`/run/openmpc-page/input.sock` (`enter`, `size W H`, `down/drag/up X Y`, `leave`). On a Live III the page is the whole
screen, 1280×800. The background daemon serves that page (`src/page.c`, started by `page_start` in `src/daemon.c`;
`PM_PAGE=0` turns it off), so the Manager opens from MENU without loading the plugin.
- **What it draws.** The skin itself, as MPC would: `vst/gen_page.py` compiles every tab of the built skin and
  `params.json` into `openmpc_page.txt` (in each `Plugin Skins*` folder, made by `vst/build_themes.sh`), and the page
  draws its images, buttons and live value text from the daemon's engine. Text is Titillium Web (OFL), shipped in
  `bgserver/`; labels fit their box as a JUCE Label's do. Taps set parameters as MPC does (momentary "1" then "0",
  options by index).
- **The taller page.** The skin is 1280×628. With 62 px or more to spare (690 px and up) the page draws its own tab
  bar along the bottom (with less, only the first tab, PLUGINS, can be shown) (MPC's six 213 px slots), and the rest of the height goes to PLUGINS: one more card row per 84 px
  (copies of the last row on `r6_`/`card6_` parameters; the daemon's own engine instance is told `rows=6`, the plugin's
  stays at 5), the rest shared between the rows, the footer moved to the bottom, full-page pictures cut at the footer.
- **Offline check.** `tests/page_test.c` renders it: `PAGE_H=800 page_test <skin dir> <font dir> out.png [key=value ...]
  [tap=X,Y] [tab=N]`.
- **Still to do.** Pages that open from a card (the details) and the keyboard are drawn as the skin has them but
  are untested in the slot; the Q-Links and the data wheel do nothing there.

## The Plugin Manager app (an addin; 2026-11-23, device-tested on the Live III including a reboot)
The whole Manager without the plugin, for people who want it as a MENU mode rather than a track plugin: one addin,
`Plugin-Manager-App-<version>-mpc-aarch64.zip` (`modeslot/package_app.sh`, id `pm-app`, about 12 MB). It holds the mode slot
(`modeslot.so`), its own copy of the daemon (engine, web page on :8790, the slot's page), the skin as one tar, the fonts and
`pm-app-start.sh`.
- **Start.** MPC loads the addin at its start; the shim then runs `pm-app-start.sh` (detached). The script unpacks the skin
  into `/run/openmpc-pm-app` (once per boot, or after an update) and starts the daemon in the background-server unit
  (`openmpc-pm-daemon`). No device script, no signing.
- **One daemon.** The plugin's background server uses the same unit, port and work folder. The app wins: its script stops
  another daemon in the unit, the plugin (2.1.0 and later) does not heal or install its own while `/data/mpc-addins/pm-app`
  is there, and SETTINGS says the app runs the server. An older plugin with its server on would put its own daemon back when
  loaded.
- **Reboots.** Like every addin on MPC OS 3.10, it needs Addin Restore to load again after a reboot. The catalog can't yet
  make an addin install a patch (`also_installs` is between patches; addin `depends` names plugins and addins), so INSTALL.md
  says so. To do: let an addin's catalog entry install a patch first (engine + catalog), then list the app with Addin
  Restore as a dependency.
- **Catalog.** Listed in the add-in section as an alternative to the plugin; it conflicts with the Mode Slot addin (the same
  slot), which stays for other apps that want to draw the page.
- **Limits.** MPC OS 3.10.1 and 3.11.0 on Gen2, Gen1 MPC and Force (the shim has one firmware profile per build, found offline: modeslot/README.md);
  other builds are refused; on 3.11 and later the app then adds a launcher (below), on older ones it has no tile and its web page still works. One skin (light), so no theme switch.
- **Full screen on MPC OS 3.11.** 3.11 has an official way to a MENU tile, launchers, which needs no address profile. The app uses it on
  3.11 and later builds the mode slot has no profile for; where the slot is installed (3.10.1, 3.11.0) there is no launcher, so MENU has
  one tile. `modeslot.so` tells `pm-app-start.sh` which it is (`OMM_SLOT=installed` or `refused`), and the script adds the launcher or
  removes a leftover one at each start of MPC. Launchers are a beta enhancement: the user turns on Preferences > Enhancements > Enable
  Enhancements (VST2 plugins need that too). A launcher gets no screen while MPC runs and cannot ask before it starts, so the tile is
  named "Plugin Manager (save first)": pressing it stops MPC, which does not save. `pm-screen.sh` runs `openmpc-pm-splash --page`
  (`src/screen.c`) in the unit `openmpc-pm-screen`, whose ExecStopPost starts MPC again however it ends, a crash included. It speaks the
  mode slot page's protocol, so the daemon is the same on both. APPLY stops that unit first and starts MPC itself. The launcher stays
  over a reboot without Addin Restore; the web page comes back with the first press. Checked in the emulator (3.11.0, Gen1 and Gen2)
  and on a Key 37 (Gen1, 3.11.0); on Gen2 hardware `az0x-splash` has to let go of the display first, which is not tried yet.
- **Gen1 and Force.** The same app for 32-bit ARM (`package_app.sh ... armv7`): the 32-bit shim, the armv7 daemon and splash. The
  app runs in its own unit (`openmpc-pm-app`) and stops the plugin's server (`openmpc-pm-daemon`, a persistent unit on Gen1 and
  Force); the daemon exits by itself when its binary is removed (the uninstaller) or replaced (an update). Tested under qemu and in
  the compat emulator; not on a device yet.

## The native screen for 3.0 (2026-12-22; planned, step 2 started)

**Why.** 3.0 is the app only, so the VST skin's limits (fixed artwork and slots, a skin rebuild for each layout change, thumbnails baked in as a fixed list of ids that cost MPC memory at skin load and need a pack and a restart to update, rows cloned by the page host for a taller page) no longer have to bind the screen. The daemon draws the screen itself, as `splash.c` / `screen.c` already draw the first-run card and the full-screen Manager. The engine, its keys and the tests stay: the screen reads and sets the same keys the skin did. The site's device mode (above) stays the front end on a phone or computer; the MPC has no browser engine (checked on the Live III, 2026-12-22: only freetype), so the MPC screen cannot run the site's code. It matches the site in design and data, not in code.

**What it gives.** Chips that size to their text and wrap, like the site: styles (with counts) under a chosen kind, the most common tags under them, and a breadcrumb ("Effects > Distortion > tube  x") that clears with one tap; the STYLE menu stays as MORE for what does not fit. Lists scroll and rows fit the page height without cloning (the 6 rows on an 800 px page come from the height, not from copying the last row). Thumbnails are fetched when a row first shows, kept on the drive under the checksum the catalog gives, and drawn from there: a new plugin has its picture the first time it is browsed, with no pack, no skin rebuild and no restart; a changed picture is fetched again when its checksum changes; offline, pictures already seen stay and the rest show initials. No image decoder on the device is wanted: the catalog build publishes thumbnails in a plain pixel format (to be decided with the site: a raw RGB tile per plugin or one sheet), which also keeps downloaded files out of a decoder.

**Order.**
1. The drawing kit (`src/ui.h`: canvas, rounded boxes, text with ellipsis and wrapping, chips with wrapping layout and hit testing, raw-pixel blit) and its host test. *Started 2026-12-22.*
2. The catalog build's thumbnail format (site repo, a branch; nothing pushed without asking) and the daemon's thumbnail fetch and cache.
3. The kind pads, the chip rows and the breadcrumb on the DISCOVER screen, drawn natively beside the skin page (the skin page stays the default until this is checked on a device); then rows, the app page, MANAGE and the rest, one screen at a time.
4. Scrolling lists and a Recommended sort when the signals exist.
5. The skin page, and the thumbnail pack and its weekly check, retire when every screen is native (2.6.1 keeps them).

**Built 2026-12-22 (host tests only; nothing has run in an MPC):**
- `src/ui.h` (drawing kit) and `tests/ui_test.c`.
- **Tiles.** The site build (open-mpc/mpc-vst-plugins, branch `catalog/thumb-tiles`, one local commit, not pushed) writes `tiles/<id>.<s|l>.<hash>.pmt` and `tiles/index.json` ("PMT1", RGB565, 136x68 and 224x112, cropped 2:1; named by their bytes). About 68 KB a plugin, so roughly 40 MB more on the site for 600 plugins: **to be decided** (smaller large tile, or small only). `src/tiles.h` reads the index strictly (an unsafe id or a hash that is not 12 hex digits is skipped, anything malformed ends the read, at most 4000 ids), checks a tile (size and header, at most 512 each way), converts it, and keeps 48 converted tiles in memory. The engine (`manager.c` `tile_get`, a tile thread started by the daemon) fetches the index once an hour and a tile when the screen first asks for it, keeps it under `<internal drive>/.openmpcpm-cache/tiles` (the RAM disk when that is unusable; the oldest go over 64 MB), refuses a file over 512 KB or one that fails the check, and does not ask again for a failed one for 10 minutes. Tests: `tiles_test.c`, `tiles_engine_test.c` (fixture over file://). This also fixed a real race in `curl_load()` (two threads starting at once: the second saw "tried" with nothing loaded and gave up).
- **The DISCOVER screen.** `src/nview.h` (a snapshot of what the screen shows), `nview_fill()` in the engine, `src/native.h` (draws the shelf home and the list; hit areas out). Search and sort at the top; kind chips (All, Instruments, Effects, Addins, MIDI, Apps, with counts); style chips under a chosen kind (All styles first, then the engine's styles by count); tag chips (the commonest tags of what is listed, `tag_list()`); a breadcrumb with an x that clears kind, style, tag and search; rows as tall as the page lets them be (the renderer tells the engine how many fit, `rows`); paging, UPDATE ALL and APPLY in the footer; thumbnails from the tiles, initials until they arrive. New engine keys: `nv_kind<0-5>`, `style_set<N>`, `tag_set<N>`, `filters_clear`. `tests/native_test.c` (hand-made snapshot) and `tests/native_engine_test.c` (the real engine on the fixture catalog: pads, chips, tag toggle, apps, SHELVES, search).
- **Wiring.** `page.c` has a hook (`page_native`): the page thread asks it for a frame first and sends taps to it while it is the one drawing. `daemon.c` turns it on with `PM_NATIVE=1` (off by default until it has been seen on a device). It draws only the DISCOVER tab and only when the engine is in a plain browsing state (no keyboard, menu, details, prompt, apply running, app page); every other state and tab is the skin page. So search typing, card menus, the details view, the app page and MANAGE are still the skin's for now.
**Next, in order:** the details view and the app page, then MANAGE, then the keyboard and the menus, each native; scrolling; the Recommended sort. A skin build with the five pads and a first look on a device come before any of it ships.
**Decision (user, 2026-12-22): the 3.0 app is a launcher app for MPC OS 3.11 and newer only.** It is listed in the Catalog's launcher apps section; the add-in entry (`pm-app`, the 2.x app) is removed from the Catalog. Consequences, in order:
1. The Manager of 2.6 lets the user uninstall the 2.6 add-in version of the app (its `pm-app-remove.sh`, which takes the library out of the preload), then installs the launcher app the Akai way (a folder in `Launchers/`), instead of the add-in installer.
2. The mode-slot hook (`modeslot.c`, the per-firmware profiles, `page_host.c`, `arch_*`, the 3.10.1 and 3.11.0 paths) is not needed any more: what stays in the library is the display swap (`dispswap.c`) and the touch grab. With that the old name is wrong, so the library gets a new one, `openmpc-pm-shim.so` (next to `openmpc-pm-daemon`, `openmpc-pm-splash`), and nothing of the old name stays to be loaded twice: the 2.6 add-in is uninstalled first.
3. MPC OS 3.10.1 and older stay on the 2.6 line (VST and app). The Force is on 3.10.1 today, so the 3.0 app waits for its upgrade there.
Tried on both devices on 2026-12-22 with the current library and a hand-made heartbeat (Live III, MPC 3.11.0.12; Force, 3.10.1): the swap, the touch grab, the native DISCOVER screen and taps all worked; EXIT was seen to switch to MPC on the Live III only.
**Not decided.** The thumbnail format; whether the layout later comes from the site as data (not promised); touch only in the app (hardware buttons stay MPC's while the display swap shows the page).

## The web page as the catalog site's device mode (2026-12-20; phases 1 to 3 built offline, not on a device)

**Goal.** One front end. The catalog site (open-mpc/mpc-vst-plugins, `tools/catalog_proto/`, the main site from #1856) and this Manager's web page (`src/web_page.html`, served by `src/web.c` on :8790 and at `/openmpc/` through MPC Gateway) share one app, so a shelf, a filter, a card and a plugin page look and behave the same, and a change to the site reaches the MPC's page without a Manager release. "Device mode" is that app with the Manager's API behind its buttons: Install, Update and Remove queue changes, APPLY restarts MPC, and Installed and Updates pages show this MPC.

**What the page does today (to keep).** It is one 34 KB file embedded in the binary (`web_page.h`, built from `web_page.html`). The browser, not the MPC, reads the catalog: it fetches `catalog.json` and `catalog-closed.json` from the site (CORS works, the site is static), the community counts from the signals service, and the pictures; the MPC serves `api/state` and takes `POST api/…` (queue, apply, refresh, target, thumbs, enhancements, migrate, register, default, patch) with the `X-PM: 1` header. Works for me is a link out to the site with the plugin, version and device filled in, because the service takes reports only from the site's own pages. Also on the page: the ROM / user-files upload (`api/manifest`, `ls`, `file`, `delfile`), the closed-source warning, Locations, Patches (APPLY asks, one tap on the MPC's screen confirms), progress of an apply (`apply` in `/api/state`), light and dark.

### How the front end reaches the MPC's page

The device cannot be reached from an https page (an https page may not call `http://<mpc>:8790`), so the page must be served by the device itself and load the shared app from the site, not the other way round.

1. **Shell (in the Manager).** `GET /` (and `GET /next`) serves a small page (about 2 KB) that sets `window.PM_DEVICE = {api: <this page's own path>, model, version}` and loads `https://open-mpc.github.io/device/app.js`, `app.css` and `device.js` as ordinary cross-origin scripts and styles (no CORS needed for those), with `defer`. App code fetches its data (`browse.json`, `sheets/`, `img/`) from the same site base: `app.js` gets one constant, `BASE` (empty on the site, the site's address in device mode), in front of every relative fetch and image. No `<base href>` (it would break the `#` routes).
2. **A contract, not a copy.** The site publishes `device/device.json` = `{"api": 1, "app": "<build id>"}`. The shell asks it first; `api` is the number of the device API this Manager speaks (`/api/state` shape and the POST verbs below). Same number: load the live files. Different or unreachable: show the **built-in page**, which is today's `web_page.html` kept as is. So a Manager older than the site, no internet in the browser, or a broken site build all leave a working page, and the site can change freely as long as it keeps `api` honest. Bump `api` only when `/api/state` or a POST verb changes incompatibly; the site must keep supporting the previous number for one release of the Manager.
3. **Trust.** The loaded script can drive the MPC (queue installs, APPLY, patches, file writes), so the site becomes part of the Manager's trust base. It already is for what is installed: the catalog names every download and its sha256, and addins and patches run as root. Writes still need the `X-PM: 1` header and no foreign origin, which a third-party site cannot send; patches that restart MPC still need the tap on the MPC's screen; closed-source installs keep the warning. Not adding a pin of the app files: that would defeat "no release needed", and the review bar for `catalog_proto/` is the catalog's. Decision for the owner below.
4. **Not in device mode.** Sign-in, likes, Works for me, follows and the feed. The service accepts them only from the site's own pages, so on the MPC's page these controls are replaced by one link, "Open on the catalog site" (Works for me keeps its prefilled link, as today). Bookmarks and developer follows are browser-only on the site and, being per origin, would be a separate set on the device's address: hidden in device mode until a shared account store exists.

### What device mode adds to the app (`device.js`, loaded only when `PM_DEVICE` is set)

- **A device adapter.** Polls `api/state` (2 s while busy or applying, 15 s otherwise, as the page does) and joins it to the browse index by plugin id (`state.plugins[].id` is the catalog id). Cards and plugin pages get the Manager's state: Install, Update (installed to latest), Remove, Queued with Cancel, Installed version, "no download for this MPC" (not listed, as on the screen).
- **Replaces the download menu** (the Gen1 / Gen2 / MPC Sample picker) with Install, since the Manager knows its own device; the device toggles in the top bar are preset from `model` and locked. Closed-source entries show the warning before the first install press (the screen's flow: `cwarn`).
- **A "This MPC" group in the sidebar:** Installed, Updates (count badge, first when anything waits), Queue and APPLY (a bar that stays visible while anything is queued; second call restarts MPC as today, then the apply progress from `state.apply`), Locations, Patches, Settings (theme, thumbnails, Enhancements, background server). The last three are ports of the existing pages; the ROM / user-files panel moves into the plugin page of a plugin that has `user_files`.
- **Offline.** If the browser has no internet the shell cannot load the site and the built-in page runs on the catalog the Manager cached (`api/state` already lists every plugin the MPC can use), as now.

### What changes in the Manager

- `src/web.c`: `GET /` serves the shell; `GET /classic` serves the built-in page; everything else stays. `api` version in `/api/state` (`"device_api": 1`).
- A new web test: the shell, the fallback when `device.json` is unreachable or has another `api`.
- Docs: README (Web page section), HANDOFF.

### What changes on the site (mpc-vst-plugins)

- `catalog_browse.py` also writes `device/` (the app, css, `device.js`, `device.json`) from the same sources, so there is one copy of `app.js`; `BASE` for the data URLs.
- `tools/catalog_proto/device_browser_test.py`: Playwright against a fake Manager (a few lines of Python serving `api/state` and the POST verbs from recorded fixtures) for every state: not installed, installed, update available, queued, applying, failed, no download for this MPC, closed source, offline.

### Phases (each ships alone)

1. **Contract and shell**: `device.json`, the shell, the fallback; the loaded app shows the catalog read-only with installed marks from `api/state`. Nothing can be changed from it yet.
2. **Install, Update, Remove, queue and APPLY** with the apply progress and the closed-source warning. After this the built-in page is no longer the default.
3. **Installed, Updates, Locations, Patches, Settings** and the user-files panel.
4. **MPC screen**: shelf home, collections as folders, developer filter and Recommended sort (the next bullets of the plan; they read the same browse index).
   Two site behaviours come with the sorts (OpenMPC PR review, 2026-12-21): **spread developers**, at most two plugins in a row from one developer on Newest, Updated and Recommended (the site's `spread()` in `tools/catalog_proto/app.js`; off for Name and Developer), and **batch tiles**, one tile ("GreasyCratez added 14") for a developer's plugins added on the same day, opening their developer list like the site's New This Week drops. Without them one batch fills the first three pages of Newest at 5 rows a page (98 of 633 entries are one developer's).
   **Shelf home (agreed from a mockup, 2026-12-21).** The first DISCOVER screen: kind pads (Instruments, Effects, MIDI, Addins, Apps; the coloured count is small), then New this week and Picks, three tiles per row. Both rows hold only plugins that are not installed on this MPC (an installed plugin lives in MANAGE); a batch tile counts its not-installed plugins and goes when none are left. Picks are the featured entries, else the best evidence (tested, Works for me). A kind pad, or a batch tile, opens the normal list with that filter; the filter row appears then.

### Tests and what is not yet verified

Offline first: the web tests (`ONLY=web`), the fake-Manager browser test, a screenshot per state at 1280 and 390 px. Device: the Live III and a Force, MPC OS 3.10.1 and 3.11, with the Manager on a track and as the background server; check APPLY with the page open, the page after a restart, the fallback with Wi-Fi off in the browser, and the page through MPC Gateway at `/openmpc/` (relative `api/` paths must keep working there). Phase 1 (2026-12-20, offline): `/next` shell, `/classic`, `device_api` and `arch` in `/api/state` (`tests/run.sh` section `web`, run natively because the container has no Docker daemon), and the site side with a fake-Manager browser test (`tools/catalog_proto/device_browser_test.py` in mpc-vst-plugins: layout loads, installed and update marks, locked devices, the three fallbacks). Nothing has run on a device.

### Phase 2 (2026-12-20, offline)

`GET /` is now the shell (`/next` still answers the same); `/classic` is the built-in page. In device mode the plugin page offers Install, Update, Remove and "Queued: cancel" (POST `api/queue` with `X-PM: 1`, same-origin, so it also works through MPC Gateway at `/openmpc/`); a closed-source install shows the same warning first and sends `accept=closed`, and declining queues nothing. A bar at the bottom shows "N changes queued" with Apply, then "Ready. MPC will restart to apply." with "Restart MPC and apply" (confirm: save your project), then the step while apply.sh runs (from `state.apply`), and the "MPC is restarting" or "not answering" text while the page cannot reach the MPC; it keeps polling and reconnects by itself. The device API number stays 1 (no verb changed). Checked with `device_browser_test.py` against a fake Manager (install, cancel, apply twice, the step, closed source) and the `web` section of `tests/run.sh`. Not checked: a real apply on a Live III and a Force with the page open, the page after the restart, and through the gateway. Still on the built-in page: Installed, Updates, Locations, Patches, Settings and the ROM / user-files panel (phase 3).

### Phase 3 (2026-12-20, offline)

A "This MPC" group at the top of the site's sidebar: Installed, Updates (with Update all), Locations (Make default, Register), Patches (Check, Ask to apply or undo; the tap on the MPC screen still confirms, and the restart warning shows), Settings (drive, Enhancements, the move to VST2 Plugins, thumbnails, Sync). A plugin page with `files` in `/api/state` gets "Your files": the rules come from `api/manifest`, a file is checked in the browser (size, header, name, signature, version) and only a file that passes is sent (`PUT api/file`, `X-PM`), deletes ask first; this is the built-in page's code, ported. The sign-in button is replaced by a Works for me link to the site with the plugin, version and device filled in (the service takes reports only from the site's own pages). Checked with the fake-Manager browser test (every page, the posts each button sends, a refused and an accepted file) and screenshots at 1280 px. Not checked: any of it on a device; 390 px; the background-server and catalog-mirror settings are not in `/api/state`, so they stay on the MPC's own SETTINGS and `/classic` has no row for them either.

### Decisions for the owner

1. **Live site files or a snapshot in the release?** Recommended: live with the built-in page as the fallback (above). The alternative, shipping a snapshot of the app in each Manager release, gives a pinned and reviewable page but means the MPC's page lags the site until people update the Manager.
2. **Hide per-browser features (bookmarks, developer follows) in device mode?** Recommended: yes for now.
3. **Keep `/classic` (the built-in page) permanently** as the fallback, even after phase 3? Recommended: yes; it is small and it is the page that works with no internet.

## Manage and Discover tabs, and where sound packs and controller scripts go (proposal, 2026-12-20; nothing built on the MPC screen)

**Split BROWSE into two tabs.** Today BROWSE holds Discover, Installed and Updates behind one filter row. The tabs become **DISCOVER** (the catalog: shelves, styles, collections, search, filters, sorts) and **MANAGE** (what is on this MPC: Updates first, then Installed, and the queue and APPLY), beside LOCATIONS, PATCHES, SETTINGS and ABOUT. The web page already has this split (sidebar groups "Manage" and "Discover", 2026-12-20, offline, `device_browser_test.py`); the screen follows it so both say the same words.
- MANAGE opens on Updates when anything waits, else Installed. Its tab shows a count (the number of updates), and the APPLY bar and the queue count stay visible on both tabs, so pending work is never hidden by being on the other side.
- DISCOVER keeps the status line and the drive readout; the shelf home (Picks, New this week, kinds) is its first screen.
- Cost: one more `[tab]` in `vst/layout.conf` (screen cost, bench on the Live III first, section 11 "Build notes"), and the BROWSE page's filter row loses the Installed / Updates choices.

**Sound packs and controller scripts: not in PATCHES.** PATCHES is for changes to MPC itself (scripts that rewrite or replace system files, each confirmed by a tap on the screen). Sound packs and controller scripts are catalog content that people browse, compare and update like plugins, so they belong in the same two places as plugins:
- **DISCOVER**: Sounds and Controllers shelves (the site's planned shelves; content plan). Filters are the shelf's own: Sounds by Drum kits / Loops / Patterns / Arps / Chords / Plugin presets, Controllers by maker. Entries "need" things, as the plan says: a preset pack for a plugin shows "needs <plugin>" with one tap to add it.
- **MANAGE**: Installed gets a kind filter (All, Instruments, Effects, MIDI, Addins, Sounds, Controllers), already in the web page's Installed page with the kinds that exist today; Updates covers every kind.
- **PATCHES keeps what it has.** What it does contribute is machinery to reuse: the on-screen tap confirmation and the restart warning. A kind that can run code (controller scripts, trust tier "code") or restart MPC (arps and progressions need a restart) uses the same confirmation step and the same trust-tier text before the install queues; content-only kinds (drum kits, loops) do not. Launchers and device patches stay "root".

**What the Manager has to learn, per kind** (so the UI above has something to call): where it installs (an expansion folder, the controller-scripts folder), whether it needs a setting on (Unverified Controller Scripts), whether it needs a restart, how it is removed without touching the user's own files, and the trust tier shown before install. Each is one entry in a kind table in the engine, beside the plugin and addin rules, and `/api/state` carries the kind, tier and needs per row (additive; the device API number stays 1 until a verb changes). Nothing is built; the content-types plan owns the formats and the decisions on them.

**Open questions:** whether the Manage tab on the screen should also hold Locations (drives) since both are "this MPC"; whether controller scripts want their own screen tab when they have more than a handful of entries.

### The MANAGE tab on the MPC screen: what the code allows, and the plan (2026-12-20; read from `vst/layout.conf`, `vst/make_rows.py`, `vst/params.json`; not built, not tried on a device)

**What is there.** The PLUGINS tab has a three-way switch, param `tab` = DISCOVER / INSTALLED / UPDATES (update count badge on the third), the filters (kind, sort, source) and five generated rows (`make_rows.py`: `card1..5` lists and about 20 `r<N>_*` params each). The engine filters one list by `m->tab` (`manager.c` near line 3892). LOCATIONS, SETTINGS, PATCHES and ABOUT are separate `[tab X]` pages with their own widgets.

**Constraints that shape the plan.**
- Saved projects and skins bind parameters by index (`params.lock`; `vst/shots.py` only renames options in place). So the `tab` options cannot be removed, reordered or merged. New parameters go at the end.
- A `[tab X]` page is a separate set of widgets. Whether two tabs may bind the same keys (`card1`, `r1_*`) is not known from the code and is the first thing to find out on a device; if they may not, a MANAGE tab needs its own copy of the five rows and their params (about 100 new parameters, appended), which is the expensive version.
- Every tab's widgets cost screen time (section 11, Build notes): bench the Live III before a release.

**Plan, in order.**
1. **Spike (a test build, not a release).** Add `[tab MANAGE]` that reuses the PLUGINS rows' keys and shows only installed plugins (the `tab` param forced to INSTALLED/UPDATES by the engine while that tab is up). Build it as a separate test zip. Question for the device: does the skin load, do the rows draw and respond in both tabs, does switching tabs keep the queue and the scroll position. If yes, MANAGE is cheap. If no, step 2 is the copied rows.
2. **MANAGE content.** Updates first (with an Update all button on the page), then Installed, with the kind filter; the queue count and APPLY stay on both tabs. DISCOVER (the old PLUGINS, renamed in place) loses the INSTALLED / UPDATES choices from its switch; the engine keeps the three `tab` values so old projects still load (INSTALLED and UPDATES open the MANAGE tab). The bottom tab shows the update count.
3. **Tests offline:** `tests/screen_test.c` and `page_test.c` for the engine side (which rows MANAGE lists, the badge, Update all queueing every update, the old `tab` values), then `ONLY=pick` / `ONLY=theme`.
4. **Bench and device:** the checks below.

**Probe (2026-12-20, device-verified on a Live III, MPC OS 3.11.0): the engine can tell which tab is up.** A test build logged every read MPC made. MPC polls every parameter's value all the time (about 4000 reads a second), so values show nothing. But each time a tab opens it asks for the parameter *names* of that tab's Q-Link parameters only: `loc*` on LOCATIONS, `pat*` on PATCHES, `wsel` and `qpage` on PLUGINS (its `qlinks` line), and none while a tab just stays up. So MANAGE can share the rows of PLUGINS and only needs its own `qlinks` line with two new parameters (say `mwsel`, `mqpage`), marked `dynamic_name` so the wrapper already asks the engine for `<key>_name`: the engine takes that as "this tab is up". No wrapper change and no copied rows. To check when it is built: the order of name requests when the plugin's screen first opens or MPC re-lists every name, and the Force.

### Device checks (nothing below has been run; this session has no MPC attached)

Device mode (the web page), on a Live III and a Force, MPC OS 3.10.1 and 3.11, Manager on a track and as the background server:
1. Open `http://<mpc>:8790/` from a phone and a computer: the site's layout loads (needs the site's `device/` live), "Manage" group shows the right update count.
2. Install, update and remove one plugin; Apply twice (prepare, then restart); the step text shows while MPC is stopped; the page reconnects.
3. A closed-source install: the warning, decline queues nothing, accept installs.
4. Upload a ROM to a plugin that has user files, a wrong one is refused in the browser.
5. Locations: Make default and Register; Patches: Check, Ask to apply (the tap on the screen confirms).
6. The same page through MPC Gateway at `/openmpc/`.
7. Browser with no internet (Wi-Fi without a route out): `/` falls back to the built-in page; `/classic` always works.
8. After an apply, the page shows the new installed versions without a reload.
For the screen: the spike above (step 1 of the plan) first.


### Device results (2026-12-20, device-verified on a Live III, MPC OS 3.11.0, Manager built from this branch as 2.5.4, aarch64)

Test setup: the Manager `.so` from `vst/build.sh` replaced the installed one in `VST2 Plugins/` and was loaded on a plugin track. The shell's site address pointed at a copy of the built site served from a computer on the same network (a local edit of `src/web_shell.html`, not committed). Only the browser fetches the site; the MPC itself did not need to reach it. The page was driven with headless Chromium on a computer. A phone was not tried. The addin app (pm-app) shares port 8790 and starts again at every MPC start, so its daemon had to be stopped after each restart for the plugin's page to answer.

Device checks:
1. **Passed.** `/` loads the site's layout; the Manage group showed 35 updates, the same as the MPC's own screen (Installed 79).
2. **Install and Update passed; Remove passed via `api/queue` only.** Fatstack was installed and 6W6 updated from the page; Apply once (prepare, "Ready. MPC will restart to apply.") and again (confirm dialog), then the bar showed "Working…" and "MPC is restarting to apply. This page reconnects by itself…". Both changes were applied. **Not seen:** the per-step text ("step 1 of 2") while MPC was stopped; the page was only polled every 2 s and showed the restart text. Remove was queued with `POST api/queue?do=remove` and applied; the Remove button on the page was not pressed.
3. **Passed.** Closed-source warning shows; declining sends nothing; accepting sends `accept=closed`; Cancel empties the queue.
4. **Refusal passed, accept not tried.** A wrong file is refused in the browser with the reason and nothing is sent. Accepting a right file was not tried (it writes into the user's plugin folder). A 1000-byte `SR-JV80-99_x.bin` was refused with the *rom1* rule (32768 bytes). That is expected: JV-880 takes expansion boards through a second file box (`jv880-roms/roms/expansions`), and in the first box the message comes from the first rule with that extension.
5. **Partly.** Locations lists the drives correctly. Patches: Check posts and the page shows the result, but the first patch (`drum-pad-layout`) answered "the script could not be fetched": its pinned raw URL returns 404 (catalog data, not device mode; the MPC has internet). Cause: `catalog/patches.json` in mpc-vst-plugins pins commit `92de9741`, which is not on GitHub. The same script (same sha256) is at commit `e9dfb06c` on main. Make default, Register and Ask to apply were not pressed.
6. **Passed through the gateway; the `/openmpc/` path was checked without it.** The installed pm-app (2.5.1) declares no web path, so the gateway serves the Manager on a port of its own (18790), behind the same login. Through it (SSH tunnel, default login) device mode loaded, a plugin was queued and cancelled, and with the site blocked the page fell back to `/classic`. `/openmpc/` was checked directly on port 8790: `api/` paths stayed relative and queue and cancel worked. Not tried: `/openmpc/` through the gateway (needs a pm-app with `ADDIN_WEB_PATH`), and Apply through the gateway. The site was served from `http://localhost`, which an HTTPS page may load.
7. **Passed.** With the site blocked, `/` went to `/classic`; `/classic` loads with all its content.
8. **Passed.** A plugin page left open across the restart reconnected by itself and showed Installed 1.3.2, Updates 34 (was 35) and Installed 80 (was 79) with no reload. The server that answered after the restart was pm-app's daemon (2.5.1), not the plugin's page, so this shows the page's reconnect and refresh, not the new Manager's own page after a restart.

Force (2026-12-20, MPC OS 3.10.1, armv7, the daemon of this branch (numbered 3.0.0 then, 2.6.0 now) run from `/tmp` in place of pm-app's, MPC not restarted): device mode loaded with its Manage group (Installed 64, Updates 36), a plugin was queued and cancelled, and `/classic` loaded. The site files were a local copy answered by the test browser, as the merged site had not deployed yet. Apply was not pressed.

MANAGE tab spike (test build only, reverted): `[tab MANAGE]` was added after `[tab PLUGINS]` with the whole PLUGINS body copied unchanged (same keys, `qlinks "MANAGE" = wsel,qpage,qpage,wsel`); no engine change, no new parameters. The skin built (TUI.json 24.8 MB against 19.2 MB), and the build took far longer (about 15 minutes).
- **The skin loads** and MPC lists six tabs: PLUGINS, MANAGE, LOCATIONS, SETTINGS, PATCHES, ABOUT.
- **Two tabs may bind the same keys.** Rows draw in both tabs and respond in both: Install and Update queued from either tab, the DISCOVER / INSTALLED switch, and the page arrows work in both.
- **State is shared, not copied.** The `tab` switch, the page and the queue are the same in both tabs. The queue (+Frodhes, then 8W8) was intact after every tab switch, and page 3 of 76 was still page 3 after PLUGINS to MANAGE. Choosing INSTALLED in MANAGE also showed INSTALLED in PLUGINS.
- **Consequence for the plan:** the cheap version of MANAGE works (no copied rows, no 100 new parameters). Because the state is shared, a MANAGE tab does not by itself show only installed plugins: the engine must force `tab` to INSTALLED / UPDATES when MANAGE is selected, and back when PLUGINS is. That needs the engine to know which skin tab is up; not tried.
- **Not measured:** screen cost (the bench on the Live III), the scroll position of a long list within a page (only the page number was checked), the other tabs after the change beyond opening them, a project saved and reloaded with the new skin.

Two things seen on the device that are not about device mode: adding a Plugin track (which defaults to JV-880) froze the screen capture twice (MPC was alive and idle; the screen showed the Add track dialog for minutes; restarting MPC cleared it). It happened with the original skin as well as the spike skin, and not on the first try, so it is probably not the Manager; not investigated. And in the plugin list the Manager is under its manufacturer group (OpenMPC), collapsed by default.

## 3.0 roadmap: the app over MPC, and how it gets tested and installed (2026-12-21, nothing built yet)

**Decided 2026-12-22 (user): 2.6.1 is the last Plugin Manager VST. From 3.0 the Manager is the app only.** The VST line (2.6.x) gets fixes, no new features, no VST 3.0. The skin work on `feature/manage-tab` (kind pads, STYLE menu, per-developer New tiles, MANAGE/DISCOVER tabs, committed as 786ce09 and earlier) is not released as a VST: the branch stays parked as the basis for the app. The engine parts (kinds, styles, New tiles, Picks, sorts, the tests in tests/drive.c and run.sh) carry over unchanged; the screen drawing is redone for the app (`page.c`).

1. **The app over a running MPC.** Force Shadow's display swap ported to Gen2: a launcher tile writes an "open" file, a small
   in-MPC shim swaps the primary plane's frame and takes touch, the daemon draws (`page.c`). Live III probe (2026-12-21): MPC
   makes atomic commits from one thread, ~8/s idle, flipping two 800x1280 XR24 dumb buffers on plane 34 (CRTC 82, connector 84):
   the same model as the Force.
2. **Screen orientation per model.** The shim draws through one transform chosen from the live plane and connector (size,
   `rotation` property), never from a fixed table, so the MPC XL's different panel rotation is handled by data. Offline tests
   render a test card through every orientation; each model is then checked once on hardware.
3. **Emulator coverage (mpc-compat-tests, QEngine).** Machines today: Gen1 (MPC One, MPC X) 3.9.1 to 3.11, Gen2 3.10 to 3.11,
   MPC Sample. They can test the install flow, the launcher tile, start-up safety and that a failed shim leaves MPC running.
   They cannot test the display swap as on hardware: QEngine reports panel rotation as zero and preloads its own `ioctl` shim
   (`drmatomic`) for virtio-gpu. To add: Force and XL machines if QEngine gains them, and a scenario that loads our shim beside
   `drmatomic`. Rotation and the real panel stay hardware checks.
4. **Install guide and helper on the website**: update both for 3.0 (the app, the launcher tile, the one MPC restart for the
   add-in, the 3.11 Enhancements switch).
5. **USB stick installer (3.11).** When the app is ready: a 3.11 option on the site that makes a USB stick which installs the
   app directly (the stick's launcher or autorun runs the installer; no SSH, no plugin first).

### The display swap shim, and how the app gets it installed (2026-12-22)

**The shim** is `shim/src/dispswap.c`, built into `openmpc-pm-shim.so`, the app's add-in `.so` that the add-in installer already puts in MPC's `LD_PRELOAD`. So installing the app enables it; there is no second thing to install. It needs no per-build profile: it hooks `ioctl()` and works on the DRM atomic commit MPC already makes (verified shape on a Live III, 2026-12-21: one thread, plane 34, two 800x1280 XR24 buffers). While the app touches `<dir>/open` (a heartbeat, fresh for 3 s) it swaps the primary plane's FB_ID for its own buffer for the length of the call and puts MPC's value back; the daemon's `frame.png` is drawn into that buffer through the panel rotation (`src/pmframe.h`, the same mapping as `splash.c` and `screen.c`). A modeset commit is never touched; a stale heartbeat or any setup failure leaves MPC exactly as it was.

**What the launcher can and cannot do.** A launcher is the tile and the entry point: Akai's docs say it "gets no UI inside MPC and no API to MPC", and MPC runs its script in a process of its own. So the launcher starts our app program (the daemon and the page) and writes the heartbeat. It cannot put the shim into a running MPC: a library is only loaded into MPC when MPC starts, through `LD_PRELOAD`. That is why the shim travels in the add-in `.so` (the library was called `openmpc-pm-shim.so` in 2.x, a name from the mode-slot proof of concept; from 3.0 it is `openmpc-pm-shim.so`, with no mode-slot code left in it) and needs one MPC restart, once. (A second route, injecting the library into the running MPC from the launcher script with ptrace, would need no restart. It is fragile, cannot be unloaded and a fault takes MPC down with it, so it is not planned. Worth revisiting only if the one restart proves a real obstacle.)

**Install, first run (user, 2026-12-22):** the manual route is to copy the app into a `Launchers/` folder, as for any launcher app. The first time its tile is run, no shim is loaded (the script checks MPC's `LD_PRELOAD` / maps for `openmpc-pm-shim.so`), so it does what the app already does: it stops MPC and shows the full-screen page (`screen.c`). The first page is a splash that asks for OK to install the display add-in. On OK it (1) runs the add-in installer (`install.sh -y`: puts the library in the preload), (2) **on Gen2, installs the Addin Restore patch if it is not already installed** (the same patch the Manager applies when it installs the app; without it the preload is lost at the next reboot and the app is gone until the installer is run again), checking first and skipping if present, then (3) restarts MPC and says so. From then on the tile finds the shim loaded and opens the page over the running MPC. If the shim is missing or refuses (an unexpected firmware, `OMM_DISABLE`), the tile falls back to the full-screen mode, which always works. Declining leaves everything as it was and the full-screen app still runs.

**Not supported by Akai.** The SDK (`features/code/launchers/docs/launching.md`) says a launcher gets "no window, screen area or input from MPC" and "cannot draw on the screen or change what MPC shows while MPC is running"; what it may do is stop MPC (`systemctl stop acvs`) and run another program in its place, with the screen and controls then free. Nothing there says how that program takes the display or touch; `screen.c` does it itself. So the full-screen mode (MPC stopped) is the one pattern the SDK describes, and it stays as the permanent fallback. The display swap shim is outside the SDK, like force-shadow and the mode-slot work: it can stop working with any MPC update and Akai gives no guarantee. It is an optional extra, never something the app depends on, and anything told to users should say so.

**Built (2026-12-22, offline only):** `dispswap.c` (setup on the first commit, swap and restore, the draw thread, the touch thread with EVIOCGRAB, an EXIT button of its own in the corner `screen.c` uses, `<dir>/swap` holding MPC's pid once it is set up, a `__ioctl_time64` alias on 32-bit ARM), `pmframe.h` / `pmtouch.h` (shared with `screen.c`), linked into `openmpc-pm-shim.so` and `openmpc-pm-shim-armv7.so` by `shim/build.sh` (its qemu test: silent in a program that is not MPC, with OMM_DISABLE and OMM_NO_APP, and it starts `pm-app-start.sh` once in MPC). `pm-screen.sh`: if `<dir>/swap` names the running MPC it does not stop MPC and a unit (`openmpc-pm-swap`) keeps `<dir>/open` fresh once a second until EXIT removes it; otherwise the full-screen mode as before; on the first full-screen run (the add-in not in acvs's preload, `install.sh` in the folder, no NOT NOW since the boot) `openmpc-pm-splash --ask` shows an OK / NOT NOW card, OK runs `install.sh -y -n`, on a Gen2 also the Addin Restore script (shipped in the Gen2 app zip, pinned by `addin-restore.sha256` taken from `patches.json` at packaging time, installed only when its `status` is `stock` or `old-patch`), and the run ends so MPC starts again with the add-in. Tests (host, `tests/run.sh`): `dispswap_test`, `swap_script_test.sh`, `first_run_script_test.sh`. **EXIT** is the way out of the shown page: lifting a finger on the shim's EXIT button removes `<dir>/open`, the shim lets go of the touchscreen and MPC's picture comes back; if the heartbeat stops (the unit dies) the page also goes within 3 seconds. Hardware buttons are MPC's and are not taken. **Not built / not run:** anything in a real MPC (the shim has never been loaded by MPC; nothing is known yet about whether EVIOCGRAB works against MPC's own hold of the Live III touchscreen), the qemu test that loads the shim beside the emulator's own `ioctl` shim (`drmatomic`), the Force (armv7) build in a real MPC, a "show page" entry that works when the daemon is not yet running on the first tile press (pm-app-start.sh starts it, untested with the swap path), and the 3.10.1 tile path with the shim (the old MENU tile is unchanged and does not use it).

**First device test (ask first):** on the Live III with the add-in preload backed up: load the shim with a forced heartbeat and a test `frame.png`, confirm the page shows and MPC's picture comes back when the heartbeat stops, then confirm a normal MPC restart with the shim loaded behaves as before. A crash in MPC from the shim can switch off Enhancements, so the shim stays off until that test.

**Done 2026-12-22: the library is now the shim only.** `modeslot/` became `shim/`; the mode-slot sources (`modeslot.c`, `page_host.c`, the per-firmware profiles and arch files, hooks, their tests and tools, the stand-alone Mode Slot add-in packaging) are removed from this branch (they stay in the history, and the Mode Slot add-in lives in mpc-vst-plugins `tools/mpc_patch/modeslot`). `openmpc-pm-shim.so` does two things: the display swap and the touch grab, and running `pm-app-start.sh` (OMM_SLOT=refused) when MPC starts, so the daemon and the web page are up with MPC. **Still to do for the launcher-only app:** the Catalog entry (a launcher apps section; remove the `pm-app` add-in entry), the 2.6 Manager's uninstall of the 2.x app and install of the launcher app, and where the app's files live (see "Not decided"). Installing this package over a 2.x app would load both libraries: the 2.x app must be uninstalled first.

**Built 2026-12-22 (host tests; the Gen2 zip was packed here; nothing of this layout has run on a device): the launcher app and its install.**
- **The app folder** (`shim/package_launcher.sh`, one zip for every CPU, `Plugin-Manager-Launcher-<version>-mpc.zip`, one folder `plugin-manager/`; since 2026-12-25 the Gen2 daemon, splash and `addin/` are at its top, the 32-bit ones in `armv7/`, and the scripts pick by `uname -m`, because a catalog entry pins one download): `launcher.json` (`file32` and `file64` both `pm-screen.sh`), `button.png`, `pm-screen.sh` (the tile's program), `pm-app-start.sh`, `uninstall.sh`, the daemon, the splash, the skin, the fonts, on a Gen2 the pinned Addin Restore script, and `addin/`: the display shim `openmpc-pm-shim.so`, its stub `pm-shim-start.sh`, `pm-app-remove.sh` and the shared add-in installer (add-in id `pm-shim`, installed to `/data/mpc-addins/pm-shim`).
- **State is outside the app folder**, in `/data/mpc-addins/pm-shim`: `theme`, `thumbs/` and `app.dir` (the app folder's path, written by `pm-app-start.sh` and by the first run). So an update that replaces the folder loses nothing. The shim runs the stub at each MPC start; the stub starts the app from the folder `app.dir` names (nothing if it is gone), so the web page on port 8790 is up whenever MPC is. The tile (`pm-screen.sh`) works as before: the display swap if the shim is loaded, else the full-screen mode with the first-run card.
- **Install from the Apps shelf** (engine, `manager.c` `do_tool`): the catalog entry of kind `tool` (catalog branch `catalog/launcher-tools`, local) is downloaded, checked against its sha256, its file names are read before anything is unpacked (one folder, the catalog's, with a `launcher.json`; nothing absolute or `..`), unpacked beside the target and swapped in (the old folder is put back on failure), into `<drive>/Launchers/<folder>` of the drive the Manager installs to. UPDATE when the marker `.pm-installed` is older than the catalog's version; REMOVE is the INSTALLED button tapped twice within 6 seconds, which runs the folder's `uninstall.sh` first. Only https URLs; `tests/tools_engine_test.c` covers install, update, remove, a zip that climbs out, the wrong folder, a wrong sha256 and plain http.
- **Not built yet:** the catalog entry itself (needs a release to pin), the 2.x add-in conflict check (the 2.x app is a catalog add-in, which the Manager can already remove from the Addins list; installing the launcher app should refuse while it is there), enforcing `min_os`, a skin build with the Apps rows' state button seen on screen, and the controller scripts shelf.

**Device test of the Apps and Controllers shelves (Live III, MPC OS 3.11.0.12, 2026-12-22; a test daemon built with file:// fixtures, run as a transient unit; the shim path and the real catalog not involved):**
- Controller script: INSTALL put `PmInstallTest/` (`.ini`, `.lua`, `.pm-installed`) in `/nvme/MPC Documents/Devices`, the button became INSTALLED, the status named UNVERIFIED CONTROLLER SCRIPTS; two taps removed it. Launcher app: INSTALL put `pm-install-test/` in `/nvme/Launchers`; MPC listed it on page 3 of the Mode menu next to Engine DJ, Force Link and Melodee without a restart; two taps ran its `uninstall.sh` and removed it. An entry with min_os 9.9 lost its INSTALL button. Everything was removed again; the normal daemon unit was restarted with the app's start script.
- Two bugs the device found, both fixed: (1) launcher apps went to `/data/Launchers` (the plugin install drive), not `/nvme/Launchers`, where MPC looks and where the existing launchers are: the root is now the internal drive (first of /nvme, /sdcard, /data/UserData holding MPC Documents, Force Documents or Launchers); (2) the MPC OS version is not a folder in /usr/share/Akai: it is the first line of `/usr/share/Akai/SME0/VERSION` (Live III `3.11.0.12`, Force `3.10.1.12`), so `min_os` was not enforced until that was read. On the Force it now reads 3.10.1.12, so a 3.11 entry shows no INSTALL there.
- Not tested: the Force (needs 3.11), a real catalog entry, the release zip as a launcher, the page shown through the real launcher heartbeat.

## The data wheel and the hardware buttons in 3.0 (2026-12-24; host tests only, not yet tried on a device)

- **Wheel:** a highlight goes from card to card (the home's pads and shelves, the grid, the list) and the page follows it; a press opens the
  card, BACK returns to the same place, a touch takes the highlight away. On pages without cards (a plugin's page) the wheel scrolls.
- **Mode buttons:** a button that changes MPC's screen closes the Manager, and MPC still gets the press. The notes differ by model: the table
  is `src/pmbuttons.h`, made by `tools/gen_pmbuttons.py` from the maps in Akai's MPC SDK, chosen by `/proc/device-tree/model`. An unknown
  model has MENU and MAIN only.
- **Without the display add-in** (the Manager drawn with MPC stopped) there is no wheel: touch only.
- **MANAGE** lists installed launcher apps and controller scripts beside the plugins; UPDATE ALL takes them too (not the Manager itself,
  which restarts when it updates: its own card does that).

## Filters, larger text and speed on the 3.0 screens (2026-12-24; host tests, and timed on a Key 37 outside MPC, then opened through MPC on it)

- **Filters** are a sheet of their own (FILTERS in the header): sort, type, style, tag, developer, source and letter on the left, the options of the
  chosen one on the right. The button at the bottom says how many plugins match; CANCEL puts back what was chosen before.
- **Developer** is a filter, and a plugin's page has "All N by X". The browsing lists show at most two plugins in a row by one developer (not in
  A to Z, and not while searching).
- **Sizes** are for a 7 inch panel: body text 28 px, nothing under 24 px, buttons 64 px or higher (the `FS_` and `NAT_` values in `src/native.h`).
- **Scroll buttons** at the right of every page that scrolls: top, a page up, a row up, a row down, a page down, bottom (`nat_ends`).
- **A touch shows at once.** What the finger is on is tinted on the frame that is already up, before the tap is worked out (`n_press`). It goes when
  the finger scrolls. A touch that hit nothing shows nothing, so a missed button and a slow one look different.
- **The frame goes through shared memory** (`frame.raw`, `src/pmframe.h`), not a PNG written and read for each frame. The daemon marks the 64 x 16 cells
  that changed and wakes the shim, which copies only those. The shim says it can read it (`size W H raw`). An older shim, and the full-screen mode,
  still get `frame.png`, so the app and the add-in can be updated in either order.
- **Drawing:** letters and round corners are worked out once and kept, boxes are filled by the line. The skin's values are not asked for while a
  native screen shows.
- **32-bit build:** NEON is on. Every Gen1 MPC and the Force is an RK3288, and Akai's own MPC program there already needs NEON with VFPv4.

Timed on a Key 37 (the slowest kind we support), from the touch message to the pixels in a display buffer:

| | before | after |
| --- | --- | --- |
| a tap's result | 94 to 212 ms | 23 to 39 ms |
| the pressed look | none | 9 to 13 ms |
| scrolling | 5 to 6 frames a second | 42 to 46 |
| drawing a page | 77 ms | 10 ms |
| standing still | 58% of a core | 0.5% |

**Opening over an idle MPC (Key 37, 2026-12-24).** The shim only put the page on the panel inside MPC's own commits, and an MPC with nothing to redraw
makes none, so the page sometimes did not open while touch was already taken. The shim now changes the plane's FB_ID itself when the page opens and
when it closes (`ds_sync`), in turn with MPC's commits. `pm-app-start.sh` also took a skin file dated ahead of the clock for a new one at every open, and
restarted the daemon each time. In five opens on the Key 37 the page was up within a second in four. The first, 14 seconds after MPC started, took longer
and is not explained yet.

## Home tiles and grid/list (2026-12-25, beta feedback)

A home tile has, beside the picture, its title and whose it is; under both, its counts in one row, then the date and tags. A tile is
372 by 176 (400 by 222 before), so three show whole beside the scroll buttons; the NEW badge sits on the picture. The status bar is the
grey of the website's sidebar on every page. GRID and LIST are one pill with the chosen half filled.
