#!/bin/sh
# Run by the Manager after it has put a new version of its own launcher folder in place (manager.c do_tool). The new folder's script:
#   1. the display add-in: if the new one differs from the installed one, it is copied over it (written beside, then renamed, as MPC has
#      the old one mapped); MPC loads it at its next start. Prints "addin" then.
#   2. the daemon still running is the old one, its file gone: the new one is started, from a unit of its own so that stopping the old
#      daemon's unit does not stop this.
D=$(cd "$(dirname "$0")" && pwd)
ST=${PM_STATE:-/data/mpc-addins/pm-shim}
A="$ST/openmpc-pm-shim.so"; N="$D/addin/openmpc-pm-shim.so"
if [ -f "$A" ] && [ -f "$N" ] && ! cmp -s "$N" "$A"; then
    cp "$N" "$A.new" && chmod 755 "$A.new" && mv "$A.new" "$A" && echo addin
    rm -f "$A.new"
fi
if command -v systemd-run >/dev/null 2>&1; then
    systemd-run --collect --quiet /bin/sh -c 'sleep 2; exec /bin/sh "$1"' _ "$D/pm-app-start.sh"
else
    (sleep 2; sh "$D/pm-app-start.sh") >/dev/null 2>&1 &
fi
