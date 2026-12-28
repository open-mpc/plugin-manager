# Section devaddins of tests/run.sh, which sources it in the container: controller scripts with a helper (catalog-devices.json).
echo "== devaddins (offline fixture): controller scripts with a helper, in the Devices folder of MPC and on the Controllers shelf: the question before an install, install, update, removal"
DA="-DCATALOG_URL=\"file:///p/vst/build/tests/devaddins/catalog.json\" -DCATALOG_URL_FALLBACK=\"\" -DCONTROLLERS_URL=\"file:///p/vst/build/tests/devaddins/controllers.json\" -DPATCHES_URL=\"file:///p/vst/build/tests/patches.json\" -DPATCHES_URL_FALLBACK=\"\""
gcc $SAN -DFS_ANY=1 $DA -std=gnu11 -w src/manager.c tests/drive.c -lpthread -ldl -o /tmp/drive_devaddins
gcc $SAN -DFS_ANY=1 $DA -std=gnu11 -w tests/devaddins_view_test.c -lpthread -ldl -lm -o /tmp/devaddins_view
export PM_MPC_OS=3.11.0.12
fail() { cat /tmp/devaddins.out; tail -n 5 /tmp/openmpc-pm/manager.log; echo "FAIL devaddins: $1"; exit 1; }
has() { grep -qF -- "$1" /tmp/devaddins.out || fail "no line: $1"; }
hasnt() { ! grep -qF -- "$1" /tmp/devaddins.out || fail "$1"; }
line() { grep -E "^$1:" /tmp/devaddins.out | head -n 1; }
go() { /tmp/drive_devaddins devaddins "$@" > /tmp/devaddins.out; }
applied() { DEVICES_INSTALL_TEST=1 MPC_TEST_OSV=3.11.0.12 sh /tmp/openmpc-pm/apply.sh; }   # test mode: the container is not an MPC
DOCS="/nvme/MPC Documents"; D="$DOCS/Devices"
devaddins_device() {   # Old Pad 1.0.0 installed by its own installer, with a script the user changed and a file of their own; another script beside it
  rm -rf /media /sdcard /nvme /synths /data /storage /tmp/openmpc-pm /tmp/pm-mounts /tmp/dev-old; mkdir -p /media
  sh tests/devices/gen2-3101-vst2.sh
  rm -rf "/nvme/Synths/"*" - VST - "*   # its old installs would queue a move to VST2 Plugins
  mkdir -p "$DOCS" /sdcard "/sdcard/MPC Documents"
  mkdir /tmp/dev-old; (cd /tmp/dev-old && python3 -c "import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall()" /p/vst/build/tests/devaddins/Old-Pad-1.0.0-mpc-armv7.zip)
  DEVICES_INSTALL_TEST=1 MPC_TEST_OSV=3.11.0.12 sh /tmp/dev-old/Old-Pad-1.0.0/install.sh -y -n -t "$D" > /dev/null
  echo "-- mine" > "$D/Old-Pad/oldPad.lua"; echo note > "$D/Old-Pad/notes.txt"; echo "-- other" > "$D/other.lua"
}
devaddins_device; go install
for s in "[Pad One src=0 Runs a program as root  ·  by acme]" "[Lib Pad src=0 Includes a native library  ·  by acme]" "[Lua Pad src=0 Lua only  ·  by Fixture" "[Old Pad "; do
  line DISCOVER | grep -qF "$s" || fail "not on the Controllers shelf: $s"
done
line ADDINS | grep -q "Pad" && fail "listed with the add-ins"
for s in "[Step Thing src=0 Includes a native library  ·  by acme]" "[Dupe Thing src=0 Lua only  ·  by Fixture"; do
  line ADDINS | grep -qF "$s" || fail "not with the add-ins: $s"
