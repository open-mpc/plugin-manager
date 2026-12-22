#!/bin/sh
# Plugin Manager display shim: what the app made while it ran, taken away when the add-in is removed. uninstall.sh runs this (ADDIN_REMOVE)
# with the add-in's folder, before its own files go. That is the daemon's unit, the skin unpacked in /run and what the app keeps in the
# add-in folder (the theme, the thumbnails, app.dir). The app's own folder in Launchers/ is the user's to remove (the Manager does).
D=${1:-$(cd "$(dirname "$0")" && pwd)}
systemctl stop openmpc-pm-app 2>/dev/null
systemctl reset-failed openmpc-pm-app 2>/dev/null
rm -rf /run/openmpc-pm-app
# the plugin's own daemon draws into the same page folder, so it stays while one runs
pidof openmpc-pm-daemon >/dev/null 2>&1 || rm -rf /run/openmpc-page
rm -rf "$D/app.dir" "$D/app.dir.new" "$D/theme" "$D/theme.new" "$D/thumbs" "$D/thumbs.new" "$D/thumbs.old"
exit 0
