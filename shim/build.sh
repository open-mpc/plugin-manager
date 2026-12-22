#!/bin/sh
# Build openmpc-pm-shim.so (src/) for Gen2 (aarch64) and openmpc-pm-shim-armv7.so for Gen1 MPC and Force (32-bit ARM), and run the offline
# tests under qemu.
#   ./build.sh          Gen2 library (src/openmpc-pm-shim.so); includes ../../src/pmtouch.h, mounted at /src
#   ./build.sh arm      32-bit library (src/openmpc-pm-shim-armv7.so)
#   ./build.sh test     the library against a stand-in "MPC" program (Docker + qemu binfmt)
#   ./build.sh test32   the same on 32-bit ARM
set -eu
cd "$(dirname "$0")"
IMG=arm64v8/gcc:12-bookworm
IMG32=arm32v7/gcc:12-bookworm
FLAGS='-O2 -Wall -Wextra -std=gnu11 -fPIC -fvisibility=hidden'
FLAGS32="$FLAGS -marm"
# What the stand-in "MPC" run checks: the library is silent in a program that is not MPC and with OMM_DISABLE; in MPC it runs
# pm-app-start.sh next to itself once (OMM_SLOT=refused, no LD_PRELOAD) and, with OMM_NO_APP, not at all.
CHECK='mkdir -p /tmp/x /tmp/lib && echo "int main(void){return 0;}" > /tmp/x/m.c && gcc /tmp/x/m.c -o /tmp/x/MPC && cp /tmp/x/MPC /tmp/x/other &&
 cp /tmp/pm.so /tmp/lib/openmpc-pm-shim.so && printf "echo \$OMM_SLOT:\${LD_PRELOAD:-none} > /tmp/start.out\n" > /tmp/lib/pm-app-start.sh && rm -f /tmp/start.out &&
 test -z "$(LD_PRELOAD=/tmp/lib/openmpc-pm-shim.so /tmp/x/other 2>&1)" && test ! -e /tmp/start.out &&
 test -z "$(OMM_DISABLE=1 LD_PRELOAD=/tmp/lib/openmpc-pm-shim.so /tmp/x/MPC 2>&1)" && test ! -e /tmp/start.out &&
 test -z "$(OMM_NO_APP=1 OMM_NO_SWAP=1 LD_PRELOAD=/tmp/lib/openmpc-pm-shim.so /tmp/x/MPC 2>&1)" && test ! -e /tmp/start.out &&
 LD_PRELOAD=/tmp/lib/openmpc-pm-shim.so /tmp/x/MPC 2>&1 | grep -q "^pm-shim: started /tmp/lib/pm-app-start.sh" &&
 for i in 1 2 3 4 5 6 7 8 9 10; do test -s /tmp/start.out && break; sleep 0.3; done && test "$(cat /tmp/start.out)" = refused:none &&
 echo "constructor: starts the app once in MPC (OMM_SLOT=refused, no LD_PRELOAD), silent for other programs, OMM_DISABLE and OMM_NO_APP"'

case "${1:-}" in
test)
    docker run --rm --user "$(id -u):$(id -g)" --platform linux/arm64 -v "$PWD/src":/b -v "$PWD/../src":/src:ro -w /b $IMG bash -euc \
        "gcc $FLAGS -shared dispswap.c -o /tmp/pm.so -ldl -lpthread && $CHECK"
    ;;
test32)
    docker run --rm --user "$(id -u):$(id -g)" --platform linux/arm/v7 -v "$PWD/src":/b -v "$PWD/../src":/src:ro -w /b $IMG32 bash -euc \
        "gcc $FLAGS32 -shared dispswap.c -o /tmp/pm.so -ldl -lpthread && $CHECK"
    ;;
arm)
    docker run --rm --user "$(id -u):$(id -g)" --platform linux/arm/v7 -v "$PWD/src":/b -v "$PWD/../src":/src:ro -w /b $IMG32 bash -euc \
        "gcc $FLAGS32 -shared -Wl,-z,now,-z,relro dispswap.c -o openmpc-pm-shim-armv7.so -ldl -lpthread && strip openmpc-pm-shim-armv7.so"
    ;;
*)
    docker run --rm --user "$(id -u):$(id -g)" --platform linux/arm64 -v "$PWD/src":/b -v "$PWD/../src":/src:ro -w /b $IMG bash -euc \
        "gcc $FLAGS -shared -Wl,-z,now,-z,relro dispswap.c -o openmpc-pm-shim.so -ldl -lpthread && strip openmpc-pm-shim.so"
    ;;
esac
