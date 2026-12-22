#!/bin/sh
# Plugin Manager app, MPC OS 3.11 and later: the Manager full screen, with MPC stopped meanwhile. The "Plugin Manager" launcher
# tile in MENU (pm-app-start.sh puts it there) runs this. Akai's launchers get no screen while MPC runs, so:
#   pm-screen.sh        check that the Manager's daemon runs, then start the next one in a unit of its own (openmpc-pm-screen: one at a time).
#                       If this MPC has the display swap (modeslot.so's dispswap.c wrote <dir>/swap with MPC's pid), MPC is not stopped: the
#                       unit openmpc-pm-swap only keeps <dir>/open fresh and the shim shows the page over MPC's screen
#   pm-screen.sh swap   keep <dir>/open fresh, once a second, until the file is gone (EXIT on the page removes it); then remove it for good
#   pm-screen.sh run    stop MPC and draw the Manager until EXIT
#   pm-screen.sh back   start MPC again. systemd runs it whenever "run" ends, also when it crashed or was killed
D=$(cd "$(dirname "$0")" && pwd)
U=openmpc-pm-screen
US=openmpc-pm-swap
P=${PM_PAGE_DIR:-/run/openmpc-page}   # the daemon's page folder: frame.png, input.sock; and the shim's swap and open
MPC_EXE=${PM_MPC_EXE:-/usr/bin/MPC}
log() { echo "pm-screen: $*" >&2; }
# the Manager's own scripts stop and start MPC themselves (src/manager.c: apply.sh, patch-run.sh)
applying() { [ -n "${PM_NO_APPLY_CHECK:-}" ] && return 1; grep -qsE 'openmpc-pm/(apply|patch-run)\.sh' /proc/[0-9]*/cmdline; }

# Does the running MPC have the display swap? The shim writes MPC's pid to <dir>/swap when it is set up (after MPC's first screen commit);
# a file from an earlier run names another pid.
shim_ready() {
    [ -f "$P/swap" ] || return 1
    read -r pid < "$P/swap" 2>/dev/null
    [ -n "$pid" ] && [ "$pid" = "$(systemctl show -p MainPID --value acvs 2>/dev/null)" ] && [ "$(readlink "/proc/$pid/exe" 2>/dev/null)" = "$MPC_EXE" ]
}

case "${1:-}" in
swap)
    : > "$P/open" || exit 1
    while [ -e "$P/open" ]; do sleep 1; touch -c "$P/open" 2>/dev/null; done   # -c: never made again once EXIT took it away
    rm -f "$P/open"
    ;;
run)
    sync
    systemctl stop acvs
    exec "$D/openmpc-pm-splash" --page
    ;;
back)
    if applying; then log "an APPLY is at work: it starts MPC when it is done"; exit 0; fi
    systemctl is-active -q acvs || systemctl start --no-block acvs
    ;;
*)
    if applying; then log "an APPLY is at work"; exit 0; fi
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
