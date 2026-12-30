# Roadmap: Plugin Manager

The list for the next revision. Add fixes and changes here as they come up; `HANDOFF.md` has the state they start from.

## Next version (3.0.6)

### Fixes
- [ ] **Unchecked: the old Manager's add-in upgrade on a Gen1 MPC.** `pm-shim-start.sh` and `internal_root()` do not look in
  `/media/az01-internal`, where Gen1 MPCs keep internal storage. From reading the code only.

### Changes
- [ ] **Force: "Move 11 to VST2 Plugins" is offered again after every APPLY** and copies nothing.

- [ ] **A zip added to `local-plugins` shows only after REFRESH** (#123): the app runs from MPC's start. Fixed (#125); host
  tests only. Launcher app zips there are still not handled.

### Seen, no fix planned
- Force on 3.11: screen blanks about 10 s, then back to MPC: dropped by the maintainer, 2026-12-27.
- SynthyBoy offers an update that never clears: dropped by the maintainer, 2026-12-27.
- Launcher tile would not start on the Live III with a large project loaded: MPC's forked child was killed ("inadequate hugepage pool")
  before the tile's script ran. Restarting MPC cleared it. Cause of the memory use not found; affects any launcher tile.
  Again on 2026-12-30 (3.0.5, small project, 35 hours up): restarting MPC did not clear it, a power cycle did.

## Shipped in 3.0.5
Locations offers a `noexec` USB stick or SD card when External Plugin Support is on. Tried with a USB stick on an MPC Live III
(3.11.0.12), 2026-12-30.

## Shipped in 3.0.4
Scripts that map no MIDI controller (Step Lock, Lua scripts such as DupeTrack) are under Addins. Tried on a Force and an MPC Live III (3.11.0.12),
2026-12-29. Controller scripts with a helper, first in 3.0.3, were tried there with Step Lock.

## Shipped in 3.0.2
Several Styles, Tags and Developers in the filters; downloads, likes and Works for me on Apps and Controllers cards; the page closes when
something else restarts MPC.

## Shipped in 3.0.1
USB stick and SD card installs (confirmed by the reporter), more than 256 installed plugins, every filter on one screen, the new closed-source
warning.

## Not tested
- The 3.0.2 app opened from the mode menu on a Force (3.11.0.12) after install through the 2.6.0 Manager, 2026-12-28. Other Gen1 hardware: only the USB install, by a user report.
- Writing a real USB stick from the website's install guide.

## Later
- [ ] **Install closed launcher apps** (2026-12-30). The catalog lists closed or paid apps as link cards only. To install free closed
  ones: a catalog entry and feed for them (`open-mpc/mpc-vst-plugins`, its docs/ROADMAP.md), the "Closed source" badge, a warning on every
  install, and checksum and folder checks. Uninstall must not run the developer's script unread.
- [ ] Rebuild the 3.9.1 USB stick if it should carry 2.6.1 (check which version it has).
