#!/bin/sh
# pm-shim-start.sh with a packed app beside it ("Plugin Manager 3", the add-in the 2.x Manager installs): the app goes into Launchers on the content
# drive, app.dir names it, the Addin Restore step runs once; an app already there is left as it is.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
mkdir -p "$W/src/plugin-manager"
printf 'echo "start $*" >> "%s/calls"\n' "$W" > "$W/src/plugin-manager/pm-app-start.sh"
printf 'echo "screen $*" >> "%s/calls"\n' "$W" > "$W/src/plugin-manager/pm-screen.sh"
echo '{"name": "Plugin Manager"}' > "$W/src/plugin-manager/launcher.json"
tar -C "$W/src" -czf "$W/app.tar.gz" plugin-manager
new() {   # a fresh add-in folder and content drive
    rm -rf "$W/addin" "$W/nvme" "$W/calls"; mkdir -p "$W/addin" "$W/nvme/MPC Documents"; : > "$W/calls"
    cp "$here/shim/addin/pm-shim-start.sh" "$W/addin/"; cp "$W/app.tar.gz" "$W/addin/pm-app-folder.tar.gz"
}
run() { PM_CONTENT_ROOTS="$W/nowhere $W/nvme" sh "$W/addin/pm-shim-start.sh"; }
F="$W/nvme/Launchers/plugin-manager"
fail() { echo "FAIL: $1"; cat "$W/calls"; ls -R "$W/nvme" "$W/addin"; exit 1; }

new; run
[ -f "$F/launcher.json" ] && [ "$(cat "$W/addin/app.dir")" = "$F" ] && [ ! -e "$W/addin/pm-app-folder.tar.gz" ] && [ ! -e "$W/nvme/.pm-app.new" ] || fail "the app is unpacked and recorded"
[ "$(cat "$W/calls")" = "screen restore
start " ] || fail "Addin Restore, then the app starts"
: > "$W/calls"; run; [ "$(cat "$W/calls")" = "start " ] || fail "the next start only starts the app"

new; mkdir -p "$W/card/plugin-manager"; cp "$W/src/plugin-manager/pm-app-start.sh" "$W/card/plugin-manager/"; echo "$W/card/plugin-manager" > "$W/addin/app.dir"; run
[ "$(cat "$W/addin/app.dir")" = "$W/card/plugin-manager" ] && [ ! -e "$F" ] && [ ! -e "$W/addin/pm-app-folder.tar.gz" ] || fail "an app on a card is left as it is"

new; mkdir -p "$F"; echo mine > "$F/notes.txt"; run   # a folder of that name that is not the app: nothing of it is touched, the pack is kept
[ "$(cat "$F/notes.txt")" = mine ] && [ -f "$W/addin/pm-app-folder.tar.gz" ] && [ ! -e "$F/plugin-manager" ] && [ ! -s "$W/calls" ] || fail "someone else's folder is not touched"

new; rmdir "$W/nvme/MPC Documents"; run
[ -f "$W/addin/pm-app-folder.tar.gz" ] && [ ! -e "$F" ] || fail "no content drive: kept for the next start"

new; mkdir -p "$F"; printf '# ST=/data/mpc-addins/pm-shim\n' > "$F/pm-app-start.sh"; echo "$F" > "$W/addin/app.dir"; run   # the 3.0 beta's app is replaced
[ -f "$F/launcher.json" ] && ! grep -q pm-shim "$F/pm-app-start.sh" && [ ! -e "$W/addin/pm-app-folder.tar.gz" ] && grep -q "screen restore" "$W/calls" || fail "the beta's app is replaced"
echo "bundle_start_test OK"
