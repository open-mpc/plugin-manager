#!/bin/sh
# Host test of shim/app/pm-screen.sh's tile on a drive that allows no programs to run (MPC's USB sticks and SD cards are mounted noexec; user
# report, 2026-12-26: the tile went straight back to MPC): the app is copied to the internal storage and started from there. Stand-ins for
# systemctl, systemd-run and the start script; the mount table is a file.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
S="$W/media/MY STICK/Launchers/plugin-manager"; H="$W/data/openmpc-pm-app"
mkdir -p "$S/armv7/addin" "$S/addin" "$W/bin" "$W/page" "$W/st"
cp "$here/shim/app/pm-screen.sh" "$here/shim/app/uninstall.sh" "$S/"
printf '#!/bin/sh\necho "start $(cd "$(dirname "$0")" && pwd)" >> "$W/calls"\n' > "$S/pm-app-start.sh"
for f in openmpc-pm-daemon openmpc-pm-splash armv7/openmpc-pm-daemon armv7/openmpc-pm-splash addin/install.sh; do echo v1 > "$S/$f"; chmod 644 "$S/$f"; done
echo skin > "$S/pm-skin.tar"
for c in systemctl systemd-run; do printf '#!/bin/sh\necho "%s $*" >> "$W/calls"\n' $c > "$W/bin/$c"; chmod +x "$W/bin/$c"; done
printf '/dev/root / ext4 rw 0 0\n/dev/sdb1 %s vfat rw,nosuid,noexec 0 0\n' "$(printf '%s' "$W/media/MY STICK" | sed 's/ /\\040/g')" > "$W/mounts"
export W PATH="$W/bin:$PATH" PM_NO_APPLY_CHECK=1 PM_PAGE_DIR="$W/page" PM_UNAME=aarch64 PM_APP_HOME="$H" PM_STATE="$W/st" PM_MOUNTS="$W/mounts"
fail=0
check() { if eval "$2"; then :; else echo "FAIL: $1"; echo "--- calls:"; cat "$W/calls" 2>/dev/null; fail=1; fi; }
tap() { : > "$W/calls"; sh "$S/pm-screen.sh" >"$W/out" 2>&1; }
tap
check "copied to the internal storage" '[ -f "$H/plugin-manager/pm-skin.tar" ] && [ -f "$H/plugin-manager/armv7/openmpc-pm-daemon" ]'
check "the programs can run there" '[ -x "$H/plugin-manager/openmpc-pm-daemon" ] && [ -x "$H/plugin-manager/armv7/openmpc-pm-splash" ] && [ -x "$H/plugin-manager/addin/install.sh" ]'
check "started from the copy" 'grep -qx "start $H/plugin-manager" "$W/calls"'
check "and the screen from the copy" 'grep -q "^systemd-run .*$H/plugin-manager/pm-screen.sh. back" "$W/calls"'
# the Manager updated the copy itself since: the drive is unchanged, so the copy is kept
echo v2-self > "$H/plugin-manager/openmpc-pm-daemon"; tap
check "a newer copy is kept" '[ "$(cat "$H/plugin-manager/openmpc-pm-daemon")" = v2-self ]'
# a new version put on the drive by hand replaces it, and the old daemon is stopped
echo v3 > "$S/openmpc-pm-daemon"; tap
check "the drive changed: copied again" '[ "$(cat "$H/plugin-manager/openmpc-pm-daemon")" = v3 ] && grep -q "^systemctl stop openmpc-pm-app" "$W/calls"'
# the x bit set (a shell run by root may not look at the mount): the mount table still says no
chmod 755 "$S/openmpc-pm-daemon"; rm -rf "$H"; tap
check "noexec is read from the mount table" 'grep -qx "start $H/plugin-manager" "$W/calls"'
# a drive that does allow programs: run where it is, nothing copied
rm -rf "$H"; sed -i 's/,noexec//' "$W/mounts"; tap
check "exec allowed: no copy" '[ ! -e "$H" ] && grep -qx "start $S" "$W/calls"'
# removed from inside the Manager (the copy's uninstall.sh): the copy and the folder on the drive both go
sed -i 's/nosuid/nosuid,noexec/' "$W/mounts"; tap; sh "$H/plugin-manager/uninstall.sh" >/dev/null 2>&1
check "uninstall removes the copy and the drive's folder" '[ ! -e "$H" ] && [ ! -e "$S" ]'
[ $fail = 0 ] && echo "drive_copy_test OK"
exit $fail
