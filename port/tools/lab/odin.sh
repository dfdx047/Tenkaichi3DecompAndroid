#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 DFD (dfdx047)
# Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

# odin.sh on <A510 kHz> <A715/A710 kHz> <X3 kHz | off> <GPU MHz> [DDR kHz] [L3 kHz] [LLCC kHz] | restore | show
#   The Odin 2 Mini (USB, 9cf62eef) held to fixed clocks for repeatable weak-device numbers: each cluster's min and max
#   set to the same frequency (no governor drift), the X3 capped or taken offline, the GPU at one power level.
#   restore puts back what the device had on 2026-11-11 (the firmware's performance mode floors).
D=${ODIN:-9cf62eef}; C=/sys/devices/system/cpu; K=/sys/class/kgsl/kgsl-3d0
gpulevel() { case $1 in 692) echo 0;; 615) echo 1;; 550) echo 2;; 475) echo 3;; 401) echo 4;; 348) echo 5;; 295) echo 6;; 220) echo 7;; 124|125) echo 8;; *) echo "bad gpu MHz $1" >&2; exit 1;; esac; }
pin() { # policy kHz: max first when going down, min first when going up
  echo "p=$C/cpufreq/policy$1; if [ \$(cat \$p/scaling_min_freq) -gt $2 ]; then echo $2 > \$p/scaling_min_freq; echo $2 > \$p/scaling_max_freq; else echo $2 > \$p/scaling_max_freq; echo $2 > \$p/scaling_min_freq; fi;"
}
case $1 in
on)
  L=$(gpulevel $5) || exit 1; G=$(( $5 == 124 || $5 == 125 ? 124800000 : $5 * 1000000 ))
  # the profile as "path value" lines, in write order (odin_keep.sh writes each one that differs, every second): the
  # firmware puts its own limits back when a game starts (a QTI "game launch"), so a one-time write does not hold
  # memory: every voter of DDR, L3 and LLCC capped (the firmware's "gold" DDR voter otherwise holds 4224 MHz)
  B=/sys/devices/system/cpu/bus_dcvs
  Q="f() { for x in max min max; do echo $C/cpufreq/policy\$1/scaling_\${x}_freq \$2; done; }; f 0 $2; f 3 $3;"
  if [ "$4" = off ]; then Q="$Q echo $C/cpu7/online 0;"; else Q="$Q echo $C/cpu7/online 1; f 7 $4;"; fi
  Q="$Q for x in min_pwrlevel max_pwrlevel; do echo $K/\$x $L; done; for x in min max min; do echo $K/devfreq/\${x}_freq $G; done;"
  [ -n "$6" ] && Q="$Q for v in $B/DDR/*/; do [ -e \${v}max_freq ] && echo \${v}min_freq 547000 && echo \${v}max_freq $6; done;"
  [ -n "$7" ] && Q="$Q for v in $B/L3/*/; do [ -e \${v}max_freq ] && echo \${v}min_freq 307200 && echo \${v}max_freq $7; done;"
  [ -n "$8" ] && Q="$Q for v in $B/LLCC/*/; do [ -e \${v}max_freq ] && echo \${v}min_freq 300000 && echo \${v}max_freq $8; done;"
  adb -s $D push "$(dirname "$0")/odin_keep.sh" /data/local/tmp/odin_keep.sh >/dev/null
  adb -s $D shell "su -c 'kill \$(cat /data/local/tmp/odin_keep.pid 2>/dev/null) 2>/dev/null; { $Q } > /data/local/tmp/odin_profile; setsid sh /data/local/tmp/odin_keep.sh </dev/null >/dev/null 2>&1 & echo \$! > /data/local/tmp/odin_keep.pid'"
  sleep 3 ;;
restore)
  adb -s $D shell "su -c 'kill \$(cat /data/local/tmp/odin_keep.pid 2>/dev/null) 2>/dev/null; rm -f /data/local/tmp/odin_keep.pid; echo 1 > $C/cpu7/online; $(pin 0 2016000) $(pin 3 2707200) echo 3187200 > $C/cpufreq/policy7/scaling_max_freq; echo 1843200 > $C/cpufreq/policy7/scaling_min_freq; echo 0 > $K/max_pwrlevel; echo 7 > $K/min_pwrlevel; echo 692000000 > $K/devfreq/max_freq; echo 401000000 > $K/devfreq/min_freq; B=/sys/devices/system/cpu/bus_dcvs; for v in \$B/DDR/*/ \$B/L3/*/ \$B/LLCC/*/; do [ -e \$v/max_freq ] && cat \$v/../hw_max_freq > \$v/max_freq; done; echo 4224000 > \$B/DDR/soc:qcom,memlat:ddr:gold/min_freq; echo 1555000 > \$B/DDR/soc:qcom,memlat:ddr:gold-compute/max_freq; echo 1555000 > \$B/DDR/soc:qcom,memlat:ddr:silver/max_freq; echo 2736000 > \$B/DDR/24091000.qcom,bwmon-ddr/max_freq; echo 806000 > \$B/LLCC/240b6400.qcom,bwmon-llcc/max_freq; echo 600000 > \$B/LLCC/soc:qcom,memlat:llcc:gold-compute/max_freq; echo 600000 > \$B/LLCC/soc:qcom,memlat:llcc:silver/max_freq'" ;;
esac
adb -s $D shell "su -c 'echo online \$(cat $C/online); for p in 0 3 7; do [ -e $C/cpufreq/policy\$p ] && echo policy\$p \$(cat $C/cpufreq/policy\$p/scaling_min_freq)-\$(cat $C/cpufreq/policy\$p/scaling_max_freq) cur \$(cat $C/cpufreq/policy\$p/scaling_cur_freq); done; echo ddr \$(cat /sys/devices/system/cpu/bus_dcvs/DDR/cur_freq) l3 \$(cat /sys/devices/system/cpu/bus_dcvs/L3/cur_freq) llcc \$(cat /sys/devices/system/cpu/bus_dcvs/LLCC/cur_freq); echo gpu \$(cat $K/devfreq/min_freq)-\$(cat $K/devfreq/max_freq) cur \$(cat $K/devfreq/cur_freq) levels \$(cat $K/min_pwrlevel)/\$(cat $K/max_pwrlevel)'" 2>&1
