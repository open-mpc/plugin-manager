#!/bin/sh
# Plugin Manager app (a launcher app, MPC OS 3.11 and later): start the Manager's daemon, which draws the page (shown by the display
# swap shim or by the full-screen mode) and serves the web page on port 8790. It lives in the app's folder, <drive>/Launchers/<id>/, and
# is run from there by the shim's stub (pm-shim-start.sh in the add-in folder, each time MPC starts) and by the tile (pm-screen.sh).
# What the app keeps (theme, thumbnails, app.dir) is in the add-in folder, $PM_STATE (default /data/mpc-addins/pm-app), not in the app's
# folder, so an update that replaces the folder loses nothing. Steps:
#   0. write the app's folder to $PM_STATE/app.dir: the stub and the Manager's engine find the app by it
#   1. unpack the skin (pm-skin.tar) into /run/openmpc-pm-app, once per boot or when the app was updated, and lay the
#      thumbnail pack the Manager kept in thumbs/ over it (DESIGN.md 6c; checked whole, else the skin stays as packaged);
#      a daemon already drawing the old skin is stopped first, so it starts again on the new one. The skin in place is
#      the theme APPLY saved ("theme": light, the default, or dark)
#   2. if this daemon already runs (unit openmpc-pm-app), nothing more to do
#   3. otherwise stop the Plugin Manager plugin's own background server, if it runs (unit openmpc-pm-daemon, a transient
#      unit on Gen2, a persistent one on Gen1 and Force: the app wins, one daemon only, as both use port 8790 and the
#      same work folder) and start this one in its own unit
D=$(cd "$(dirname "$0")" && pwd)
# One folder for every MPC and Force: the 64-bit (Gen2) programs and add-in are at its top, the 32-bit (Gen1, Force) ones in armv7/.
B=$D; [ "${PM_UNAME:-$(uname -m)}" = aarch64 ] || B=$D/armv7
# "pm-app-start.sh skin": only lay the skin again (the daemon calls it when the theme is switched, and keeps running)
ONLY_SKIN=''; [ "${1:-}" = skin ] && ONLY_SKIN=1
ST=${PM_STATE:-/data/mpc-addins/pm-app}
R=/run/openmpc-pm-app
U=openmpc-pm-app
PLUGIN_UNIT=openmpc-pm-daemon
BIN="$B/openmpc-pm-daemon"
log() { echo "pm-app: $*" >&2; }
[ -x "$BIN" ] || { log "no $BIN"; exit 1; }

mkdir -p "$R" "$ST"
[ "$(cat "$ST/app.dir" 2>/dev/null)" = "$D" ] || { echo "$D" > "$ST/app.dir.new" && mv "$ST/app.dir.new" "$ST/app.dir"; }

# a folder copied over by hand (a new version without the Manager's own update) may bring a newer display add-in: copied over the installed one,
# loaded at MPC's next start
[ -n "$ONLY_SKIN" ] || [ ! -f "$D/pm-self-update.sh" ] || [ "$(sh "$D/pm-self-update.sh" addin)" != addin ] || log "the display add-in was updated: restart MPC to load it"
mkdir -p "$R"   # taking out the 3.0 beta's add-in, just above, removes it

P="$ST/thumbs"; S="$R/Plugin Skins"
theme=$(cat "$ST/theme" 2>/dev/null); [ "$theme" = dark ] || theme=light   # the choice APPLY saved (SETTINGS THEME)
unpack() {   # the packaged skins, with the chosen one in place as "Plugin Skins"
    tar xf "$D/pm-skin.tar" -C "$R" || return 1
    [ "$theme" = dark ] && [ -d "$S.dark" ] || return 0
    rm -rf "$S" && cp -a "$S.dark" "$S"
}
want=$(cat "$P/rev" 2>/dev/null); have=$(cat "$S/.thumbs-rev" 2>/dev/null); misfit=$(cat "$R/thumbs.misfit" 2>/dev/null)
fresh=0
# skin.ok has the time of the skin file it was made from: a file dated ahead of this clock (the zip has no time zone) must not look new at every
# start, which stopped the daemon each time the page was opened
if [ ! -f "$R/skin.ok" ] || [ "$D/pm-skin.tar" -nt "$R/skin.ok" ]; then fresh=1; rm -f "$R/thumbs.misfit"; misfit=''; fi
if [ -d "$S.dark" ] && [ "$(cat "$S/.theme" 2>/dev/null || echo light)" != "$theme" ]; then fresh=1; rm -f "$R/thumbs.misfit"; misfit=''; fi
[ -n "$want" ] && [ "$want" != "$have" ] && [ "$want" != "$misfit" ] && fresh=1
if [ $fresh = 1 ]; then
    [ -n "$ONLY_SKIN" ] || systemctl stop "$U" 2>/dev/null   # it reads the skin's id list and table once, at its start
    rm -rf "$S" "$S.dark" "$R/skin.ok" "$R/thumbs.new"
    unpack && touch -r "$D/pm-skin.tar" "$R/skin.ok" || { log "could not unpack the skin"; exit 1; }
    if [ -n "$want" ] && [ -d "$P" ]; then
        t=$(cat "$S/.theme" 2>/dev/null || echo light)
        if [ -f "$P/$t/.thumbs-manifest" ] && cp -a "$S" "$R/thumbs.new" && { [ ! -d "$P/common" ] || cp -a "$P/common/." "$R/thumbs.new/"; } \
           && cp -a "$P/$t/." "$R/thumbs.new/" && (cd "$R/thumbs.new" && sha256sum -c .thumbs-manifest >/dev/null 2>&1) \
           && echo "$want" > "$R/thumbs.new/.thumbs-rev" && rm -rf "$S" && mv "$R/thumbs.new" "$S"; then
            log "thumbnail pack $want laid over the skin"
        else   # made for another skin (an older pack after an update of the app): the packaged skin, and not tried again until either changes
            rm -rf "$R/thumbs.new"; [ -d "$S" ] || { unpack || exit 1; }
            echo "$want" > "$R/thumbs.misfit"; log "thumbnail pack $want does not fit this skin: not used"
        fi
    fi
fi

[ -z "$ONLY_SKIN" ] || exit 0

pid=$(systemctl show -p MainPID --value "$U" 2>/dev/null)
if [ -n "$pid" ] && [ "$pid" != 0 ] && [ "$(readlink "/proc/$pid/exe")" = "$BIN" ]; then
    exit 0
fi
other=$(systemctl show -p MainPID --value "$PLUGIN_UNIT" 2>/dev/null)
if [ -n "$other" ] && [ "$other" != 0 ]; then
    log "stopping the plugin's background server in $PLUGIN_UNIT ($(readlink "/proc/$other/exe"))"
    systemctl stop "$PLUGIN_UNIT" 2>/dev/null
fi
systemctl stop "$U" 2>/dev/null
systemctl reset-failed "$U" 2>/dev/null
if command -v systemd-run >/dev/null 2>&1; then
    systemd-run --unit="$U" --collect --quiet --setenv=PM_PAGE_SKIN="$R/Plugin Skins" --setenv=PM_NATIVE=1 --setenv=PM_PAGE_FONTS="$D" "$BIN" && log "started $BIN"
else
    PM_PAGE_SKIN="$R/Plugin Skins" PM_NATIVE=1 PM_PAGE_FONTS="$D" nohup "$BIN" >/dev/null 2>&1 &
    log "started $BIN (no systemd-run)"
fi
