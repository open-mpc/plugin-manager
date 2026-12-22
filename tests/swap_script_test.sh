#!/bin/sh
# Host test of modeslot/app/pm-screen.sh's choice between the display swap (MPC keeps running) and the full-screen mode (MPC stopped),
# and of the heartbeat loop, with a fake systemctl and systemd-run in the PATH and a fake pm-app-start.sh beside a copy of the script.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
mkdir -p "$W/app" "$W/bin" "$W/page"
cp "$here/modeslot/app/pm-screen.sh" "$W/app/"
printf '#!/bin/sh\nexit 0\n' > "$W/app/pm-app-start.sh"
# fake systemctl: MainPID of acvs from $W/mainpid; is-active for the swap unit from $W/swapactive; everything is logged
cat > "$W/bin/systemctl" <<'EOF'
#!/bin/sh
echo "systemctl $*" >> "$W/calls"
case "$1" in
show) cat "$W/mainpid" 2>/dev/null ;;
is-active) [ -f "$W/swapactive" ] && case "$*" in *openmpc-pm-swap*) exit 0 ;; esac; exit 3 ;;
esac
exit 0
EOF
cat > "$W/bin/systemd-run" <<'EOF'
#!/bin/sh
echo "systemd-run $*" >> "$W/calls"
EOF
chmod +x "$W/bin/systemctl" "$W/bin/systemd-run"
export W PATH="$W/bin:$PATH" PM_NO_APPLY_CHECK=1 PM_PAGE_DIR="$W/page" PM_MPC_EXE="$(readlink -f /bin/sh)"
fail=0
check() { if eval "$2"; then :; else echo "FAIL: $1"; echo "--- calls:"; cat "$W/calls" 2>/dev/null; fail=1; fi; }
run() { : > "$W/calls"; sh "$W/app/pm-screen.sh" "$@"; }
# a "MPC" whose exe is /bin/sh: our own shell's pid
mpc=$$
echo "$mpc" > "$W/mainpid"
# 1. no swap file: the full-screen mode
rm -f "$W/page/swap"; run
check "no shim: full screen (MPC stopped by the unit that runs 'run')" 'grep -q "openmpc-pm-screen" "$W/calls" && ! grep -q "openmpc-pm-swap" "$W/calls"'
# 2. the swap file names MPC's pid: the swap unit, MPC not stopped
echo "$mpc" > "$W/page/swap"; run
check "shim ready: the swap unit" 'grep -q "systemd-run.*openmpc-pm-swap" "$W/calls" && ! grep -q "systemd-run.*openmpc-pm-screen" "$W/calls"'
check "shim ready: MPC is not stopped" '! grep -q "systemctl stop acvs" "$W/calls"'
# 3. a swap file from an earlier MPC (another pid): full screen
echo 1 > "$W/page/swap"; run
check "stale swap file: full screen" 'grep -q "openmpc-pm-screen" "$W/calls" && ! grep -q "openmpc-pm-swap" "$W/calls"'
# 4. the page is already on show: nothing started
echo "$mpc" > "$W/page/swap"; : > "$W/swapactive"; run
check "already on show: no second unit" '! grep -q "^systemd-run" "$W/calls"'
rm -f "$W/swapactive"
# 5. the heartbeat: the file is there while the loop runs, and EXIT (the file removed) ends it and it stays gone
rm -f "$W/page/open"
sh "$W/app/pm-screen.sh" swap & hb=$!
i=0; while [ ! -e "$W/page/open" ] && [ $i -lt 20 ]; do sleep 0.1; i=$((i+1)); done
check "heartbeat: the open file appears" '[ -e "$W/page/open" ]'
sleep 1.3
check "heartbeat: still there" '[ -e "$W/page/open" ]'
rm -f "$W/page/open"
i=0; while kill -0 $hb 2>/dev/null && [ $i -lt 40 ]; do sleep 0.1; i=$((i+1)); done
check "heartbeat: ends after EXIT" '! kill -0 $hb 2>/dev/null'
check "heartbeat: the file stays gone" '[ ! -e "$W/page/open" ]'
[ $fail = 0 ] && echo "swap_script_test OK"
exit $fail
