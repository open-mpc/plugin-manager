#!/usr/bin/env bash
# The whole suite, its sections side by side as CI runs them (.github/workflows/plugin-manager.yml), for a machine with cores to spare.
#   MPC_VST=/path/to/mpc-vst-plugins tests/run_parallel.sh [jobs]     (default: one a core)
# Each section gets its own copy of the source tree, as the host steps of tests/run.sh write into it. The logs stay in the folder printed.
set -u
here="$(cd "$(dirname "$0")/.." && pwd)"
jobs="${1:-$(nproc)}"
out="$(mktemp -d /tmp/pm-par.XXXXXX)"
docker network inspect pm-tests-offline >/dev/null 2>&1 || docker network create --internal pm-tests-offline >/dev/null
sections="safety vst2 devices:1/4 devices:2/4 devices:3/4 devices:4/4 web pick theme addins closed devaddins links regress arch splash"   # the slowest first
start=$(date +%s)
printf '%s\n' $sections | xargs -P "$jobs" -I{} bash -c '
    s="$1"; here="$2"; out="$3"; n=$(echo "$s" | tr ":/" "__"); t=$(date +%s)
    mkdir -p "$out/$n" && tar -C "$here" --exclude=.git --exclude=vst/build -cf - . | tar -C "$out/$n" -xf -
    if ONLY="$s" bash "$out/$n/tests/run.sh" > "$out/$n.log" 2>&1; then r=ok; rm -rf "$out/$n" 2>/dev/null; else r=FAIL; fi
    echo "$r  $s  $(( $(date +%s) - t ))s"
' _ {} "$here" "$out" | tee "$out/results"
echo "total $(( $(date +%s) - start ))s; logs in $out"
! grep -q '^FAIL' "$out/results"
