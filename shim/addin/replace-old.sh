# (inserted into the add-in's install.sh by shim/patch_installer.py)
# The 2.x "Plugin Manager App" add-in had this add-in's folder: its own uninstaller takes it out first (its library leaves MPC's preload, what
# it installed goes). The 3.0 beta's add-in had a folder of its own, pm-shim: taken out too. The theme and the app's place are kept.
PM_THEME=$(cat "$DIR/theme" 2>/dev/null || true)
if grep -q '^ADDIN_SO=modeslot\.so' "$DIR/addin.manifest" 2>/dev/null; then
    echo "  replacing the 2.x Plugin Manager App"
    sh "$DIR/uninstall.sh" -y -n -t "$DIR" >/dev/null || die "the 2.x Plugin Manager App could not be removed"
    UNIT=$(unit_with_preload "$SVC" "$(ours "$SVC")")
fi
PM_BETA=$(dirname "$DIR")/pm-shim
if [ -f "$PM_BETA/uninstall.sh" ]; then
    echo "  replacing the add-in of the 3.0 beta"
    mkdir -p "$DIR"
    [ -f "$DIR/app.dir" ] || cp "$PM_BETA/app.dir" "$DIR/app.dir" 2>/dev/null || true
    [ -n "$PM_THEME" ] || PM_THEME=$(cat "$PM_BETA/theme" 2>/dev/null || true)
    sh "$PM_BETA/uninstall.sh" -y -n -t "$PM_BETA" >/dev/null || echo "warning: the beta's add-in did not uninstall" >&2
    UNIT=$(unit_with_preload "$SVC" "$(ours "$SVC")")
fi
if [ -n "$PM_THEME" ]; then mkdir -p "$DIR"; echo "$PM_THEME" > "$DIR/theme"; fi
