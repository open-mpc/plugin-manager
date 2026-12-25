#!/bin/sh
# Build the Plugin Manager launcher app (MPC OS 3.11 and later): one zip with one folder, plugin-manager/, to put in <drive>/Launchers/
# (the Manager does it from the Apps shelf). One zip serves every MPC and Force (the catalog pins one download per app). The folder is the
# whole app: launcher.json and button.png for MPC's tile, pm-screen.sh (the tile's program), pm-app-start.sh, the skin and the fonts; then
# what is built per CPU: the daemon, the splash and addin/ (the display shim openmpc-pm-shim.so with the shared add-in installer, which
# the first run installs, one MPC restart), the 64-bit (Gen2) ones at the top and the 32-bit (Gen1, Force) ones in armv7/. The scripts pick
# by uname -m. The pinned Addin Restore script is for Gen2.
#   shim/package_launcher.sh [OUT_DIR]   (default OUT_DIR: dist; the version is PM_VERSION)
# Needs vst/build_themes.sh aarch64 (skin, page table, Gen2 daemon and splash), vst/build_daemon.sh armv7 and vst/build_splash.sh armv7;
# and MPC_VST (mpc-vst-plugins tools: release_addin.py, which packs each add-in).
set -eu
cd "$(dirname "$0")"
MPC_VST="${MPC_VST:-$(pwd)/../../mpc-vst-plugins}"
[ -f "$MPC_VST/tools/release_addin.py" ] || { echo "need an mpc-vst-plugins checkout (MPC_VST)" >&2; exit 1; }
VERSION=$(sed -n 's/^#define PM_VERSION "\(.*\)"/\1/p' ../src/manager.c)
OUT=$(cd "$(dirname "${1:-dist}")" 2>/dev/null && pwd)/$(basename "${1:-dist}")
DAEMON64=../vst/build/bgserver-aarch64/openmpc-pm-daemon; SPLASH64=../vst/build/bgserver-aarch64/openmpc-pm-splash
DAEMON32=../vst/build/daemon/openmpc-pm-daemon-armv7;     SPLASH32=../vst/build/splash/openmpc-pm-splash-armv7
SKIN=$(ls -d ../vst/build/skin/*/"Plugin Skins" 2>/dev/null | head -n 1)
[ -x "$DAEMON64" ] && [ -x "$SPLASH64" ] && [ -n "$SKIN" ] && [ -f "$SKIN/openmpc_page.txt" ] ||
    { echo "build the Manager first: vst/build_themes.sh aarch64 (daemon, skin, page table)" >&2; exit 1; }
[ -x "$DAEMON32" ] && [ -x "$SPLASH32" ] || { echo "build the 32-bit parts first: vst/build_daemon.sh armv7; vst/build_splash.sh armv7" >&2; exit 1; }
./build.sh test; ./build.sh; ./build.sh test32; ./build.sh arm
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
APP="$STAGE/app/plugin-manager"
python3 make_page.py --icon "$STAGE/icon.png" addin/openmpc-logo.png >/dev/null
# part <folder in the app> <daemon> <splash> <shim library>: what one CPU needs
part() {
    AD="$STAGE/addin-$4"
    mkdir -p "$1/addin" "$AD"
    # the add-in: the library, its stub, the remove script, and the shared installer around them
    cp "$4" "$AD/openmpc-pm-shim.so"
    cp addin/pm-shim-start.sh addin/pm-app-remove.sh addin/addin.manifest "$AD/"
    cp "$STAGE/icon.png" "$AD/icon.png"
    python3 "$MPC_VST/tools/release_addin.py" --dir "$AD" --version "$VERSION" --license MIT --repo open-mpc/plugin-manager \
        --about "The display shim of the Plugin Manager app: shows the Manager over MPC's own screen without stopping MPC, and starts its web page (port 8790) with MPC. MPC OS 3.11 and later." \
        --requires "The Plugin Manager launcher app (it installs this itself on its first run)." -o "$AD.zip.d" >/dev/null
    python3 -I -c 'import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' "$AD".zip.d/*.zip "$AD.unz"
    cp -a "$AD".unz/*/. "$1/addin/"
    cp "$2" "$1/openmpc-pm-daemon"
    cp "$3" "$1/openmpc-pm-splash"
}
part "$APP" "$DAEMON64" "$SPLASH64" src/openmpc-pm-shim.so
part "$APP/armv7" "$DAEMON32" "$SPLASH32" src/openmpc-pm-shim-armv7.so
# the app part, the same for both
cp app/pm-app-start.sh app/pm-screen.sh app/pm-self-update.sh app/uninstall.sh ../vst/TitilliumWeb-SemiBold.ttf ../vst/TitilliumWeb-Bold.ttf ../vst/OFL-TitilliumWeb.txt "$APP/"
[ -d "$SKIN.dark" ] || { echo "no dark skin beside $SKIN: build with vst/build_themes.sh" >&2; exit 1; }
# the daemon draws every screen itself (src/native.h): of the skin it needs the page table (the tabs, the values' names) and the theme marks, not
# the pictures (110 MB unpacked into RAM, up to 3.0)
tar cf "$APP/pm-skin.tar" --exclude='*.png' --exclude='*.svg' --exclude='TUI.json' -C "$(dirname "$SKIN")" "Plugin Skins" "Plugin Skins.dark"
cp "$STAGE/icon.png" "$APP/button.png"
printf '{\n "name": "Plugin Manager",\n "file32": "pm-screen.sh",\n "file64": "pm-screen.sh"\n}\n' > "$APP/launcher.json"
# Gen2: the Addin Restore patch script rides along, so the first run (app/pm-screen.sh) can install it without a network. The file is the one
# the catalog lists (patches.json: url and sha256), checked against that sha256; the sha256 is shipped beside it and pm-screen.sh runs the
# script only if it still matches.
PJ="${PM_PATCHES_JSON:-https://open-mpc.github.io/patches.json}"
read -r RURL RSHA <<EOF
$(curl -fsSL "$PJ" | python3 -I -c 'import json,sys; p=[x for x in json.load(sys.stdin)["patches"] if x["id"]=="addin-restore"][0]["script"]; print(p["url"], p["sha256"])')
EOF
[ -n "${RURL:-}" ] && [ -n "${RSHA:-}" ] || { echo "no addin-restore entry in $PJ" >&2; exit 1; }
curl -fsSL "$RURL" -o "$APP/addin-restore-patch.sh"
[ "$(sha256sum "$APP/addin-restore-patch.sh" | cut -d' ' -f1)" = "$RSHA" ] || { echo "addin-restore-patch.sh does not match the sha256 in patches.json" >&2; exit 1; }
echo "$RSHA" > "$APP/addin-restore.sha256"
mkdir -p "$OUT"
# "Plugin Manager 3", the add-in that brings the app to the 2.x Manager (which lists add-ins but cannot install a launcher app): the same display
# add-in, with the whole app folder packed beside it (addin/pm-shim-start.sh unpacks it at MPC's next start). One zip per CPU, as add-ins are.
# Its install.sh refuses MPC OS older than 3.11 (launcher apps do not exist there, and the 2.x Manager cannot tell from the catalog).
tar -C "$STAGE/app" -czf "$STAGE/pm-app-folder.tar.gz" plugin-manager
rm -f "$OUT"/Plugin-Manager-3-*-mpc-*.zip
for lib in src/openmpc-pm-shim.so src/openmpc-pm-shim-armv7.so; do
    AD="$STAGE/addin-$lib"; BD="$STAGE/bundle-$(basename "$lib")"
    cp -a "$AD" "$BD"
    cp "$STAGE/pm-app-folder.tar.gz" "$BD/"
    sed -i -e 's/^ADDIN_NAME=.*/ADDIN_NAME="Plugin Manager 3"/' -e 's/^ADDIN_FILES=.*/ADDIN_FILES="pm-shim-start.sh pm-app-remove.sh icon.png pm-app-folder.tar.gz"/' \
        -e 's/^ADDIN_DONE=.*/ADDIN_DONE="Plugin Manager 3 is in the mode menu after MPC starts: the page after the last page of modes. Enhancements (with Launchers ticked) must be on. MPC OS 3.11 and later."/' "$BD/addin.manifest"
    python3 "$MPC_VST/tools/release_addin.py" --dir "$BD" --version "$VERSION" --license MIT --repo open-mpc/plugin-manager --conflicts pm-app \
        --about "Plugin Manager 3: the new Manager as an app in the mode menu, for MPC OS 3.11 and later. Replaces the 2.x Plugin Manager." \
        --requires "MPC OS 3.11 or later, Enhancements on with Launchers ticked." -o "$BD.zip.d" >/dev/null
    python3 -I - "$BD".zip.d/*.zip "$OUT" <<'PY'
import hashlib, os, sys, zipfile
src, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(src) as z:
    infos = z.infolist()
    data = {i.filename: z.read(i) for i in infos}
top = infos[0].filename.split("/")[0]
check = b"""v=$(head -n 1 "${PM_OS_FILE:-/usr/share/Akai/SME0/VERSION}" 2>/dev/null)
case "$v" in [12].*|3.[0-9].*|3.10.*) echo "error: Plugin Manager 3 needs MPC OS 3.11 or later; this one has $v. Nothing was changed." >&2; exit 1 ;; esac
"""
mark = b'cd "$(dirname "$0")"\n'
s = data[top + "/install.sh"]
assert s.count(mark) == 1, "the shared installer changed: no place for the MPC OS check"
data[top + "/install.sh"] = s.replace(mark, mark + check)
sums = data[top + "/SHA256SUMS"].decode().splitlines()
data[top + "/SHA256SUMS"] = "".join("%s  %s\n" % (hashlib.sha256(data[top + "/install.sh"]).hexdigest(), "install.sh") if l.endswith("  install.sh") else l + "\n" for l in sums).encode()
dest = os.path.join(out, os.path.basename(src))
with zipfile.ZipFile(dest, "w", zipfile.ZIP_DEFLATED) as z:
    for i in infos:
        z.writestr(i, data[i.filename])
with open(dest + ".sha256", "w") as f:
    f.write("%s  %s\n" % (hashlib.sha256(open(dest, "rb").read()).hexdigest(), os.path.basename(dest)))
print(dest)
PY
done
ZIP="$OUT/Plugin-Manager-Launcher-$VERSION-mpc.zip"
rm -f "$ZIP"; python3 -I - "$STAGE/app" "$ZIP" <<'PY'
import os, sys, zipfile
root, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for d, _, files in sorted(os.walk(root)):
        for f in sorted(files):
            p = os.path.join(d, f)
            i = zipfile.ZipInfo.from_file(p, os.path.relpath(p, root))
            i.external_attr = (0o755 if os.access(p, os.X_OK) else 0o644) << 16   # the exec bit, for a drive that keeps it
            i.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(i, open(p, "rb").read())
PY
(cd "$OUT" && sha256sum "$(basename "$ZIP")" > "$(basename "$ZIP").sha256")
echo "$ZIP"; cat "$ZIP.sha256"