done
line DISCOVER | grep -q "Thing" && fail "a script that maps no controller is on the Controllers shelf"
line ALL | grep -qF "[Openy " || fail "All is empty"; line ALL | grep -q "Pad" && fail "All lists what the shelf has"
line SEARCH | grep -qF "[Pad One src=0 Controller  ·  Runs a program as root" || fail "a search does not find it"
has "shelf: 5 controller scripts "
line INSTALLED | grep -qF "[Old Pad " || fail "Old Pad is not on INSTALLED"
line UPDATES | grep -qF "[Old Pad " || fail "Old Pad has no update"
for n in "Next Pad" Badfolder Preload Badid Badversion "Not Openy"; do hasnt "[$n "; done
has "detail: by acme  ·  Controller script  ·  control |RUNS A PROGRAM AS ROOT  ·  It works while UNVERIFIED CONTROLLER SCRIPTS is on (Preferences > Enhancements).|It asks the system for: network, runs programs| tested MPC One+  ·  MPC OS 3.11.0.12, 3.11.1"
has "INSTALL: cwarn=2 apply_state=0"
has "CANCEL: cwarn=0 state=1"
has "accepted: cwarn=0 state=4"
has "UPDATE: cwarn=0 state=5"
has "prepared: apply_state=3"
has "|Install to: $D| pick=0"
grep -qxF "devices folder: $D" /tmp/openmpc-pm/device.txt && grep -qxF "devices addin: old-pad 1.0.0 $D/Old-Pad" /tmp/openmpc-pm/device.txt || { cat /tmp/openmpc-pm/device.txt; fail "device.txt"; }
applied
grep -q "^pad-one|ok|install" /tmp/openmpc-pm/result && grep -q "^old-pad|ok|install" /tmp/openmpc-pm/result || { cat /tmp/openmpc-pm/result /tmp/openmpc-pm/apply.log; fail "not installed"; }
[ "$(ls -A "$D" | tr "\n" " ")" = "Old-Pad Pad-One other.lua " ] || { ls -A "$D"; fail "what is in Devices"; }
[ -x "$D/Pad-One/padhelper" ] && [ -f "$D/Pad-One/uninstall.sh" ] && [ "$(cat "$D/Old-Pad/oldPad.lua")" = "-- Old Pad 1.1.0" ] || fail "the installed files"
[ "$(cat "$D/Old-Pad/oldPad.lua.edited-1.0.0")" = "-- mine" ] && [ -f "$D/Old-Pad/notes.txt" ] || fail "the user files"
[ ! -e /data/mpc-addins ] && [ ! -e "/sdcard/MPC Documents/Devices" ] || fail "written outside Devices"
cp /tmp/openmpc-pm/result /tmp/result.keep; cp /tmp/pm-mounts /tmp/mounts.keep
echo "x /nvme exfat rw,noexec 0 0" >> /tmp/pm-mounts; go tabs; has "start: Last apply: 2 done. MPC may not run programs from that drive (noexec)."
cp /tmp/result.keep /tmp/openmpc-pm/result; cp /tmp/mounts.keep /tmp/pm-mounts
go remove   # the next start: the result, both installed, then a removal
has "start: Last apply: 2 done. Check that UNVERIFIED CONTROLLER SCRIPTS is on in MPC."
line INSTALLED | grep -qF "[Old Pad " && line INSTALLED | grep -qF "[Pad One " || fail "not listed as installed"
line UPDATES | grep -q "Pad" && fail "an update is still offered"
has "REMOVE: cwarn=0 state=6"
echo note > "$D/Pad-One/mine.txt"
applied
grep -q "^pad-one|ok|remove" /tmp/openmpc-pm/result || { cat /tmp/openmpc-pm/result /tmp/openmpc-pm/apply.log; fail "not removed"; }
[ "$(ls -A "$D/Pad-One")" = mine.txt ] && [ -f "$D/Old-Pad/oldPad.lua" ] || { ls -A "$D/Pad-One"; fail "a removal takes the files of the add-in and leaves the rest"; }
# a removal says which script the user changed; an update in the queue whose folder is gone is a new install, which asks
devaddins_device; go removeold; has "REMOVE: state=6 status=You changed oldPad.lua: removing Old Pad deletes your changes"
devaddins_device; go gone; has "UPDATE: state=5"; has "GONE: state=1"; has "AGAIN: cwarn=2"
# a helper that is only a library: said as such, on the card, in the question and on the page
devaddins_device; go library
has "detail: by acme  ·  Controller script  ·  control |INCLUDES A NATIVE LIBRARY  ·  It works while"; has "INSTALL: cwarn=2"
has "it includes a native library: accept the warning first"
grep -qE "\"id\":\"lib-pad\",[^}]*\"kind\":\"controller\"[^}]*\"root\":2," /tmp/devaddins.out || fail "a library on the web page"
/tmp/devaddins_view || fail "the screen"
# its folder copied into Devices by hand, as the website says for a device without this app: said at the tap, before MPC stops
devaddins_device; mkdir -p "$D/Pad-One"; echo "-- by hand" > "$D/Pad-One/padOne.lua"; go blocked
has "INSTALL: cwarn=0 apply_state=0 status=Devices/Pad-One is already there, not from this installer: move it away first"; has "after the page: state=1"
rm "$D/Pad-One/padOne.lua"; echo mine > "$D/Pad-One/padOne.lua.edited-1.0.0"; go install; has "accepted: cwarn=0 state=4"   # what an uninstall leaves is fine
# an installer that stops (a script of the same name somewhere else in Devices): what was there comes back, and it is reported
devaddins_device; echo "-- taken" > "$D/padone.lua"; go install; applied || true
grep -q "^pad-one|fail|" /tmp/openmpc-pm/result && [ ! -e "$D/Pad-One" ] && [ -f "$D/padone.lua" ] || { cat /tmp/openmpc-pm/result; fail "a refused install"; }
grep -q "^old-pad|ok|install" /tmp/openmpc-pm/result || fail "the other one was not updated"
# a file, or a link that leads nowhere, where the add-in would go: the installer refuses, and the rollback leaves it alone
devaddins_device; echo mine > "$D/Pad-One"; go install; applied || true
grep -q "^pad-one|fail|" /tmp/openmpc-pm/result && [ "$(cat "$D/Pad-One")" = mine ] || { cat /tmp/openmpc-pm/result; fail "a file in the way was removed"; }
devaddins_device; ln -s /nvme/gone "$D/Pad-One"; go install; applied || true
[ -L "$D/Pad-One" ] || { cat /tmp/openmpc-pm/result; fail "a link in the way was removed"; }
# a copy of the folder under another name is not the installed one
devaddins_device; for n in A-copy Old-Pad-backup zz; do cp -r "$D/Old-Pad" "$D/$n"; done; go tabs
[ "$(grep -c "^devices addin: " /tmp/openmpc-pm/device.txt)" = 1 ] && grep -qxF "devices addin: old-pad 1.0.0 $D/Old-Pad" /tmp/openmpc-pm/device.txt || { cat /tmp/openmpc-pm/device.txt; fail "a backup copy"; }
rm -rf "$D/Old-Pad"; go tabs; ! grep -q "^devices addin: " /tmp/openmpc-pm/device.txt && ! line INSTALLED | grep -qF "[Old Pad " || fail "a backup copy counts as installed"
# a big folder: no copy beside it, where the installer would find a second script of each name
devaddins_device; go install; PM_SNAP_KB=1 applied
grep -q "^old-pad|ok|install" /tmp/openmpc-pm/result && ! ls -A "$D" | grep -q "^\." || { cat /tmp/openmpc-pm/result; ls -A "$D"; fail "a big folder"; }
# a script that maps no controller installs from the Addins list, into Devices like the others; then it is under MANAGE, not offered again
devaddins_device; go addinscript
has "detail: by acme  ·  MPC script  ·  control"; has "INSTALL: cwarn=2"; has "accepted: state=4"
grep -qE "\"id\":\"step-thing\",[^}]*\"kind\":\"addin\"[^}]*\"root\":2," /tmp/devaddins.out || fail "not an addin on the web page"
applied; [ -f "$D/Step-Thing/stepThing.lua" ] || { cat /tmp/openmpc-pm/result /tmp/openmpc-pm/apply.log; fail "not installed from the Addins list"; }
go tabs; line ADDINS | grep -q "Step Thing" && fail "still offered once installed"; line MYADDINS | grep -qF "[Step Thing " || fail "not under MANAGE, Addins"
line INSTALLED | grep -q "Step Thing" && fail "installed, it is on the Controllers shelf"
# an update stays on the drive it is on
devaddins_device; mkdir -p "/sdcard/MPC Documents/Devices"; mv "$D/Old-Pad" "/sdcard/MPC Documents/Devices/"; go install
grep -F "/old-pad/" /tmp/openmpc-pm/apply.sh | grep -qF -- "-t '/sdcard/MPC Documents/Devices'" || { grep install.sh /tmp/openmpc-pm/apply.sh; fail "an update moved to another drive"; }
# a zip that is not the package of its entry, with nothing changed; no room; no documents folder
devaddins_device; go swapped; has "Swapped: is not the package its entry describes. Nothing on the MPC was changed."; hasnt "prepared: apply_state=3"
feed=vst/build/tests/devaddins/catalog-devices.json; cp $feed /tmp/catalog-devices.keep   # the right folder with another id
sed -i "s/\"folder\": \"Swapped\"/\"folder\": \"Pad-One\"/" $feed; devaddins_device; go swapped; cp /tmp/catalog-devices.keep $feed
has "Swapped: is not the package its entry describes. Nothing on the MPC was changed."
python3 - vst/build/tests/devaddins <<P   # such a package under an ordinary plugin
import hashlib, json, os, sys
d = sys.argv[1]
z = os.path.join(os.path.abspath(d), "Pad-One-1.0.0-mpc-armv7.zip")
text = open(d + "/catalog.json").read()
open("/tmp/catalog.keep", "w").write(text)
c = json.loads(text)
for v in next(p for p in c["plugins"] if p["name"] == "Openy")["versions"]:
    v.update(url="file://" + z, sha256=hashlib.sha256(open(z, "rb").read()).hexdigest(), size=os.path.getsize(z)); v.pop("assets", None)
