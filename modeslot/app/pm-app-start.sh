#!/bin/sh
# Plugin Manager app: start the Manager's daemon, which draws the "Plugin Manager" mode slot's page and serves the web
# page on port 8790. modeslot.so runs this, detached, each time MPC starts (it sits next to the library in
# /data/mpc-addins/<id>/). Steps:
#   1. unpack the skin (pm-skin.tar) into /run/openmpc-pm-app, once per boot or when the addin was updated, and lay the
#      thumbnail pack the Manager kept in thumbs/ over it (DESIGN.md 6c; checked whole, else the skin stays as packaged);
#      a daemon already drawing the old skin is stopped first, so it starts again on the new one. The skin in place is
#      the theme APPLY saved in this folder ("theme": light, the default, or dark)
#   2. if this daemon already runs (unit openmpc-pm-app), nothing more to do
#   3. otherwise stop the Plugin Manager plugin's own background server, if it runs (unit openmpc-pm-daemon, a transient
#      unit on Gen2, a persistent one on Gen1 and Force: the app wins, one daemon only, as both use port 8790 and the
#      same work folder) and start this one in its own unit
D=$(cd "$(dirname "$0")" && pwd)
R=/run/openmpc-pm-app
U=openmpc-pm-app
PLUGIN_UNIT=openmpc-pm-daemon
BIN="$D/openmpc-pm-daemon"
log() { echo "pm-app: $*" >&2; }
[ -x "$BIN" ] || { log "no $BIN"; exit 1; }

mkdir -p "$R"
P="$D/thumbs"; S="$R/Plugin Skins"
theme=$(cat "$D/theme" 2>/dev/null); [ "$theme" = dark ] || theme=light   # the choice APPLY saved (SETTINGS THEME)
unpack() {   # the packaged skins, with the chosen one in place as "Plugin Skins"
    tar xf "$D/pm-skin.tar" -C "$R" || return 1
    [ "$theme" = dark ] && [ -d "$S.dark" ] || return 0
    rm -rf "$S" && cp -a "$S.dark" "$S"
}
want=$(cat "$P/rev" 2>/dev/null); have=$(cat "$S/.thumbs-rev" 2>/dev/null); misfit=$(cat "$R/thumbs.misfit" 2>/dev/null)
fresh=0
if [ ! -f "$R/skin.ok" ] || [ "$D/pm-skin.tar" -nt "$R/skin.ok" ]; then fresh=1; rm -f "$R/thumbs.misfit"; misfit=''; fi
if [ -d "$S.dark" ] && [ "$(cat "$S/.theme" 2>/dev/null || echo light)" != "$theme" ]; then fresh=1; rm -f "$R/thumbs.misfit"; misfit=''; fi
[ -n "$want" ] && [ "$want" != "$have" ] && [ "$want" != "$misfit" ] && fresh=1
if [ $fresh = 1 ]; then
    systemctl stop "$U" 2>/dev/null   # it reads the skin's id list and table once, at its start
    rm -rf "$S" "$S.dark" "$R/skin.ok" "$R/thumbs.new"
    unpack && touch "$R/skin.ok" || { log "could not unpack the skin"; exit 1; }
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
    systemd-run --unit="$U" --collect --quiet --setenv=PM_PAGE_SKIN="$R/Plugin Skins" "$BIN" && log "started $BIN"
else
    PM_PAGE_SKIN="$R/Plugin Skins" nohup "$BIN" >/dev/null 2>&1 &
    log "started $BIN (no systemd-run)"
fi
