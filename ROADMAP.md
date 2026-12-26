# Roadmap: Plugin Manager

The list for the next revision. Add fixes and changes here as they come up; `HANDOFF.md` has the state they start from.

## Next revision (3.0.1 unless the changes grow)

### Fixes
- [ ] **Installed plugins past the first 256 show as not installed** (user report, 2026-12-26: plugins copied to an SSD by hand, MPC Live III,
  3.11). From reading the code, not reproduced; the reporter's plugin count is not known. `entry_t ent[256]` in `src/manager.c` caps the
  `MPC.settings` entries plus the `VST2 Plugins` folders of all drives. Same limit in 2.x. Raise it well past the catalog's size (600+ entries),
  log when something is left out, and add a host test with more than 256 folders.
- [ ] **The Manager stays on screen after something else restarts MPC** (seen on a Live III, 2026-12-26). `pm-screen.sh swap` runs outside `acvs`
  and its open gate file survives. End the swap when MPC's process changes; check the Manager's own APPLY still comes back.
- [ ] **Closed-source install warning** to match the catalog policy (spec below).

### Changes
- [ ] **Filters section** of the app: changes wanted; details not given yet.

## Closed-source install warning
The old text says OpenMPC checks "what it asks the system for"; `docs/POLICY.md` in mpc-vst-plugins says a closed plugin's risky system calls
are shown, not reviewed (catalog side done, mpc-vst-plugins#1992). Source of the wording: `docs/CLOSED_SOURCE.md`, "Warning", there.

1. Find every copy (strings may be split across lines: "is private", "asks the system for", "not what it does", "developers you trust"):
   `src/manager.c`, `src/web.c`, the web pages, `tests/drive.c`, docs, README.
2. Replace the full warning with exactly the text below; INSTALL and CANCEL stay.

       Closed-source plugins
       The code of these plugins is private: nobody outside the developer can read or rebuild
       it. OpenMPC checks the file's checksum and the plugin's branding, and lists the risky
       system calls it finds, but has not reviewed what the plugin does. A plugin runs inside
       MPC with full access to the device and your projects. Only install plugins from
       developers you trust.

3. A detail page line using the old claim becomes "Private code, not reviewed. Only install from developers you trust."
4. It must fit on every screen size with nothing clipped or over the buttons (check fixed buffers and hard-coded breaks). Change the layout, not
   the wording.
5. Check, and report before changing: the warning shows every time an install is queued and CANCEL queues nothing; updating or removing does not
   ask; the detail page lists `flags` from `catalog-closed.json` ("network", "runs programs", "loads code at runtime", "changes the system");
   closed plugins that are not installed are hidden unless the device has MPC OS 3.10.1+ with External Plugin Support on.
6. Don't edit the catalog site's warning (`device.js` there already has the new text); say if this repo bundles a copy of it.
7. Update tests that check the old text, run the suite, and show an offline render of the prompt. No device or MPC restart without asking.

## Not tested in 3.0.0
- Real Gen1 hardware, or a Force on MPC OS 3.11.
- Writing a real USB stick from the website's install guide.

## Later
- [ ] Rebuild the 3.9.1 USB stick if it should carry 2.6.1 (check which version it has).
