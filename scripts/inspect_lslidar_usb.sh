#!/usr/bin/env bash
set -euo pipefail

found=0
for device in /dev/ttyUSB* /dev/ttyACM*; do
  [[ -c "${device}" ]] || continue
  found=1
  echo "DEVICE=${device}"
  udevadm info --query=property --name="${device}" |
    grep -E '^(ID_VENDOR_ID|ID_MODEL_ID|ID_SERIAL|ID_SERIAL_SHORT|ID_VENDOR|ID_MODEL|DEVPATH)=' || true
  echo "BY_ID=$(find /dev/serial/by-id -maxdepth 1 -type l -samefile "${device}" -print 2>/dev/null | head -n 1)"
done

if [[ "${found}" -eq 0 ]]; then
  echo "ERROR: no /dev/ttyUSB* or /dev/ttyACM* device found. Connect and power the N10 via USB-A." >&2
  exit 1
fi
