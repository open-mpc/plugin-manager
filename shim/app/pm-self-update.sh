#!/bin/sh
# Run by the Manager after it has put a new version of its own launcher folder in place (manager.c do_tool). The new folder's script:
#   1. the display add-in: each of its files that differs from the installed one is copied over it (written beside, then renamed, as MPC
#      has the old library mapped). A new library is loaded at MPC's next start: prints "addin" then.
#      "pm-self-update.sh addin" does only this: pm-app-start.sh asks for it, so that a folder copied over by hand brings its add-in too.
#   2. the daemon still running is the old one, its file gone: the new one is started, from a unit of its own so that stopping the old
#      daemon's unit does not stop this.
D=$(cd "$(dirname "$0")" && pwd)
# One folder for every MPC and Force: the 64-bit (Gen2) programs and add-in are at its top, the 32-bit (Gen1, Force) ones in armv7/.
B=$D; [ "${PM_UNAME:-$(uname -m)}" = aarch64 ] || B=$D/armv7
ST=${PM_STATE:-/data/mpc-addins/pm-app}
# The 3.0 beta's add-in had another folder (pm-shim): this version's installer takes it out and puts the add-in where it belongs.
BETA=${PM_BETA_STATE:-/data/mpc-addins/pm-shim}
if [ -f "$BETA/openmpc-pm-shim.so" ] && [ -f "$B/addin/install.sh" ]; then
    sh "$B/addin/install.sh" -y -n >/dev/null 2>&1 && echo addin
fi
if [ -f "$ST/openmpc-pm-shim.so" ]; then   # installed: else there is nothing to keep up to date
    for f in openmpc-pm-shim.so pm-shim-start.sh pm-app-remove.sh addin.manifest icon.png; do
        A="$ST/$f"; N="$B/addin/$f"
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
