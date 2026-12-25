#!/bin/sh
# Run by the Manager after it has put a new version of its own launcher folder in place (manager.c do_tool). The new folder's script:
#   1. the display add-in: each of its files that differs from the installed one is copied over it (written beside, then renamed, as MPC
#      has the old library mapped). A new library is loaded at MPC's next start: prints "addin" then.
#      "pm-self-update.sh addin" does only this: pm-app-start.sh asks for it, so that a folder copied over by hand brings its add-in too.
#   2. the daemon still running is the old one, its file gone: the new one is started, from a unit of its own so that stopping the old
#      daemon's unit does not stop this.
D=$(cd "$(dirname "$0")" && pwd)
ST=${PM_STATE:-/data/mpc-addins/pm-shim}
if [ -f "$ST/openmpc-pm-shim.so" ]; then   # installed: else there is nothing to keep up to date
    for f in openmpc-pm-shim.so pm-shim-start.sh pm-app-remove.sh addin.manifest icon.png; do
        A="$ST/$f"; N="$D/addin/$f"
        [ -f "$N" ] && ! cmp -s "$N" "$A" || continue
        case "$f" in *.so|*.sh) m=755 ;; *) m=644 ;; esac
        cp "$N" "$A.new" && chmod $m "$A.new" && mv "$A.new" "$A" && [ "$f" = openmpc-pm-shim.so ] && echo addin
        rm -f "$A.new"
    done
fi
[ "${1:-}" != addin ] || exit 0
if command -v systemd-run >/dev/null 2>&1; then
    systemd-run --collect --quiet /bin/sh -c 'sleep 2; exec /bin/sh "$1"' _ "$D/pm-app-start.sh"
else
    (sleep 2; sh "$D/pm-app-start.sh") >/dev/null 2>&1 &
fi
