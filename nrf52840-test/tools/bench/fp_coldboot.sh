#!/bin/bash
# fp_coldboot.sh — record the FootpodMimic dongle's USB-serial output so we can
# read its boot log after a power cycle (a true "cold boot").
#
# HOW TO USE:
#   1) Start this script:      bash /tmp/fp_coldboot.sh
#   2) UNPLUG the dongle from USB.
#   3) Wait about 5 seconds.
#   4) REPLUG the dongle.  The boot log will scroll by and be saved.
#   5) Press Ctrl-C when you've seen enough (or just wait ~100 s).
#   Everything is saved to /tmp/fp_coldboot.log
OUT=/tmp/fp_coldboot.log
: > "$OUT"
echo "FootpodMimic cold-boot capture -> $OUT"
echo
echo "  >>> UNPLUG the dongle, wait ~5 s, then REPLUG it. <<<"
echo "  >>> Recording for up to 100 s. Ctrl-C to stop early. <<<"
echo
echo "------------------------------------------------------------------"
end=$(( $(date +%s) + 100 ))
while [ "$(date +%s)" -lt "$end" ]; do
  dev=$(ls /dev/ttyACM* 2>/dev/null | head -1)
  if [ -n "$dev" ]; then
    timeout 20 cat "$dev" 2>/dev/null | tee -a "$OUT"
  fi
  sleep 0.2
done
echo "------------------------------------------------------------------"
echo "Done. $(wc -l < "$OUT" 2>/dev/null) lines saved to $OUT"