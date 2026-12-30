# Handoff: Open MPC Plugin Manager G2 (2026-10-29)

**State:** 3.0.5 is out; see the first section below. Older sections are history.

## 2026-12-30: 3.0.5 is released, tested on an MPC Live III (3.11.0.12)
- **Released:** `plugin-manager-app-v3.0.5` (PR #130), marked Latest. Catalog: mpc-vst-plugins#2287.
- **Report:** MPC on 3.11, Gen2 (user photos). Locations said "Can't install here" for a `noexec` flash drive, with no MAKE DEFAULT, although
  the drive menu (INSTALL TO) offers it: installs go to `<drive>/VST2 Plugins`, not to its `Synths` folder.
- **Fix:** a `Synths` row whose drive is an install target reads "Ready  ·  installs go to VST2 Plugins" and has MAKE DEFAULT (`loc_fill`).
- **Seen:** on a vfat USB stick the row and MAKE DEFAULT; a plugin installed there loaded and played; an internal install still works;
  `uninstall.sh`, first-run card, reinstall, About 3.0.5.
- **MPC does drop `noexec`**, only in its own mount namespace and when it loads a plugin from the drive: read `/proc/<MPC pid>/mountinfo`,
  `/proc/mounts` over SSH keeps showing `noexec`. The comment in `manager.c` that calls this unseen on a device is out of date.
- **A drive inserted while the Manager runs** shows on Locations only after RESCAN.
- **Not tried:** an SD card, a reboot with the stick in, reopening a saved project that uses a plugin on the stick, Force and Gen1.
- **Tests (offline):** fake device `loc-vst2-noexec`; MAKE DEFAULT check in section `vst2`.

## 2026-12-29: 3.0.4 is released, tested on a Force and an MPC Live III (both 3.11.0.12)
- **Released:** `plugin-manager-app-v3.0.4`, marked Latest. Catalog: mpc-vst-plugins#2227.
- **Seen on both:** About 3.0.4; Step Lock and DupeTrack under Addins, not Controllers; Step Lock installs (asks first), shows under Manage and
  removes; `uninstall.sh`, the first-run card and reinstall. The card's OK was sent as a touch event over SSH.
- **Step Lock:** a lock was written with a step held and the value dragged on screen. No physical Q-Link turn, and playback was not listened to.
- **Not seen:** the phone web page in a browser (only `/api/state`); Gen1 MPCs.
- **Komplete Kontrol M32** is under Controllers on the Force, not listed on the Live III: `catalog-devices.json` offers only its armv7 zip,
  though the 1.5.1 release has an aarch64 one. A catalog fix, not a Manager one.
- **Force:** "Move 11 to VST2 Plugins" comes back after each APPLY and copies nothing (also on 3.0.3).
- **Force viewed through MPC's screen mirroring:** the first-run card does not show there, because MPC is stopped.

## 2026-12-27: controller scripts with a helper (merged, not released)
- Controller scripts that come with a program or a native library (`"layout": "devices"`, mpc-vst-plugins#2118) are on the Controllers shelf:
  installed, updated and removed. DESIGN.md, "Controller scripts with a helper". Host tests: section `devaddins`. Not run on a device or in the emulator.
- `TOOLS_REF` moved to a mpc-vst-plugins commit with `tools/release_devices.py`, which the fixture packages its test scripts with.
- The section is a file of its own, `tests/devaddins.sh`: the script in `tests/run.sh` is one argument of `docker run`, which Linux limits to
  128 KB, and it is close to that.

## 2026-12-28: 3.0.4, scripts that map no controller are under Addins
- As on the catalog site (mpc-vst-plugins#2189): `"controller": false` helpers and `"kind": "script"` Lua scripts. DESIGN.md, "Controller scripts with
  a helper". Host tests only; no device run yet. Notes: `docs/RELEASE_NOTES_3.0.4.md`.

## 2026-12-28: 3.0.3
- **In it:** controller scripts with a helper (#121), local zips seen without REFRESH (#125). Notes: `docs/RELEASE_NOTES_3.0.3.md`.
- **Force:** 3.0.2 installed through the 2.6.0 Manager and opened from the mode menu (3.11.0.12). That APPLY also moves old plugins to
  `VST2 Plugins`. The old Manager's red OTHER DEVICE label is a device patch.
- #2163 (site pictures) is fixed (mpc-vst-plugins#2172).

## 2026-12-27: 3.0.2 is released
- **Released:** `plugin-manager-app-v3.0.2`, marked Latest (PR #120). Listed on the site (mpc-vst-plugins#2146). Notes: `docs/RELEASE_NOTES_3.0.2.md`.
- **In it:** several Styles, Tags and Developers at once in the filters; downloads, likes and Works for me on Apps and Controllers; the page
  closes when something else restarts MPC.
- **Behind it:** the signals service takes apps and controller scripts (`open-mpc.github.io/worker`, deployed 2026-12-27); the site counts
  their downloads (mpc-vst-plugins#2141) and makes their thumbnails (#2143). No controller script has a picture yet.
- **Tested:** 15 host test sections; each change on a Live III (3.11.0.12) from local builds; the maintainer reports the release tested. Not
  run on a Force or Gen1 MPC.
- **Open:** the site's 2026-12-27 build lost 304 pictures to a busy GitHub server (mpc-vst-plugins#2163); Manager thumbnails come from the
  same build.

## 2026-12-26: 3.0.1
- USB stick / SD card install fixed (`pm-screen.sh` copies the app to `/data/openmpc-pm-app`), 2048 installed plugins, filter screen as pill rows,
  new closed-source warning. On a Live III: the USB fault was reproduced with 3.0.0 and the fixed build opened from the same stick, and the filter
  screen was tried. Not run on a Gen1 MPC or a Force on 3.11 (one Force user reports a blank screen; open).

## 2026-12-26: 3.0.0 is released
- **Released:** `plugin-manager-app-v3.0.0`, marked Latest (PR #112 merged). 2.6.1 is the last 2.x, for MPC OS 3.10.1 and earlier. The 3.0 betas
  are deleted (their tags remain).
- **Catalog and site** (mpc-vst-plugins#2086, #2089, #2103): the app is listed, `pm-app` is "Plugin Manager 3", and the Install page, Manager
  page, install guide, FAQ and READMEs are on 3.0. The 2.x manual is the README at tag `plugin-manager-g2-v2.6.1`.
- **Emulator tests:** mpc-compat-tests#16 merged.
- **Tested:** Live III (3.11.0.12) and the emulator for both generations. Not real Gen1 hardware or a Force on 3.11.
- **Publishing:** pushes, merges, releases and device installs each need the owner's go-ahead.

## 2026-12-25: 3.0.0-beta.2 (history)
**State:** `feature/manage-tab` at `5c2eb5a` and pushed, PR #112 still a draft. Pre-release `plugin-manager-app-v3.0.0-beta.2`: zips from a dry run of the release
workflow (run 51705215521), renamed. It still calls itself 3.0.0. New since beta.1: jacob-sabella's screen work (PR #118), three-across home tiles, grey status
bar, and a fix so that a folder copied over by hand also brings its display add-in.

**Tested:** all 15 host test sections; Gen2 emulator on `5c2eb5a`; installed on the Live III, home page opened and looked right, the add-in refresh seen to work.
**Not tested:** Gen1 and Force on hardware; data wheel, plugin update, phone web page and reboot with this build.

**Gen1 emulator:** passed on `51382e9`, then failed four times (three on `5c2eb5a`, one with `51382e9`'s start scripts): SSH to the guest drops for a moment, or the
catalog reload takes over 60 s. The guest journal shows no crash or memory shortage. Gen1 has no emulator result for `5c2eb5a`.

**Fixed after beta.2, not released:** DISCOVER and MANAGE keep their own filters and search (a DISCOVER filter used to narrow MANAGE); cards with the
CLOSED tag no longer repeat "Closed source"; README screens redrawn from the current pages (public catalog, a fake MPC in a container).

**Gen1 emulator since:** three passes in a row on the fixed code, with a longer ssh connect timeout and logged retries in mpc-compat-tests
(branch `app3-scenarios`). Gen2 emulator not rerun on the fixed code.

**One zip (after beta.2):** the catalog pins one download per app, so the app is now one zip: Gen2 files at the top of `plugin-manager/`, Gen1 and Force
ones in `armv7/`, picked by `uname -m` in the launcher scripts.

**From the 2.x Manager:** it reads add-ins but not apps, so 3.0 is offered there as the add-in **`pm-app`**, "Plugin Manager 3" (the id of the 2.x
"Plugin Manager App" add-in: who has that sees UPDATE, everyone else INSTALL). It is the display add-in with the whole app folder packed in it;
the shim's stub unpacks it into `<content drive>/Launchers/` at MPC's next start and installs Addin Restore on a Gen2. Its `install.sh` refuses
MPC OS older than 3.11 and takes out the 2.x add-in (and the 3.0 beta's `pm-shim`) first (`shim/addin/replace-old.sh`, `shim/patch_installer.py`).
The zips keep the old names, `Plugin-Manager-App-<ver>-mpc-<arch>.zip`. The catalog entry is `catalog/plugins/pm-app.json`, renamed.

**Device test, 2026-12-26 (Live III, 3.11.0.12), local builds of this code:** the add-in route (install as 2.x calls it, the app unpacked, Addin
Restore, a plugin installed and removed, still there after a reboot), uninstall, then the single zip copied into Launchers with the first run. Gen1
and Force: emulator only (the Force is on 3.10.1; its add-in refusal was checked on a PC). A CI release zip is a new build: check it opens on a device.

**Before 3.0.0:** the catalog entry (`docs/catalog-entry-3.0.0.draft.json`; it needs the zip's sha256 and a device report for that zip: first run,
normal use, uninstall), the site pages (mpc-vst-plugins branch `site/pm-3-release`, local), release notes (`docs/RELEASE_NOTES_3.0.0.md`).

## 2026-12-24: 3.0.0-beta.1 is out for testers; what remains (this section replaces the older "Next" and "Open" lists)
**State:** `feature/manage-tab` pushed (`7c885f9`), PR #112 still a draft, CI passing. Pre-release `plugin-manager-app-v3.0.0-beta.1` (both zips; install steps in its
notes). 2.6.1 is still "Latest". New since 2026-12-23: the data wheel moves a highlight and a press opens the card; MANAGE has Apps and Controllers; they can be
removed with an update waiting; a mode-button table per model; audit fixes. Host tests and both emulators pass. **Nothing in the beta has run on a device.**

**1. Prove it on hardware**
- Live III: the SD card install as in the beta notes, first run (OK and NOT NOW), wheel and press, MAIN / MENU, install / update / remove, the search keyboard and
  questions, light and dark, uninstall, a reboot with Addin Restore.
- Gen1 and Force on MPC OS 3.11 (testers; our Force is on 3.10.1): wheel press note, model names, uninstall (failed once on the Gen1 emulator, output not kept).

**Hardware, 2026-12-24:** beta.1 installed by hand on the Live III (folder swapped, add-in installed with `install.sh -y -n`, MPC restarted). The user tested it
by hand, including updating 20 plugins: all good. Not reported separately: first run from the SD card, uninstall, a reboot, Gen1 and Force.
Site pages for 3.0 are live (mpc-vst-plugins #2004).

**2. Tester feedback and issues**
- #116 download stalls, #99 install fails on One G2: check they are gone in 3.0. #75, #64, #5: check whether they carry over. #11 data wheel: answer at release.
- #114 RAM use per plugin: after 3.0.

**3. Before the final 3.0.0**
- Check the move from 2.x: remove the 2.x app, install 3.0, plugins and settings still there.
- The beta calls itself 3.0.0: decide whether the final needs another number so beta testers are offered it.
- Catalog entry for the app (zip, sha256, device report, root and port 8790 flags, `conflicts: ["pm-app"]`, min OS 3.11); remove the `pm-app` add-in entry. Self-update can only be tried once this exists.
- README (still describes the 2.x add-in install), release notes, site install page.
- Check the workflow's TOOLS_REF, run it, check the zips, publish, merge PR #112.

**Waiting on others or on the user:** site pages for the 3.0 beta (branch site/pm-3-0 in mpc-vst-plugins, local); controller script PRs to their authors; GreasyCratez message;
promo video (needs a free device, and a re-shoot with the wheel); cleanup of old backups on both devices.

## 2026-12-23: the 3.0 screens are all native; thumbnails published (branch feature/manage-tab, draft PR #112)
- Every screen is drawn by the daemon (src/native.h): DISCOVER (scrolling home with the site's shelves, grid or list), MANAGE (Installed / Updates), details, SETTINGS, ABOUT (under SETTINGS), LOCATIONS, PATCHES, the search keyboard, the restart and closed-source questions, the download. The skin pages remain as the fallback for menus.
- Website colours; light and dark switch at once. Touch scroll and swipe, data wheel (the shim keeps it from MPC), mode buttons (Live III) close the Manager, EXIT is a tab.
- Installed detection: escaped names in MPC's plugin list, manifest uid / name for hand-copied plugins.
- Self-update: pm-self-update.sh in the new launcher folder copies a changed add-in and restarts the daemon. Not tried on a device (needs a catalog entry).
- Tests: `tests/run_parallel.sh` (about 5 min, 8 cores) before a commit; `ONLY=quick tests/run.sh` (half a minute) while iterating.
- Thumbnail tiles: mpc-vst-plugins #1988 merged (the site build writes tiles/). Check https://open-mpc.github.io/tiles/index.json.
- Seen on the Live III (through the daemon's frame): home, MANAGE, SETTINGS, ABOUT. NOT tried there: install, update, remove through the new screens; the keyboard and questions.
- Before release: version 3.0.0, the app's catalog entry (zip, sha256, device report, `conflicts: ["pm-app"]`), the 2.x upgrade, armv7 package and a Force on MPC OS 3.11. Release is held until then.
- Related: issue #116 (2.6.1 downloads look stalled: the mode slot stops repainting after 3 s without a new frame); replied, no 2.6.2 for now.

## 2026-12-22 (late): the 3.0 app is a launcher app; native screen; Apps and Controllers shelves (branch feature/manage-tab, draft PR #112, pushed to `cfe878e`)
This section replaces the "Git" and "Next" lists of the 2026-12-21 section below, which are out of date. Full detail: DESIGN.md (the newest sections).

**Decided:** 3.0+ is the app only, **MPC OS 3.11+ and the launcher method only**; the display shim is `openmpc-pm-shim.so` (no mode-slot code left; `modeslot/` is `shim/`); the 2.6 add-in app is removed first (the catalog entry for the new app will list `install.conflicts: ["pm-app"]`, and the Manager refuses while that add-in is installed). Memory notes: pm-3-0-launcher-only, pm-controllers-311-only.

**Built (host tests, `MPC_VST=/home/sam/mpc-vst-plugins bash tests/run.sh` exits 0):**
- Native DISCOVER screen drawn by the daemon over the running MPC through the shim (`PM_NATIVE=1`; src/native.h, nview.h, ui.h, tiles.h); kind pads and chips for All, Instruments, Effects, MIDI, Addins, Apps, Controllers. Details view, MANAGE, keyboard, scrolling, Recommended sort are not done there yet.
- Launcher app package: `shim/package_launcher.sh` builds `Plugin-Manager-Launcher-<ver>-mpc-<arch>.zip` (one folder: launcher.json, button.png, the daemon, `pm-screen.sh`, `uninstall.sh`, and `addin/` with the shim installed as add-in `pm-shim` in `/data/mpc-addins/pm-shim`, state kept there). Only the aarch64 zip has been built.
- Apps and Controllers shelves in the engine (`manager.c`: `shelf_load`, `do_tool`, `tool_root`, `mpc_os`): INSTALL / UPDATE / REMOVE (second tap within 6 s) for catalog entries of `kind: "tool"` (device_apps.json) and for controller scripts (controllers.json), zip names checked before unpacking, sha256, atomic swap, `.pm-installed` marker, `install.conflicts`, `min_os` against `/usr/share/Akai/SME0/VERSION`. Tests: `tests/tools_engine_test.c`.

**Device-tested on the Live III (3.11.0.12) with fixtures and a test daemon:** install, list in MPC (Mode menu page 3), remove for a launcher app and a controller script; min_os hides INSTALL. Two bugs found and fixed there (see DESIGN.md). **Not tested:** the Force (it is on 3.10.1.12; needs the 3.11 upgrade), the real catalog, the release zip run as a launcher, the first run through the real launcher heartbeat, the armv7 zip.

**Site and catalog (open-mpc/mpc-vst-plugins):** PR #1925 (`catalog/controllers`): the Controllers section (`catalog/controllers.json`, checker, spec, the live site shelf, `tools/package_controller.py`), launcher apps (`kind: "tool"`), `docs/ADDING_TO_THE_CATALOG.md` and the `catalog-add-entry` skill. `catalog/launcher-tools` is pushed too (contained in #1925). `catalog/thumb-tiles` (tiles, about 40 MB) is pushed and not published to the live site. `catalog/pin-checksums` (jhirn) is uncommitted in /home/sam/mpc-site-feedback; ask first. No real entries exist yet.
**Controller script PRs (sent 2026-12-22, awaiting their authors):** open-mpc/mpc-controllers #20 (README); fuzboxz/mpc-launchpad-pro-mk3 #6, mpc-launchcontrolxl-mk3 #2, mpc-launchpad-mini-mk3 #1 (an unsigned 3.11 package script and release workflow; forks under the user's account). A catalog entry needs the author's release, a real 3.11 device report and the author's agreement.

**Open:** the catalog entry and release for the Plugin Manager launcher app itself (real zip, sha256, device report, reviewed flags: root and network port 8790; remove the `pm-app` add-in entry at release); armv7 launcher zip and a Force test after its 3.11 upgrade; the old skin has no Controllers pad (retire it); native details page and MANAGE; publish the tiles on the site (ask); jhirn pin-checksums reply; PR #1923 "10 new plugins per developer per week" placeholder; cleanup list (old dirs, backups, drmprobe, worktrees, `/nvme/pm-pre-shim-backup-20261222` on the Live III, `/data/pm-pre-shim-backup-20261222` on the Force) awaits sign-off. Both devices still run the earlier build named `modeslot.so`; the renamed shim and the launcher zip have not been installed on either.
Rules: ask before pushing, publishing, merging or deploying to a device; the user approves each one.

## 2026-12-21: DISCOVER shelf home, 3.0 direction (branch feature/manage-tab, draft PR #112)
**Git:** pushed to `f57139c`. Local, not pushed: `b404c7f` (What's new wrap, unbuilt), `65193ed` (DESIGN shelf note), `292c5b4`
(shelf engine). Uncommitted: the shelf layout (`vst/make_shelf.py`, images, params 549, `src/manager.c`, `tests/drive.c`) and
DESIGN.md "3.0 roadmap". Ask before committing to main or pushing.

**Shelf home (DISCOVER):** kind pads, New this week (batch tiles, pager), Picks, SHELVES back; only plugins not installed.
Live III, build #7: pads, tiles (initials and screenshots), PICKS label, batch tile -> developer list, detail and BACK all
right. Bug left: the New pager arrows stayed over lists; fixed (`hn_more`/`hn_less` "hide"), `exfat-sd` test passes, build #8
running (`b-shelf8.log` in the session scratchpad). Not checked: dark theme, INSTALL from a Pick, full `tests/run.sh`, the Force.
Skin rules learned: arts draw under all readouts/buttons; a readout's plate bakes from arts with its own `when=`; hidden list
rows' plates cover arts (use a button picture for labels over them); a picture costs ~506 components.

**Next (in order):**
1. Build #8 on the Live III: arrows gone over lists and detail.
2. Kind pads x6: Instruments, Effects, MIDI (role midi), Addins, Apps (MPC device apps only, site `device_apps.json`, e.g.
   Live OS; no computer apps; info + link first, install later), Controllers (hidden while empty; first ones from
   `mpc-controllers`). Plus a STYLE menu per kind (catalog `style`, counts, "All" first, a clearable chip). One skin build.
3. Recommended sort + likes / Works-for-me counts (public counts file, fallback downloads; 3+ reports replace the tested badge).
4. Full `tests/run.sh`, commit, ask to push; Force armv7 build and install (ask).

**3.0 direction (decided 2026-12-22):** 2.6.1 is the last Plugin Manager VST; 3.0 and later are the app only, drawn over a running MPC (Force Shadow's display swap). The VST line gets fixes only. `feature/manage-tab` (draft PR #112, local commit 786ce09, unpushed) is parked as the basis for the app: its engine work carries over, its skin work does not ship as a VST. Live III probe 2026-12-21 fits the model; see DESIGN.md "3.0 roadmap" (rotation per model incl. XL, emulator limits, website install guide/helper, 3.11 USB stick installer). The 3.0.0 release hold (memory pm-3-0-release-hold) now means the app.

**Live III state:** build #7 installed (`.so` d262d07a, light theme); previous in `.old` and `openmpc_pm_g2.so.prev`;
`/nvme/pm-pre-shelf-backup`; probe log and drop-in backup in `/data/mpc-addins/drmprobe/` (probe out of the preload list,
gone at the next MPC restart). Clean up after sign-off (ask).

### 2.6.1 (fixes only; worktree /home/sam/pm-fix261, branch fix/addin-lib-261, PR #111)

In 2.6.1: (1) addin updates use the newer installer library when the release carries an older one (#111, done); (2) the always-on server (daemon) refreshes by itself when what is installed changes behind it (an APPLY from the plugin on a track, an MPC restart): `watch_stamp` + the idle 5 s look in `worker()`, test `watchstate` in the `web` section of tests/run.sh (done, uncommitted); version bumped to 2.6.1 in src/manager.c (uncommitted).
Not in 2.6.1, for 3.0: the shared queue between the daemon and the plugin, removals without a download (changes what installs put in the folder), the DISCOVER shelf, kind pads, STYLE menu, New tile per developer, everything on feature/manage-tab. Port the daemon refresh fix to feature/manage-tab (same worker loop) after 2.6.1.
Release steps (nothing outward done yet): full tests/run.sh; commit; push (updates #111); merge #111; run the two workflows (plugin-manager.yml, plugin-manager-app.yml) as a dry run, then for real (they make draft releases); catalog entries in mpc-vst-plugins for the new versions; device check (Live III app and plugin, Force); publish the drafts; announce.

### 2.6.1 release state (2026-12-22)

#111 merged (admin) as 9dca54c; both workflows run (dry_run off): drafts plugin-manager-g2-v2.6.1 and plugin-manager-app-v2.6.1 exist, unpublished, zips checked to say 2.6.1. The rescan fix was checked on the Live III and the Force by swapping only the 2.6.1 daemon into /data/mpc-addins/pm-app (backups: openmpc-pm-daemon.bak-260 on each; service restarted, MPC not): touching the state file made the daemon log "the installed state changed outside: refreshing" within about 20 s. NOT device-tested: the full app installer, the plugin on a track, the addin-lib fix.
Decision (user, 2026-12-22): no 3.9.1 stick and no pin changes for 2.6.x (2.6.0 had none either; g2-stick-v2.5.4 stays). So tools/pm_release.py is not run; publishing is `gh release edit <tag> --draft=false` for the two drafts. After publishing, dispatch thumbs.yml so thumbs-pack.json/.zip are attached to 2.6.1 (until then the Manager logs "no index for 2.6.1").

### Status, 2026-12-21 late (overnight run)

- 2.6.1: committed and pushed to fix/addin-lib-261 (dca8ae6, PR #111, title and text updated); full tests/run.sh passed offline (exit 0). NOT merged, no workflow run, nothing published: each needs the user's go-ahead. Device check of the rescan fix still to do (needs the 2.6.1 daemon binary: the workflow's dry-run artifact).
- feature/manage-tab (uncommitted): rescan fix ported (version left at 2.6.0); New this week is one tile per developer for the week (home_new; tile text "latest <day>" for a batch); kind_of / role midi / stylef / style_* fields; four kind pads (Instruments, Effects, MIDI, Addins; engine kinds 1, 2, 4, 3); KIND menu has a MIDI row; STYLE chip left of the search (style_show) and a two-column STYLE menu (style_hl r1..r16); shelf test passes offline. Skin build #9 started (log scratchpad/b-shelf9.log). Apps pad deferred (needs device_apps.json read by the engine and an info-only detail page).
- Site: PR #1904 merged (New This Week per developer, detail page, app cards); #1898, #1899 merged.

### Open jobs added 2026-12-21 (evening)

- **Signals for apps (the "signals job").** Works for me and likes for Apps (device apps), Companion Apps and later Controller scripts. The community service (Worker, its own org repo with secrets, `GET /api/counts` and the POSTs) rejects any id that is not in `catalog.json` / `catalog-closed.json`, so it must first accept app ids: proposed `app-<id>` (companion, apps.json), `sys-<id>` (device apps, device_apps.json) and later `ctl-<id>`, checked against those files' ids. Then: site `APP_SIGNALS = true` in `tools/catalog_proto/app.js` (PR #1904 leaves it off), counts and buttons on the app cards and a detail page; the Manager's Apps pad and detail show the same counts. Not started in the service.
- **Manager: New this week per developer.** The site's New This Week is now one tile per developer for the whole week (PR #1904); the Manager's `home_new` still makes one tile per developer per day. Change it to match, then fix `tests/drive.c` and the skin text ("N plugins from M developers").
- **Web page background program** (`openmpc-pm-app`): rescan after APPLY / an MPC restart (its list stayed stale today); one shared queue between the program and the open plugin.
- **Removals without a download:** save `uninstall.sh` and the helpers into the plugin's folder at install (as addins do), so REMOVE needs no network (`prepare()`, manager.c).
- **Kind pads and STYLE menu:** engine and tests done (kind_of, role midi, stylef, style_* fields, params appended); still to do: Apps pad from `device_apps.json`, the skin (six pads, KIND menu rows 5-6, STYLE chip and menu), one skin build, then device check.

## 2026-12-13: 2.4.0, free closed-source plugins and the MPC X / XL update screen (offline only)
Built and tested offline (`ONLY=closed`); 2.4.0 is a draft until the device checks pass. The catalog part is merged
(mpc-vst-plugins #1563); there are no closed entries yet. Design: DESIGN.md 6b, "Free closed-source plugins".
**Device check (3.10.1: an MPC and a Force):** see the badge, press INSTALL and see the warning, CANCEL (nothing queued), install,
update, remove.

## Where things live
- Code and docs: `tools/plugin_manager_g2/`. `README.md`: features, how to use, credits (poloq first). `DESIGN.md`: the design and the evidence behind it.
- Identity: release tag `plugin-manager-g2-v<version>`; assets `Plugin-Manager-G2-<version>-mpc-armv7.zip` and `-mpc-aarch64.zip`; catalog id
  `plugin-manager-g2` (registry entry `catalog/plugins/plugin-manager-g2.json`, `asset_pattern Plugin-Manager-G2-*-mpc-armv7.zip`, the aarch64 sibling is found by
  name); plugin name "Plugin Manager" (until 1.0.x "Plugin Manager G2"), manufacturer OpenMPC, VST uid `OMG2`, folder `OpenMPC - VST - Plugin Manager`.
- `tested.json` (repo root): one record per version and device. Each new release resets Verified until it is tested again.

## What it does (device-tested)
Browse the catalog and install, update and remove plugins on the MPC; checks every package first and puts the plugin folder and `MPC.settings` back if an install
fails; local zips; REGISTER for folders MPC does not list; light and dark theme; install history; pruning to the newest 10 `MPC.settings.bak-*`; the install
location confirmed on the restart prompt is remembered (device-tested on a Force); the manager empties MPC's skin image cache on every apply and warns at 85%
(device-tested on a Live III); one big skin with 162 thumbnails for both generations.

## How to release (about 15 minutes of CI)
1. Run `plugin-manager-g2.yml` (version, `dry_run` false): a **draft** with both zips. Start with `dry_run` true if the workflow changed.
2. Write the note as the release body. **Publishing posts to the project's Discord automatically** (`discord-release.yml`: the first 1800 characters of the body,
   and a role ping if the repo variable is set).
3. Publish, then dispatch `catalog.yml`.
4. After checking the zips on devices, add `tested.json` records in a PR. (That file is outside the catalog workflow's path filter, so such a PR has no checks.)

## Open items
0-rot. 2026-12-12 (in 2.4.0): **update screen upside down on MPC X / XL** (user report). Those mount the panel the other way (rotation 90, not 270); `src/splash.c` now reads the device tree and draws them 270 on its direct-display route. Offline only (tests/run.sh `splash`). To check on an X and an XL: run any install and look at the screen. If an XL on 3.10.1 is still upside down, note the line in `apply.log`: "drawing through az0x-splash" means Akai's splash drew it and the cause is there, not in our rotation.
0g. 2026-11-23 (2.1.0, branch `claude/pm-mode-page`, draft PR #52; docs in open-mpc/mpc-vst-plugins draft PR #1116): **the Manager as an MPC mode.** `modeslot/` (moved here from mpc-vst-plugins) turns MPC's unused mode 0x2090 into a "Plugin Manager" MENU tile (Open MPC logo + "OpenMPC" strip) whose full-screen page (1280×800 on a Live III) the daemon draws from the skin (`src/page.c`, `vst/gen_page.py`: every tab, own tab bar, six card rows, details growing). Two ways: plugin + Mode Slot addin (`modeslot/package.sh`), or the **Plugin Manager app** (`modeslot/package_app.sh`, addin id `pm-app`: shim + its own daemon + skin tar + `pm-app-start.sh`; the app takes over the background-server unit, the plugin then leaves its server alone). DESIGN.md: "The Manager in an MPC mode slot", "The Plugin Manager app". **Device (Live III, 3.10.1):** zip path from scratch, the app, reboot with Addin Restore: passed. Not yet on the device: the app's update screen during APPLY (`32b23fa`) and starting the app when the slot is refused (`7d10b7a`); reinstall the app from a fresh zip to get both. Open: Q-Links / data wheel do nothing in the slot; the catalog can't make an addin install Addin Restore; gated on one firmware build per profile. **32-bit port started** (Gen1 MPC + Force, 3.10.1 minimum on both, user decision): no Gen1 MPC and the Force is not on 3.10.1, so emulator first (mpc-compat-tests `mpc-g1-3101`). Working notes, binaries and site table: `~/mpc-modes-scratch/gen1-notes/PORT.md` (outside the repo; Akai binaries never committed). Next: the remaining Gen1/Force sites, an ARM hook engine (relocating conditional branches), ARM `check_profile.py`, qemu-arm tests, armv7 zips, compat scenarios. Check the Force build (3.10.1.8 extracted; Gen2's 3.10.1.8 was a pre-release).
0f. 2026-11-22 (2.0.0, branch `v2`: #48 and #49 combined): crash-safe apply (journal + `src/recover.sh` at start and before each apply), no copy of big folders whose installer stages, progress on the web page and on the MPC's own screen (`src/splash.c`, through Akai's `az0x-splashctl show-image --drop` on Gen2, else direct DRM), plus #49's fixes (3.10.1 install locations, full drives and removals, APPLY press kept while busy, one press per touch, catalog retry, read-only addins folder, theme kept through a self-update, offline tests on a catalog snapshot). Combined where they overlapped: our journal is the one recovery path and knows #49's `.pm-safe-<id>` copies; #49's `ls` sizing, larger RAM copy and removal-without-copy; our no-copy rule for staging installers. Device: the update screen on a Live III (2026-11-21/22); still to do: a full apply on a Live III and the Force (direct DRM route untested).
0e. 2026-11-16 (user report, fix offline, 1.3.1): on 3.10.1 an update went to the picked install location instead of the drive the plugin was on, so updating the Manager on the SD card with internal picked added a second copy (danjohnny5: three Managers). Updates now stay on their drive (`vst2_target`); a Manager running from VST2 Plugins also removes other unlisted copies of itself in VST2 Plugins folders (`retire_old_self`). Open: the VST2 move leaves the Synths copy and its MPC.settings entry by design.
0d. 2026-11-16 (device finding, fix offline-tested): the always-on background server (a separate daemon binary in `/data/openmpc-pm`, running since boot) is not updated by a plugin update, so a Live III kept serving the pre-1.3.0 web page (only CHECK for the 16-pad patch, no APPLY/UNDO offered). The plugin now compares its shipped `bgserver/openmpc-pm-daemon` with the installed one when the background server is on, and reinstalls it (daemon restart only, never MPC; `bg_heal`); `/api/state` reports `version`. Test: `bgheal` (`ONLY=pick`). Gap: release zips carry no `bgserver/` payload (the launcher script is signed by a dev-only step), so only a plugin folder that has the payload self-updates; CI shipping it is a separate change in mpc-vst-plugins' release workflow.
0c. 2026-11-15 (offline tests only): patches that restart MPC (16-pad drum layout, button remap, the RetroLooper controls) get APPLY / UNDO on the PATCHES page and from the web page (still confirmed by a tap on the screen). The first tap warns (save your project, what it changes); the second runs the script detached from MPC (`<work>/patch-run.sh` via systemd-run) and the next manager instance reports the result. DESIGN.md §11 PATCHES has the details. Test: `prestart` (`ONLY=pick`; mutation: without the report the test fails). **Device test 2026-11-15, Live III, Gen2, MPC OS 3.10.1 (manager 1.3.0):** detached APPLY worked ("…applied while MPC restarted. Now: patched.", 16 pads), and after a full reboot Addin Restore 1.2.0 wrote the 16-pad drop-in and restarted MPC once (T6 apply and reboot: passed). Found and fixed: (1) the `also_installs` install of Addin Restore died on BusyBox (`head -c`, `od -A`; mpc-vst-plugins #921), (2) with the patch on, CHECK/UNDO read "unsupported" because inside MPC `/usr/bin/MPC` is the patched copy (script fix, mpc-vst-plugins #922), (3) APPLY taps during the slow restart launched it three times (guard `g_detached_at` + `prestart` test). **2026-11-16 (device): the on-screen APPLY (with the Addin Restore companion), CHECK and UNDO all passed** with the fixes in. Open: the "Restarting MPC…" and result messages show only on the main page's status line, not on PATCHES; the double-tap guard is offline-tested only. UNDO by SSH worked (stock md5, Addin Restore stays).
0b. 2026-11-11 (offline tests, then checked on a Live III by the owner the same day): the theme switch left the main page (it lives on SETTINGS); an A-Z filter menu next to the search button (a letter keeps only plugins whose name starts with it, `#` for digits and symbols, ALL clears it; the pill shows the active letter, and starting a search or picking a tag clears it; it first jumped to the letter, changed 2026-11-11 on the user's call); the web page has Locations (read-only plus MAKE DEFAULT and REGISTER, queued like the screen's, written by APPLY) and Patches (CHECK runs the status; APPLY/UNDO only ask: the PATCHES page shows "The web page asks to ...", one tap on the screen confirms, CANCEL withdraws). Tests: `az` and `webpatch` in `tests/drive.c`, run by `ONLY=pick`; `ONLY=web` still passes (the test's HTTP buffer is 1 MB since the live catalog's state no longer fits in 256 KB).
0a. ABOUT page (2026-11-10 offline; checked on a Live III by the owner 2026-11-11): a fifth MPC page after PATCHES shows the running version (`PM_VERSION` in `src/manager.c`; the release workflow fails when its version input differs), the manifest version of the installed copy (flags a mismatch, which is how a stale "0.2.5" shows up), this MPC (model, arch, glibc, inferred OS), the catalog state, and credits. Test: `about` in `tests/drive.c`, run by `ONLY=pick tests/run.sh`. Bump `PM_VERSION` with every release. Device check: open the page on a Live III after installing 1.0 and compare it with the INSTALLED view.
0. 0.2.5 (2026-10-31): a drive menu on the storage readout (tap it: INSTALL TO, the usable places with free space; same choice as CHANGE, remembered; offline: test `pick`, skin preview), and fixes: the zip checks work on BusyBox and fail closed; one instance reports the last apply (no "N failed" garbage). See docs/NOTES.md 2026-10-31. Device check after release: install + remove one plugin, reopen, read the status line and manager.log (no `unzip -Z` errors).
1. Issue #610 / branch `pm-g2-thumbs-20261028`: the weekly thumbnail check (`plugin-manager-g2-thumbs.yml`, `vst/thumbs_check.sh`) found a new catalog screenshot
   (the manager's own). Merge it with the next release; thumbnails only reach devices in a release. Actions may not create PRs in this repo, so the check opens
   an issue with a compare link.
2. A MPC One Gen2 user's `/tmp/openmpc-pm/device.txt` and `mount` output: is their SD card `noexec`? (Their layout is covered by an offline test only.)
3. A catalog-served thumbnail pack with generic numbered slots, so new plugins get thumbnails without a release (DESIGN 6c; about a day; not built).
4. A fixed SATA SSD still counts as non-internal storage (a `/dev/sd...` drive); not urgent now that the chosen location is remembered.

## Things learned (see `docs/NOTES.md`, dated 2026-10-28)
- One tap can reach a plugin as two `set` events; the same button twice within 250 ms counts once.
- MPC's skin image cache (`/var/volatile/tmp/filmstrips`) is a RAM disk (3.9 GB on a Live III, 1 GB on a Force) that only a reboot empties; full, it makes parts of a
  skin draw black. A Force showed no cache growth with the manager open.
- The MPC OS version cannot be read reliably on a device; the manager infers 2.x or 3.x from glibc (2.39 reads as 3.x).

## Tests
`MPC_VST=../mpc-vst-plugins tests/run.sh` (about 10 minutes, needs Docker and network); `ONLY=<section>` runs one section (devices, addins, links, vst2, pick, theme, safety, arch, web; `devices:k/4` a quarter of the devices).
