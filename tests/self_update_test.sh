#!/bin/sh
# Host test of shim/app/pm-self-update.sh with a fake systemd-run: the add-in is replaced only when it differs, and the new start script is
# asked for in a unit of its own.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
mkdir -p "$W/app/addin" "$W/state" "$W/bin"
cp "$here/shim/app/pm-self-update.sh" "$W/app/"
printf '#!/bin/sh\necho "$*" >> "%s/calls"\n' "$W" > "$W/bin/systemd-run"; chmod +x "$W/bin/systemd-run"
export PM_UNAME=aarch64
run() { PATH="$W/bin:$PATH" PM_STATE="$W/state" PM_BETA_STATE="$W/beta" sh "$W/app/pm-self-update.sh"; }
echo old > "$W/state/openmpc-pm-shim.so"; echo new > "$W/app/addin/openmpc-pm-shim.so"
[ "$(run)" = addin ] && [ "$(cat "$W/state/openmpc-pm-shim.so")" = new ] && [ ! -e "$W/state/openmpc-pm-shim.so.new" ] || { echo "FAIL: the new add-in"; exit 1; }
[ -z "$(run)" ] || { echo "FAIL: the same add-in again"; exit 1; }
rm "$W/state/openmpc-pm-shim.so"; [ -z "$(run)" ] && [ ! -e "$W/state/openmpc-pm-shim.so" ] || { echo "FAIL: none installed, none added"; exit 1; }
[ "$(grep -c "$W/app/pm-app-start.sh" "$W/calls")" = 3 ] || { echo "FAIL: the start script"; cat "$W/calls"; exit 1; }
echo old > "$W/state/openmpc-pm-shim.so"; cp "$W/app/addin/openmpc-pm-shim.so" "$W/state/openmpc-pm-shim.so"; echo old > "$W/state/pm-app-remove.sh"; echo new > "$W/app/addin/pm-app-remove.sh"
[ -z "$(run)" ] && [ "$(cat "$W/state/pm-app-remove.sh")" = new ] || { echo "FAIL: a changed add-in script alone is copied, with no word of the library"; exit 1; }
echo old > "$W/state/openmpc-pm-shim.so"; n=$(grep -c . "$W/calls")
[ "$(PM_STATE="$W/state" sh "$W/app/pm-self-update.sh" addin)" = addin ] && cmp -s "$W/app/addin/openmpc-pm-shim.so" "$W/state/openmpc-pm-shim.so" && [ "$(grep -c . "$W/calls")" = "$n" ] || { echo "FAIL: the add-in alone, nothing started"; exit 1; }
mkdir -p "$W/app/armv7/addin"; echo new32 > "$W/app/armv7/addin/openmpc-pm-shim.so"
[ "$(PM_UNAME=armv7l run)" = addin ] && [ "$(cat "$W/state/openmpc-pm-shim.so")" = new32 ] || { echo "FAIL: a Gen1 or Force takes the add-in in armv7/"; exit 1; }
# the 3.0 beta's add-in (another folder): this version's installer is run once, to take it out and install here
mkdir -p "$W/beta"; : > "$W/beta/openmpc-pm-shim.so"; printf 'echo "$*" >> "%s/installed"; rm -rf "%s/beta"\n' "$W" "$W" > "$W/app/addin/install.sh"; rm "$W/state/openmpc-pm-shim.so"
[ "$(run)" = addin ] && [ "$(cat "$W/installed")" = "-y -n" ] && [ -z "$(run)" ] || { echo "FAIL: the beta's add-in is replaced by the installer"; exit 1; }
echo "self_update_test OK"
