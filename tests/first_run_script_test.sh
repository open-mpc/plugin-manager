#!/bin/sh
# Host test of shim/app/pm-screen.sh's first run: the card, addin/install.sh -y -n, the Addin Restore patch on a Gen2 (only if not installed, only
# the pinned file), NOT NOW, and the cases where nothing is asked. Stand-ins for systemctl, the splash, install.sh and the patch script.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
mkdir -p "$W/app/addin" "$W/app/armv7/addin" "$W/bin" "$W/page" "$W/shimstate"; export PM_STATE="$W/shimstate"
cp "$here/shim/app/pm-screen.sh" "$W/app/"
printf '#!/bin/sh\nexit 0\n' > "$W/app/pm-app-start.sh"
cat > "$W/app/openmpc-pm-splash" <<'EOF'
#!/bin/sh
echo "splash $1" >> "$W/calls"
[ "$1" = --ask ] && exit "$(cat "$W/answer" 2>/dev/null || echo 0)"
exit 0
EOF
cat > "$W/app/addin/install.sh" <<'EOF'
#!/bin/sh
echo "install.sh $*" >> "$W/calls"
[ -f "$W/installfails" ] && exit 1
exit 0
EOF
sed 's/"splash \$1"/"splash32 $1"/' "$W/app/openmpc-pm-splash" > "$W/app/armv7/openmpc-pm-splash"   # the 32-bit part says so in the log
sed 's/install.sh \$\*/install32.sh $*/' "$W/app/addin/install.sh" > "$W/app/armv7/addin/install.sh"
chmod +x "$W/app/armv7/openmpc-pm-splash"
cat > "$W/app/addin-restore-patch.sh" <<'EOF'
#!/bin/sh
echo "restore $*" >> "$W/calls"
[ "$1" = status ] && echo "STATE state=$(cat "$W/state") supported=1"
exit 0
EOF
sha256sum "$W/app/addin-restore-patch.sh" | cut -d' ' -f1 > "$W/app/addin-restore.sha256"
cat > "$W/bin/systemctl" <<'EOF'
#!/bin/sh
echo "systemctl $*" >> "$W/calls"
case "$1" in show) case "$*" in *Environment*) cat "$W/env" 2>/dev/null ;; esac ;; esac
exit 0
EOF
chmod +x "$W/app/openmpc-pm-splash" "$W/app/addin/install.sh" "$W/app/addin-restore-patch.sh" "$W/bin/systemctl"
export W PATH="$W/bin:$PATH" PM_NO_APPLY_CHECK=1 PM_PAGE_DIR="$W/page" PM_UNAME=aarch64
fail=0
check() { if eval "$2"; then :; else echo "FAIL: $1"; echo "--- calls:"; cat "$W/calls" 2>/dev/null; fail=1; fi; }
run() { : > "$W/calls"; rm -f "$W/page/declined"; sh "$W/app/pm-screen.sh" run >/dev/null 2>&1; }
echo stock > "$W/state"; echo 0 > "$W/answer"; : > "$W/env"
# 1. first run, OK, Gen2, patch not installed: installs the add-in, then the patch, and ends without showing the page
run
check "asked" 'grep -q "splash --ask" "$W/calls"'
check "add-in installed without a restart" 'grep -q "^install.sh -y -n" "$W/calls"'
check "addin restore installed" 'grep -q "^restore install --confirmed" "$W/calls"'
check "no page after an install (MPC starts again)" '! grep -q "splash --page" "$W/calls"'
# 2. the patch already there: not installed again
echo patched > "$W/state"; run
check "patched: not installed again" '! grep -q "^restore install" "$W/calls" && grep -q "^install.sh -y -n" "$W/calls"'
# 3. an older patch: updated
echo old-patch > "$W/state"; run
check "old patch: updated" 'grep -q "^restore install --confirmed" "$W/calls"'
# 4. not the pinned file: not run, the add-in is still installed
echo stock > "$W/state"; echo "#" >> "$W/app/addin-restore-patch.sh"; run
check "unpinned patch script: not run" '! grep -q "^restore" "$W/calls" && grep -q "^install.sh -y -n" "$W/calls"'
sha256sum "$W/app/addin-restore-patch.sh" | cut -d' ' -f1 > "$W/app/addin-restore.sha256"
# 5. a Gen1 / Force (armv7): no patch step
PM_UNAME=armv7l run
check "armv7: no addin restore, the 32-bit add-in and splash" '! grep -q "^restore" "$W/calls" && grep -q "^install32.sh -y -n" "$W/calls" && ! grep -q "^install.sh" "$W/calls" && grep -q "splash32 --ask" "$W/calls"'
# 6. the installer fails: no restart-by-exit, the page is shown instead
touch "$W/installfails"; run
check "install failed: the page" 'grep -q "splash --page" "$W/calls" && ! grep -q "^restore" "$W/calls"'
rm -f "$W/installfails"
# 7. NOT NOW: nothing installed, the page, and not asked again this boot
echo 1 > "$W/answer"; run
check "NOT NOW: no install, the page" '! grep -q "^install.sh" "$W/calls" && grep -q "splash --page" "$W/calls"'
check "NOT NOW is remembered" '[ -e "$W/page/declined" ]'
: > "$W/calls"; sh "$W/app/pm-screen.sh" run >/dev/null 2>&1
check "declined: not asked again" '! grep -q "splash --ask" "$W/calls" && grep -q "splash --page" "$W/calls"'
# 8. the add-in is already in the preload: not asked
echo 0 > "$W/answer"; echo "LD_PRELOAD=/data/mpc-addins/pm-shim/openmpc-pm-shim.so" > "$W/env"; run
check "preloaded: not asked" '! grep -q "splash --ask" "$W/calls" && grep -q "splash --page" "$W/calls"'
: > "$W/env"
# 9. no installer in the folder: not asked
rm -f "$W/app/addin/install.sh"; run
check "no installer here: not asked" '! grep -q "splash --ask" "$W/calls" && grep -q "splash --page" "$W/calls"'
# 10. the first run records the app folder for the shim's stub before the add-in installs
check "app.dir names this folder" '[ "$(cat "$W/shimstate/app.dir")" = "$W/app" ]'
[ $fail = 0 ] && echo "first_run_script_test OK"
exit $fail
