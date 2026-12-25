#!/bin/sh
# The shim runs this each time MPC starts (it sits next to openmpc-pm-shim.so in /data/mpc-addins/pm-app). The Plugin Manager app is a
# launcher app, a folder in <drive>/Launchers/ that can be anywhere MPC looks for launchers; its start script records the folder in app.dir.
# Nothing to start (the app was removed, or never run yet): nothing happens.
D=$(cd "$(dirname "$0")" && pwd)
# "Plugin Manager 3" installed as an add-in (from the 2.x Manager, which cannot install a launcher app) brings the app with it, packed. At MPC's
# next start it goes into Launchers on the internal storage, which MPC reads each time the mode menu opens. On a Gen2 the Addin Restore patch is
# installed too, as the app's first run does: without it the add-in is gone at the next reboot.
T="$D/pm-app-folder.tar.gz"
if [ -f "$T" ]; then
    R=''
    for r in ${PM_CONTENT_ROOTS:-/nvme /sdcard /storage /data/UserData}; do   # the content drive, found as the Manager finds it
        for s in "MPC Documents" "Force Documents" Launchers; do [ -z "$R" ] && [ -d "$r/$s" ] && R=$r; done
    done
    A=$(cat "$D/app.dir" 2>/dev/null); OLD=''
    # an app of the 3.0 beta keeps its state in the beta's folder: it cannot run with this add-in, so it is replaced where it is
    if [ -n "$A" ] && grep -q 'mpc-addins/pm-shim' "$A/pm-app-start.sh" 2>/dev/null; then OLD=$A; R=${A%/Launchers/*}; fi
    if [ -z "$OLD" ] && [ -n "$A" ] && [ -f "$A/pm-app-start.sh" ]; then rm -f "$T"   # the app is here already (copied by hand, maybe to a card): left as it is
    elif [ -z "$R" ]; then echo "pm-shim: no content drive found: the app is not unpacked yet" >&2
    else
        F="$R/Launchers/plugin-manager"; W="$R/.pm-app.new"   # unpacked outside Launchers, then moved in whole
        [ -z "$OLD" ] || rm -rf "$OLD"
        if [ ! -f "$F/pm-app-start.sh" ]; then
            rm -rf "$W"; rmdir "$F" 2>/dev/null
            mkdir -p "$W" "$R/Launchers" && tar xzf "$T" -C "$W" && [ ! -e "$F" ] && mv "$W/plugin-manager" "$F"
            rm -rf "$W"
        fi
        if [ -f "$F/pm-app-start.sh" ]; then
            echo "$F" > "$D/app.dir" && rm -f "$T"; sync
            sh "$F/pm-screen.sh" restore || echo "pm-shim: Addin Restore is not installed: the add-in is gone after a reboot" >&2
        else
            echo "pm-shim: the app could not be put in $F (is the drive full?): tried again at MPC's next start" >&2
        fi
    fi
fi
A=$(cat "$D/app.dir" 2>/dev/null)
[ -n "$A" ] && [ -f "$A/pm-app-start.sh" ] && exec /bin/sh "$A/pm-app-start.sh"
exit 0
