#!/bin/sh
# Plugin Manager launcher app: the Manager runs this before it removes the app's folder. It takes the display shim out of MPC's preload
# (without restarting MPC: the library goes at the next restart) with the add-in's own uninstaller, which also runs pm-app-remove.sh
# (the daemon's unit, the skin in /run, the theme and thumbnails). Nothing to do when the shim was never installed.
ST=${PM_STATE:-/data/mpc-addins/pm-app}
H=${PM_APP_HOME:-/data/openmpc-pm-app}   # the internal copy of an app on a USB stick or SD card (pm-screen.sh)
D=$(cd "$(dirname "$0")" && pwd)
if [ -f "$ST/uninstall.sh" ]; then
    sh "$ST/uninstall.sh" -y -n >/dev/null 2>&1 || echo "uninstall: the display add-in did not uninstall" >&2
fi
systemctl stop openmpc-pm-app openmpc-pm-screen openmpc-pm-swap 2>/dev/null
# Removed from inside the Manager, which runs from the internal copy: the folder on the drive goes too, or its tile would bring the app back.
if [ "$D" = "$H/plugin-manager" ]; then
    S=$(cat "$H/drive.dir" 2>/dev/null)
    case "$S" in */Launchers/plugin-manager) rm -rf "$S" 2>/dev/null ;; esac
fi
rm -rf "$H"
exit 0
