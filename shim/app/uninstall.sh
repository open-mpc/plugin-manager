#!/bin/sh
# Plugin Manager launcher app: the Manager runs this before it removes the app's folder. It takes the display shim out of MPC's preload
# (without restarting MPC: the library goes at the next restart) with the add-in's own uninstaller, which also runs pm-app-remove.sh
# (the daemon's unit, the skin in /run, the theme and thumbnails). Nothing to do when the shim was never installed.
ST=${PM_STATE:-/data/mpc-addins/pm-shim}
if [ -f "$ST/uninstall.sh" ]; then
    sh "$ST/uninstall.sh" -y -n >/dev/null 2>&1 || echo "uninstall: the display add-in did not uninstall" >&2
fi
systemctl stop openmpc-pm-app openmpc-pm-screen openmpc-pm-swap 2>/dev/null
exit 0
