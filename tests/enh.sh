#!/bin/sh
# The Enhancements are off (External Plugin Support, or the master switch): MPC lists no plugins. The web page says so and offers to turn
# them back on; APPLY writes one step, first, that sets the two values to 1 in MPC.settings with MPC stopped (CRLF kept, nothing added).
# Called from the vst2 section of tests/run.sh, inside its container, with /tmp/drive_addins built.
set -e
S=/data/Settings/MPC/MPC.settings
fresh() { rm -rf /media /sdcard /nvme /synths /data /tmp/openmpc-pm /tmp/pm-mounts; mkdir -p /media; sh tests/devices/gen2-3101-vst2.sh && sh tests/addins.sh; }

echo "-- enhancements on: nothing to turn on"
fresh
/tmp/drive_addins enh > /tmp/enh-on.out 2>&1 || true
grep -qF '"enhoff":0,"reenable":0' /tmp/enh-on.out || { grep -o '"vst2":[^,]*,"enhoff[^,]*,"reenable[^,]*' /tmp/enh-on.out; echo "FAIL: nothing is off"; exit 1; }
grep -q "409 Conflict" /tmp/enh-on.out && grep -q "^nothing is switched off" /tmp/enh-on.out || { echo "FAIL: the request is refused when nothing is off"; exit 1; }
! grep -qF "item 'enh-on'" /tmp/openmpc-pm/apply.sh 2>/dev/null

for case in both vst2only master; do
  echo "-- enhancements off ($case)"
  fresh
  case $case in
    both)      sed -i 's/\(Enhancements.Enabled" val="\)1/\10/; s/\(Enhancements.VST2Support" val="\)1/\10/' $S ;;
    vst2only)  sed -i 's/\(Enhancements.VST2Support" val="\)1/\10/' $S ;;
    master)    sed -i 's/\(Enhancements.Enabled" val="\)1/\10/' $S ;;
  esac
  /tmp/drive_addins enh > /tmp/enh-off.out 2>&1 || true
  grep -qF '"enhoff":1,"reenable":0' /tmp/enh-off.out || { grep -o '"vst2":[^,]*,"enhoff[^,]*,"reenable[^,]*' /tmp/enh-off.out; echo "FAIL ($case): the page does not see them off"; exit 1; }
  grep -qF '"enhoff":1,"reenable":1' /tmp/enh-off.out || { echo "FAIL ($case): the request did not queue"; exit 1; }
  case $case in   # device.txt names each switch as MPC.settings has it
    vst2only) grep -q "^vst2: off" /tmp/openmpc-pm/device.txt && grep -q "^enhancements: on" /tmp/openmpc-pm/device.txt ;;
    master)   grep -q "^vst2: on" /tmp/openmpc-pm/device.txt && grep -q "^enhancements: off" /tmp/openmpc-pm/device.txt ;;
    both)     grep -q "^vst2: off" /tmp/openmpc-pm/device.txt && grep -q "^enhancements: off" /tmp/openmpc-pm/device.txt ;;
  esac || { grep -E "^(vst2|enhancements):" /tmp/openmpc-pm/device.txt; echo "FAIL ($case): device.txt"; exit 1; }
  A=/tmp/openmpc-pm/apply.sh
  grep -qF "echo '-- turn External Plugin Support back on'" $A && grep -qF "item 'enh-on'" $A || { echo "FAIL ($case): apply.sh has no step"; exit 1; }
  # the step as written, run for real on the fake MPC.settings (MPC "stopped": systemctl is a stub)
  grep "^item 'enh-on'" $A | sed "s/^item 'enh-on' '' register '' //" > /tmp/enh-step.sh
  sh /tmp/enh-step.sh
  grep -qF 'Enhancements.Enabled" val="1"' $S && grep -qF 'Enhancements.VST2Support" val="1"' $S || { cat -A $S; echo "FAIL ($case): the values are not 1"; exit 1; }
  [ "$(grep -c "$(printf '\r')" $S)" = "$(wc -l < $S)" ] || { echo "FAIL ($case): CRLF lost"; exit 1; }
  grep -q "SynthContentLocations\|SynthContentLoc" $S                       # the rest of the file is as it was
  [ ! -e "$S.new" ]
  sh /tmp/enh-step.sh && grep -qF 'Enhancements.VST2Support" val="1"' $S      # running it again changes nothing
done
echo "enh: ok"
