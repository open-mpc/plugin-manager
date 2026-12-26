#!/bin/sh
# Plugin Manager app, MPC OS 3.11 and later: the Manager full screen. This is the launcher's program (launcher.json of this folder, a
# folder in <drive>/Launchers/): the tile in MENU runs it. Akai's launchers get no screen while MPC runs, so:
#   pm-screen.sh        check that the Manager's daemon runs, then start the next one in a unit of its own (openmpc-pm-screen: one at a time).
#                       If this MPC has the display swap (the shim's dispswap.c wrote <dir>/swap with MPC's pid), MPC is not stopped: the
#                       unit openmpc-pm-swap only keeps <dir>/open fresh and the shim shows the page over MPC's screen
#   pm-screen.sh swap   keep <dir>/open fresh, once a second, until the file is gone (EXIT on the page removes it); then remove it for good
#   pm-screen.sh run    stop MPC and draw the Manager until EXIT. First run (the display add-in is not in MPC's preload, addin/install.sh is
#                       in this MPC's part of the folder, and the user has not said NOT NOW since the boot): first a card asks to install it; on OK it runs
#                       addin/install.sh -y -n, on a Gen2 also the Addin Restore patch if not installed (else the add-in is lost at the next
#                       reboot), and ends, so MPC starts again with the add-in. NOT NOW goes on to the page as before
#   pm-screen.sh restore  only the Addin Restore patch (Gen2), for the add-in that brings this app with it (pm-shim-start.sh)
#   On a USB stick or SD card: MPC mounts them so that no program can run (only this script does, by sh). The tile then copies the whole app
#   to the internal storage (<home>/plugin-manager, home: /data/openmpc-pm-app) and goes on from that copy. It copies again only when the
#   app on the drive changes, so a copy the Manager has updated itself since is kept.
#   pm-screen.sh back   start MPC again. systemd runs it whenever "run" ends, also when it crashed or was killed
D=$(cd "$(dirname "$0")" && pwd)
# One folder for every MPC and Force: the 64-bit (Gen2) programs and add-in are at its top, the 32-bit (Gen1, Force) ones in armv7/.
B=$D; [ "${PM_UNAME:-$(uname -m)}" = aarch64 ] || B=$D/armv7
U=openmpc-pm-screen
US=openmpc-pm-swap
P=${PM_PAGE_DIR:-/run/openmpc-page}   # the daemon's page folder: frame.png, input.sock; and the shim's swap and open
MPC_EXE=${PM_MPC_EXE:-/usr/bin/MPC}
log() { echo "pm-screen: $*" >&2; }
H=${PM_APP_HOME:-/data/openmpc-pm-app}

# Can the programs of this folder run? Not on a drive mounted noexec. The mount options are read as well as the file's x bit: a shell's
# "test -x" run by root need not look at the mount.
runs_here() {
    [ -f "$B/openmpc-pm-daemon" ] || return 0   # no program at all: pm-app-start.sh says so
    [ -x "$B/openmpc-pm-daemon" ] || return 1
    awk -v d="$D/" '{ m = $2; gsub(/\\040/, " ", m); if (m != "/") m = m "/"; if (index(d, m) == 1 && length(m) >= best) { best = length(m); o = $4 } }
        END { exit (("," o ",") ~ /,noexec,/) }' "${PM_MOUNTS:-/proc/mounts}"
}
# what is on the drive, to tell when it changed
drive_sum() { ( cd "$D" && for f in pm-screen.sh pm-app-start.sh pm-skin.tar openmpc-pm-daemon armv7/openmpc-pm-daemon; do [ -f "$f" ] && sha256sum "$f"; done ) | sha256sum | cut -d' ' -f1; }
internal_copy() {
    sum=$(drive_sum)
    if [ ! -f "$H/plugin-manager/pm-screen.sh" ] || [ "$sum" != "$(cat "$H/drive.sum" 2>/dev/null)" ]; then
        rm -rf "$H/new"
        mkdir -p "$H/new" && cp -r "$D/." "$H/new/" || { rm -rf "$H/new"; log "could not copy the app to $H (is the internal storage full?)"; return 1; }
        for p in "$H/new" "$H/new/armv7"; do   # a drive without permissions loses the exec bits
            for f in "$p/openmpc-pm-daemon" "$p/openmpc-pm-splash" "$p"/addin/*.sh "$p"/addin/*.so; do [ ! -f "$f" ] || chmod 755 "$f"; done
        done
        systemctl stop openmpc-pm-app 2>/dev/null   # an older daemon from the copy before: the new one starts below
        rm -rf "$H/plugin-manager" && mv "$H/new" "$H/plugin-manager" && echo "$sum" > "$H/drive.sum" || return 1
        sync
        log "the app is copied to $H: programs cannot run from $D"
    fi
    echo "$D" > "$H/drive.dir"
}
# the Manager's own scripts stop and start MPC themselves (src/manager.c: apply.sh, patch-run.sh)
applying() { [ -n "${PM_NO_APPLY_CHECK:-}" ] && return 1; grep -qsE 'openmpc-pm/(apply|patch-run)\.sh' /proc/[0-9]*/cmdline; }

