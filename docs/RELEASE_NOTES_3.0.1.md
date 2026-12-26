**Plugin Manager 3.0.1** for **MPC OS 3.11 or later**.

## Fixes
- **Installing from a USB stick or SD card works.** In 3.0.0 the tile could drop you back to the main screen. The app now copies itself to the internal storage on the first tap and runs from there.
- **Large collections show correctly.** More than 256 installed plugins are now counted, so they no longer show as not installed.

## Changes
- **Filters are all on one screen.** Each filter is a row, so you can watch the others change as you choose. **+ more** opens the full list for a long row.
- **A clearer warning before installing a closed-source plugin.**

## Updating from 3.0.0
If your Manager opens, update it from the **Apps** shelf inside it.

If it never opened from your USB stick or SD card, copy the new `plugin-manager` folder over the old one in `Launchers`, then tap the tile.

## New install
1. Download `Plugin-Manager-Launcher-3.0.1-mpc.zip` and unzip it. You get one folder, `plugin-manager`.
2. Copy it into a folder called `Launchers` at the top of a USB stick or SD card, and leave the drive in the MPC.
3. On the MPC, go to **Preferences > Enhancements**, tick **Enable Enhancements** and **External Plugin Support**. Leave **Launchers** ticked.
4. Open the mode menu, go to the page after the last page of modes, and tap **Plugin Manager**.
