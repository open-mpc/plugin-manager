#!/bin/sh
# The shim runs this each time MPC starts (it sits next to openmpc-pm-shim.so in /data/mpc-addins/pm-shim). The Plugin Manager app is a
# launcher app, a folder in <drive>/Launchers/ that can be anywhere MPC looks for launchers; its start script records the folder in app.dir.
# Nothing to start (the app was removed, or never run yet): nothing happens.
D=$(cd "$(dirname "$0")" && pwd)
A=$(cat "$D/app.dir" 2>/dev/null)
[ -n "$A" ] && [ -f "$A/pm-app-start.sh" ] && exec /bin/sh "$A/pm-app-start.sh"
exit 0