# Does the running MPC have the display swap? The shim writes MPC's pid to <dir>/swap when it is set up (after MPC's first screen commit);
# a file from an earlier run names another pid.
shim_ready() {
    [ -f "$P/swap" ] || return 1
    read -r pid < "$P/swap" 2>/dev/null
    [ -n "$pid" ] && [ "$pid" = "$(systemctl show -p MainPID --value acvs 2>/dev/null)" ] && [ "$(readlink "/proc/$pid/exe" 2>/dev/null)" = "$MPC_EXE" ]
}

# First run: is the add-in (openmpc-pm-shim.so) in the preload of acvs? Its installer comes with the app folder (addin/install.sh).
preloaded() { systemctl show -p Environment --value acvs 2>/dev/null | grep -q '/openmpc-pm-shim\.so'; }
first_run() { [ -f "$B/addin/install.sh" ] && [ ! -e "$P/declined" ] && ! preloaded; }
# The Addin Restore patch (Gen2): the script is in this folder, pinned by addin-restore.sha256 (written when the app was packaged from the
# entry in patches.json). Installed only if its status says it is not, and only if the file is the pinned one.
restore_gen2() {
    [ "${PM_UNAME:-$(uname -m)}" = aarch64 ] || return 0
    R="$D/addin-restore-patch.sh"
    [ -f "$R" ] || { log "no addin restore script in this folder: not installed"; return 1; }
    want=$(cat "$D/addin-restore.sha256" 2>/dev/null); have=$(sha256sum "$R" | cut -d' ' -f1)
    [ -n "$want" ] && [ "$want" = "$have" ] || { log "the addin restore script is not the pinned one: not run"; return 1; }
    state=$(sh "$R" status 2>/dev/null | sed -n 's/^STATE state=\([a-z-]*\).*/\1/p' | head -n 1)
    case "$state" in
    patched) return 0 ;;
    stock|old-patch) sh "$R" install --confirmed >/dev/null 2>&1 || { log "addin restore: the install failed"; return 1; } ;;
    *) log "addin restore: state '$state': not installed"; return 1 ;;
    esac
}
first_run_install() {
    ST=${PM_STATE:-/data/mpc-addins/pm-app}   # the add-in folder keeps app.dir, where the shim's stub finds this app after the restart
    mkdir -p "$ST" && echo "$D" > "$ST/app.dir" || return 1
    sh "$B/addin/install.sh" -y -n >/dev/null 2>&1 || { log "the display add-in did not install"; return 1; }
    restore_gen2 || log "the add-in is installed, but will not survive a reboot: Install Addin Restore in the Plugin Manager (PATCHES)"
    return 0
}

case "${1:-}" in
restore)   # the add-in's start script, after it put this app in place (addin/pm-shim-start.sh)
    restore_gen2
    ;;
swap)
    : > "$P/open" || exit 1
    while [ -e "$P/open" ]; do sleep 1; touch -c "$P/open" 2>/dev/null; done   # -c: never made again once EXIT took it away
    rm -f "$P/open"
    ;;
run)
    sync
    systemctl stop acvs
    if first_run; then
        "$B/openmpc-pm-splash" --ask "Install the display add-in?" "- With the add-in|Manager opens over MPC without stopping it. An OS mod.|- Without it|MPC stops and restarts to open the Manager. No mods.|~ OK installs it and restarts MPC once."
        case $? in
        0) first_run_install && exit 0 ;;   # ends: MPC starts again (ExecStopPost) with the add-in loaded
        1) : > "$P/declined" ;;
        esac
    fi
    exec "$B/openmpc-pm-splash" --page
    ;;
back)
    if applying; then log "an APPLY is at work: it starts MPC when it is done"; exit 0; fi
    systemctl is-active -q acvs || systemctl start --no-block acvs
    ;;
*)
    if applying; then log "an APPLY is at work"; exit 0; fi
    if ! runs_here; then
        [ "$D" != "$H/plugin-manager" ] || { log "programs cannot run from $D either"; exit 1; }
        internal_copy || exit 1
        exec /bin/sh "$H/plugin-manager/pm-screen.sh"
    fi
    sh "$D/pm-app-start.sh" || { log "the Manager does not start: MPC is left alone"; exit 1; }
    if shim_ready; then   # MPC keeps running: the shim shows the page while this unit keeps the heartbeat
        systemctl is-active -q "$US" && { log "the page is already on show"; exit 0; }
        systemctl reset-failed "$US" 2>/dev/null
        exec systemd-run --unit="$US" --collect --quiet --property=ExecStopPost="/bin/rm -f '$P/open'" /bin/sh "$D/pm-screen.sh" swap
    fi
    systemctl reset-failed "$U" 2>/dev/null
    exec systemd-run --unit="$U" --collect --quiet --property=ExecStopPost="/bin/sh '$D/pm-screen.sh' back" /bin/sh "$D/pm-screen.sh" run
    ;;
esac
