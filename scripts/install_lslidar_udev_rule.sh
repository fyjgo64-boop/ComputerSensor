#!/usr/bin/env bash
set -euo pipefail

if [[ "$#" -gt 1 ]]; then
  echo "Usage: $0 [/dev/ttyUSBX]" >&2
  exit 64
fi

if [[ "$#" -eq 1 ]]; then
  device="$1"
else
  mapfile -t candidates < <(find /dev -maxdepth 1 -type c \( -name 'ttyUSB*' -o -name 'ttyACM*' \) -print | sort)
  if [[ "${#candidates[@]}" -ne 1 ]]; then
    echo "ERROR: expected exactly one USB serial device; pass the N10 device explicitly." >&2
    printf 'candidate: %s\n' "${candidates[@]:-none}" >&2
    exit 1
  fi
  device="${candidates[0]}"
fi

[[ -c "${device}" ]] || { echo "ERROR: ${device} is not a character device." >&2; exit 2; }
properties="$(udevadm info --query=property --name="${device}")"
vendor_id="$(grep '^ID_VENDOR_ID=' <<<"${properties}" | cut -d= -f2- || true)"
model_id="$(grep '^ID_MODEL_ID=' <<<"${properties}" | cut -d= -f2- || true)"
serial_short="$(grep '^ID_SERIAL_SHORT=' <<<"${properties}" | cut -d= -f2- || true)"

[[ "${vendor_id}" =~ ^[0-9A-Fa-f]{4}$ && "${model_id}" =~ ^[0-9A-Fa-f]{4}$ ]] || {
  echo "ERROR: USB VID/PID unavailable for ${device}." >&2
  exit 3
}

rule="SUBSYSTEM==\"tty\", ATTRS{idVendor}==\"${vendor_id,,}\", ATTRS{idProduct}==\"${model_id,,}\""
if [[ "${serial_short}" =~ ^[A-Za-z0-9._-]+$ ]]; then
  rule+=", ATTRS{serial}==\"${serial_short}\""
else
  echo "WARNING: adapter exposes no USB serial number; VID/PID rule may match another identical adapter." >&2
fi
rule+=", SYMLINK+=\"lslidar_n10\", GROUP=\"dialout\", MODE=\"0660\""

echo "Selected N10 USB serial device: ${device}"
echo "Rule: ${rule}"
printf '%s\n' "${rule}" | sudo tee /etc/udev/rules.d/99-lslidar-n10.rules >/dev/null
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=tty
sleep 1
[[ -e /dev/lslidar_n10 ]] || {
  echo "ERROR: /dev/lslidar_n10 was not created; unplug/replug the N10 and retry." >&2
  exit 4
}
ls -l /dev/lslidar_n10
