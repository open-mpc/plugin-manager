#!/bin/sh
# Build the Plugin Manager app: an addin that is the whole Manager without the plugin. The shim (openmpc-pm-shim.so: the display swap, and it
# starts the daemon with MPC) is the library the add-in installer preloads; the tile is a launcher. Its own copy of the daemon (the engine, the web page on :8790 and the page
# shows) runs in the background-server unit, started by app/pm-app-start.sh each time MPC starts. Gen2, MPC 3.10.1 and 3.11.
#   shim/package_app.sh [OUT_DIR] [aarch64|armv7]     (default OUT_DIR: dist; default arch: aarch64 = Gen2; armv7 = Gen1
#   MPC and Force; the version is the Manager's, PM_VERSION)
# Needs vst/build_themes.sh aarch64 first (the skin and page table; the Gen2 daemon), and for armv7 also
# vst/build_daemon.sh armv7 and vst/build_splash.sh armv7; and MPC_VST (mpc-vst-plugins tools), as package.sh.
set -eu
cd "$(dirname "$0")"
MPC_VST="${MPC_VST:-$(pwd)/../../mpc-vst-plugins}"
[ -f "$MPC_VST/tools/release_addin.py" ] || { echo "need an mpc-vst-plugins checkout (MPC_VST)" >&2; exit 1; }
VERSION=$(sed -n 's/^#define PM_VERSION "\(.*\)"/\1/p' ../src/manager.c)
OUT=$(cd "$(dirname "${1:-dist}")" 2>/dev/null && pwd)/$(basename "${1:-dist}")
ARCH=${2:-aarch64}
case "$ARCH" in
aarch64) DAEMON=../vst/build/bgserver-aarch64/openmpc-pm-daemon; SPLASH=../vst/build/bgserver-aarch64/openmpc-pm-splash ;;
armv7)   DAEMON=../vst/build/daemon/openmpc-pm-daemon-armv7;     SPLASH=../vst/build/splash/openmpc-pm-splash-armv7 ;;
*) echo "arch: aarch64 or armv7" >&2; exit 1 ;;
esac
SKIN=$(ls -d ../vst/build/skin/*/"Plugin Skins" 2>/dev/null | head -n 1)
[ -x "$DAEMON" ] && [ -x "$SPLASH" ] && [ -n "$SKIN" ] && [ -f "$SKIN/openmpc_page.txt" ] ||
    { echo "build the Manager first: vst/build_themes.sh aarch64 (daemon, skin, page table)" >&2; exit 1; }
case "$ARCH" in
aarch64) ./build.sh test; ./build.sh; SO=src/openmpc-pm-shim.so ;;
armv7)   ./build.sh test32; ./build.sh arm; SO=src/openmpc-pm-shim-armv7.so ;;
esac
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
cp "$SO" "$STAGE/openmpc-pm-shim.so"
cp "$DAEMON" "$STAGE/openmpc-pm-daemon"
cp "$SPLASH" "$STAGE/openmpc-pm-splash"
cp app/pm-app-start.sh app/pm-screen.sh app/pm-app-remove.sh ../vst/TitilliumWeb-SemiBold.ttf ../vst/TitilliumWeb-Bold.ttf \
   ../vst/OFL-TitilliumWeb.txt "$STAGE/"
[ -d "$SKIN.dark" ] || { echo "no dark skin beside $SKIN: build with vst/build_themes.sh" >&2; exit 1; }
tar cf "$STAGE/pm-skin.tar" -C "$(dirname "$SKIN")" "Plugin Skins" "Plugin Skins.dark"
python3 make_page.py --icon "$STAGE/icon.png" addin/openmpc-logo.png >/dev/null
# Gen2: the Addin Restore patch script rides along, so the first run (app/pm-screen.sh) can install it without a network. The file is the one
# the catalog lists (patches.json: url and sha256), checked against that sha256; the sha256 is shipped beside it and pm-screen.sh runs the
# script only if it still matches.
cp app/addin.manifest "$STAGE/"
if [ "$ARCH" = aarch64 ]; then
    PJ="${PM_PATCHES_JSON:-https://open-mpc.github.io/patches.json}"
    read -r RURL RSHA <<EOF
$(curl -fsSL "$PJ" | python3 -I -c 'import json,sys; p=[x for x in json.load(sys.stdin)["patches"] if x["id"]=="addin-restore"][0]["script"]; print(p["url"], p["sha256"])')
EOF
    [ -n "${RURL:-}" ] && [ -n "${RSHA:-}" ] || { echo "no addin-restore entry in $PJ" >&2; exit 1; }
    curl -fsSL "$RURL" -o "$STAGE/addin-restore-patch.sh"
    [ "$(sha256sum "$STAGE/addin-restore-patch.sh" | cut -d' ' -f1)" = "$RSHA" ] || { echo "addin-restore-patch.sh does not match the sha256 in patches.json" >&2; exit 1; }
    echo "$RSHA" > "$STAGE/addin-restore.sha256"
    sed -i "s/^ADDIN_FILES=\"\(.*\)\"/ADDIN_FILES=\"\1 addin-restore-patch.sh addin-restore.sha256\"/" "$STAGE/addin.manifest"
fi
python3 "$MPC_VST/tools/release_addin.py" --dir "$STAGE" --version "$VERSION" --license MIT --repo open-mpc/plugin-manager \
    --about "The Open MPC Plugin Manager as an app: a Plugin Manager tile in MENU, full screen, and the web page on port 8790, without the plugin (Gen2, Gen1 MPC and Force: MPC OS 3.10.1 and 3.11.0, and later builds through Akai's launchers)." \
    --requires "MPC OS 3.10.1 or later for the tile. Addin Restore (PATCHES in the Plugin Manager, installed with this app by the Manager) so the app comes back after a reboot." \
    --conflicts modeslot \
    -o "$OUT"
