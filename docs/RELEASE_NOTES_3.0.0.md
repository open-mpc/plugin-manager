**Plugin Manager 3.0** is an MPC launcher app for **MPC OS 3.11 or later**. It has its own tile in the mode menu and no longer runs as a
plugin on a track. On MPC OS 3.10.1, stay on 2.6.1.

## What's new since 2.6.1
- **An app of its own.** With its small display add-in it opens over MPC while MPC keeps running.
- **A new front page:** the six kinds (Instruments, Effects, MIDI, Addins, Apps, Controllers), with picks, trending and new plugins, each with
  downloads, likes and "works for me".
- **One place for everything:** plugins, add-ins, launcher apps and controller scripts.
- **Discover and Manage.** Discover lists what you don't have yet; Manage shows what is installed and what has an update.
- **One filter sheet:** sort, type, style, tag, developer, open or closed source, first letter.
- **Grid or list**, drag to scroll, scroll buttons, and the data wheel moves from card to card.
- **Larger text** and faster drawing. Light and dark themes change at once.
- **A much smaller download**, with thumbnails fetched as you browse.
- **A web page** on your network to manage plugins from a phone or computer.

## Which zip
- **aarch64**: MPC Live III, XL, One G2 and Key 37 G2 (Gen 2)
- **armv7**: first-generation MPC (Live, Live II, X, Key 61, and the first One and Key 37) and Force

## Install
1. If you have the 2.x Plugin Manager **app** add-in, remove it first (in the 2.x Manager, under Addins).
2. Unzip. You get one folder, `plugin-manager`.
3. On an SD card or USB drive, make a folder called `Launchers` in the drive's root and copy `plugin-manager` into it. Leave the drive in.
4. On the MPC, go to **Preferences > Enhancements**, turn on **Enable Enhancements** and accept the warning. Leave **Launchers** ticked, and tick
   **External Plugin Support**.
5. Open the mode menu, go to the page after the last page of modes, and tap **Plugin Manager**.
6. The first run asks to install a small display add-in. **OK** installs it and restarts MPC once. It changes how MPC starts, and Akai does not
   support it. **Not now** skips it: MPC then stops while the Manager is open, so save your project first.

Your installed plugins and settings stay as they are.

## Updating from a 3.0 beta
Copy the new `plugin-manager` folder over the old one, open the Manager, then restart the MPC once.

## Removing
Run `sh <drive>/Launchers/plugin-manager/uninstall.sh` over SSH, then delete the folder. Deleting the folder alone leaves the display add-in
installed.

<!-- Before publishing: add one line saying which models the final zips were run on, and re-check every bullet against that build. -->
