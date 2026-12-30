set -e
# A Gen2 on MPC OS 3.11 with External Plugin Support on and two noexec flash drives (a user report, 2026-12-30): Beats has its Synths folder in
# SynthContentLocations, STICK does not. Installs go to "<drive>/VST2 Plugins", which MPC remounts exec, so LOCATIONS must offer both.
S=/data/Settings/MPC; mkdir -p $S /nvme/Synths /media/Beats/Synths /media/STICK
printf '<?xml version="1.0" encoding="UTF-8"?>\r\n<PROPERTIES>\r\n  <VALUE name="Enhancements.Enabled" val="1"/>\r\n  <VALUE name="Enhancements.VST2Support" val="1"/>\r\n  <VALUE name="SynthContentLocations">\r\n    <SynthContentLocations>\r\n      <Location>/media/Beats/Synths</Location>\r\n      <Location>/nvme/Synths</Location>\r\n    </SynthContentLocations>\r\n  </VALUE>\r\n  <VALUE name="pluginList-arm-64bit">\r\n    <KNOWNPLUGINS/>\r\n  </VALUE>\r\n</PROPERTIES>\r\n' > $S/MPC.settings
printf 'x /nvme exfat rw,relatime 0 0\nx /media/Beats exfat rw,noexec 0 0\nx /media/STICK vfat rw,noexec 0 0\n' > /tmp/pm-mounts
printf "#!/bin/sh\nexit 0\n" > /usr/bin/systemctl; chmod +x /usr/bin/systemctl
