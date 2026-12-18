#!/bin/sh
# Plugin Manager app: what the app made while it ran, taken away when it is removed. uninstall.sh runs this (ADDIN_REMOVE)
# with the app's folder, before the app's own files go. That is the daemon's unit, the skin unpacked in /run, the page the
# mode slot showed, the launcher tile in MENU on MPC OS 3.11, and what the app keeps in its folder (the theme, the
# thumbnails and what it read from MPC's program).
D=${1:-$(cd "$(dirname "$0")" && pwd)}
systemctl stop openmpc-pm-app 2>/dev/null
systemctl reset-failed openmpc-pm-app 2>/dev/null
rm -rf /run/openmpc-pm-app
# the plugin's own daemon draws into the same page folder, so it stays while one runs
pidof openmpc-pm-daemon >/dev/null 2>&1 || rm -rf /run/openmpc-page
for d in "/nvme/MPC Documents" "/storage/MPC Documents" "/storage/Force Documents" "/media/acvs-content/MPC Documents" \
         "/media/acvs-content/Force Documents" "/data/MPC Documents" "/data/Force Documents"; do
    t="$d/Launchers/OpenMPC Plugin Manager"
    # only the tile this app wrote, which names its folder
    [ -f "$t/launch.sh" ] && grep -qF "$D/pm-screen.sh" "$t/launch.sh" && rm -rf "$t" && echo "removed the launcher $t"
done
rm -rf "$D/launchers.fw" "$D/theme" "$D/theme.new" "$D/thumbs" "$D/thumbs.new" "$D/thumbs.old"
exit 0
