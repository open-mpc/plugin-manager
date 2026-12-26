#!/bin/sh
# addin/replace-old.sh, the part of "Plugin Manager 3"'s install.sh that takes out the 2.x Plugin Manager App add-in (same folder) and the 3.0
# beta's add-in (pm-shim), keeping the theme and where the app is. Run as install.sh runs it: set -e, with its helpers.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
D="$W/pm-app"; B="$W/pm-shim"
fail() { echo "FAIL: $1"; cat "$W/calls"; ls -R "$W"; exit 1; }
uninst() {   # a stand-in uninstaller: records the call, removes the manifest and the library
    printf 'cd "$(dirname "$0")"; echo "uninstall ${PWD##*/} $*" >> "%s/calls"; rm -f addin.manifest "$0" theme app.dir modeslot.so; rmdir "$PWD" 2>/dev/null || true\n' "$W" > "$1/uninstall.sh"
}
new() { rm -rf "$D" "$B"; : > "$W/calls"; }
run() {
    sh -euc 'die() { echo "error: $*" >&2; exit 1; }; unit_with_preload() { :; }; ours() { :; }; SVC=acvs; UNIT=; DIR=$1; . "$2"' _ "$D" "$here/shim/addin/replace-old.sh" >/dev/null
}

new; run; [ ! -s "$W/calls" ] && [ ! -e "$D" ] || fail "nothing installed before: nothing done"

new; mkdir -p "$D"; printf 'ADDIN_ID=pm-app\nADDIN_SO=modeslot.so\n' > "$D/addin.manifest"; uninst "$D"; echo dark > "$D/theme"; run
grep -q "^uninstall pm-app -y -n -t $D" "$W/calls" && [ "$(cat "$D/theme")" = dark ] || fail "the 2.x add-in is taken out, the theme kept"

new; mkdir -p "$D"; printf 'ADDIN_ID=pm-app\nADDIN_SO=openmpc-pm-shim.so\n' > "$D/addin.manifest"; uninst "$D"; run
[ ! -s "$W/calls" ] || fail "an update of this add-in does not uninstall itself"

new; mkdir -p "$B"; uninst "$B"; echo /x/plugin-manager > "$B/app.dir"; echo dark > "$B/theme"; run
grep -q "^uninstall pm-shim" "$W/calls" && [ "$(cat "$D/app.dir")" = /x/plugin-manager ] && [ "$(cat "$D/theme")" = dark ] && [ ! -e "$B" ] || fail "the beta's add-in is taken out, its state kept"
echo "replace_old_test OK"