json.dump(c, open(d + "/catalog.json", "w"))
P
devaddins_device; go ordinary; cp /tmp/catalog.keep vst/build/tests/devaddins/catalog.json
has "Openy: is not the package its entry describes. Nothing on the MPC was changed."
devaddins_device; PM_ADDINS_FREE_MB=0 go blocked; has "INSTALL: cwarn=0 apply_state=0 status=Not enough room on /nvme: needs"; has "after the page: state=1"
devaddins_device; rm -rf "$DOCS" "/sdcard/MPC Documents"; go blocked; has "INSTALL: cwarn=0 apply_state=0 status=Pad One needs an MPC Documents or Force Documents folder"; has "after the page: state=1"
# a card used in a Force and an MPC has both documents folders: a new install goes to the one MPC uses here
devaddins_device; mkdir -p "/nvme/Force Documents"; go tabs; grep -qxF "devices folder: $D" /tmp/openmpc-pm/device.txt || fail "MPC Documents beside Force Documents"
line INSTALLED | grep -qF "[Old Pad " || fail "MPC Documents beside Force Documents: Old Pad"
PM_MODEL=akai-force go tabs; grep -qxF "devices folder: /nvme/Force Documents/Devices" /tmp/openmpc-pm/device.txt || { cat /tmp/openmpc-pm/device.txt; fail "a Force"; }
! line INSTALLED | grep -qF "[Old Pad " || fail "a Force lists what is in MPC Documents"
# a unit with a user-storage drive: the drive the Lua-only scripts go to
devaddins_device; rm -rf "$DOCS" "/sdcard/MPC Documents"; mkdir -p "/storage/MPC Documents" "/data/UserData/MPC Documents"; go tabs
grep -qxF "devices folder: /storage/MPC Documents/Devices" /tmp/openmpc-pm/device.txt || { cat /tmp/openmpc-pm/device.txt; fail "/storage beside /data/UserData"; }
# the web page: the same question, answered in the request
devaddins_device; go web
[ "$(grep -c "it runs a program as root: accept the warning first" /tmp/devaddins.out)" = 2 ] || fail "the page queued it without an answer"
has "refused: state=1"
grep -qE "\"id\":\"pad-one\".*\"kind\":\"controller\".*\"closed\":0,\"root\":1,.*\"flags\":\"network, runs programs\".*\"state\":\"q_install\"" /tmp/devaddins.out || fail "web state"
# an older MPC OS: not offered, an installed one stays listed
devaddins_device; PM_MPC_OS=3.10.1 go tabs
! line DISCOVER | grep -q "Pad One" && line INSTALLED | grep -qF "[Old Pad " || fail "MPC OS 3.10.1"
! line UPDATES | grep -qF "[Old Pad " || fail "MPC OS 3.10.1: an update its installer refuses"
PM_MPC_OS=3.10.1 go web; has "not possible now: see the status line"; ! grep -qF "\"state\":\"q_install\"" /tmp/devaddins.out || fail "MPC OS 3.10.1: queued from the page"
# no catalog-devices.json: the open catalog alone
devaddins_device
mv vst/build/tests/devaddins/catalog-devices.json /tmp/catalog-devices.keep
go tabs; mv /tmp/catalog-devices.keep vst/build/tests/devaddins/catalog-devices.json
hasnt "[Pad One "; grep -qF "no controller scripts with a helper listed" /tmp/openmpc-pm/manager.log || fail "no log line"
cp vst/build/tests/devaddins/catalog-devices.json /tmp/catalog-devices.keep   # an empty answer, for both feeds
: > vst/build/tests/devaddins/catalog-devices.json; : > vst/build/tests/devaddins/catalog-closed.json
go tabs || fail "an empty feed"
mv /tmp/catalog-devices.keep vst/build/tests/devaddins/catalog-devices.json; rm vst/build/tests/devaddins/catalog-closed.json
has "DISCOVER:"; hasnt "[Pad One "
# its zip in local-plugins goes to the same place, after the same question
devaddins_device
mkdir -p /nvme/local-plugins; cp vst/build/tests/devaddins/Pad-One-1.0.0-mpc-armv7.zip /nvme/local-plugins/Local-pad.zip
go local
has "INSTALL: cwarn=2 apply_state=0"; has "prepared: apply_state=3"
applied
grep -q "^local-pad-one|ok|install" /tmp/openmpc-pm/result && [ -f "$D/Pad-One/padOne.lua" ] || { cat /tmp/openmpc-pm/result; fail "a local zip"; }
go tabs; line INSTALLED | grep -qF "[Pad One " || fail "a local zip is not listed as installed"
devaddins_device; mkdir -p /nvme/local-plugins
python3 - vst/build/tests/devaddins/Pad-One-1.0.0-mpc-armv7.zip /nvme/local-plugins/Local-pad.zip <<P
import json, sys, zipfile
a = zipfile.ZipFile(sys.argv[1])
with zipfile.ZipFile(sys.argv[2], "w") as b:
    for n in a.namelist():
        b.writestr(n, json.dumps({**json.loads(a.read(n)), "source": "closed"}) if n.count("/") == 1 and n.endswith("/mpc-plugin.json") else a.read(n))
P
go localweb; has "closed: state=1"; has "root: state=4"
[ ! -e /tmp/pwn ] || fail "a command from the catalog ran"
unset PM_MPC_OS
echo "devaddins OK"
