# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 DFD (dfdx047)
# Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

# odin_keep.sh (runs on the Odin as root, started by odin.sh): holds a fixed clock profile.
# Each value is checked on its own and written only when it differs, five times a second (the perf HAL puts its game boost back every 10 s); what was undone is logged with the time.
# The values come from /data/local/tmp/odin_profile (one "path value" per line, in write order).
LOG=/data/local/tmp/odin_keep.log
PROFILE=/data/local/tmp/odin_profile
: > $LOG
while true; do
  while read -r path value; do
    [ -z "$path" ] && continue
    cur=; read -r cur < "$path" 2>/dev/null   # a shell builtin: no process per check
    if [ "$cur" != "$value" ]; then
      echo "$value" > "$path" 2>/dev/null
      echo "$(date +%T) $path was $cur -> $value" >> $LOG
    fi
  done < $PROFILE
  sleep 0.2
done
