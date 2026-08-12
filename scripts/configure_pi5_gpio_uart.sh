#!/usr/bin/env bash
set -euo pipefail

if [[ "$(tr -d '\0' </proc/device-tree/model 2>/dev/null || true)" != *"Raspberry Pi 5"* ]]; then
  echo "ERROR: this script is only for Raspberry Pi 5." >&2
  exit 1
fi

boot_dir=/boot/firmware
config_file="${boot_dir}/config.txt"
cmdline_file="${boot_dir}/cmdline.txt"
if [[ ! -f "${config_file}" || ! -f "${cmdline_file}" ]]; then
  echo "ERROR: Raspberry Pi OS boot files not found in ${boot_dir}." >&2
  exit 2
fi

stamp="$(date +%Y%m%d-%H%M%S)"
sudo cp --preserve=all "${config_file}" "${config_file}.computersensor-${stamp}.bak"
sudo cp --preserve=all "${cmdline_file}" "${cmdline_file}.computersensor-${stamp}.bak"

if ! grep -Eq '^[[:space:]]*dtoverlay=uart0-pi5([,[:space:]]|$)' "${config_file}"; then
  printf '\n# ComputerSensor: RP1 UART0 TX=GPIO14 RX=GPIO15\ndtoverlay=uart0-pi5\n' |
    sudo tee -a "${config_file}" >/dev/null
fi

# cmdline.txt must stay a single line. Remove only an explicit ttyAMA0 console.
# Pi 5 serial0/ttyAMA10 is the separate debug-header UART and may coexist.
cmdline="$(<"${cmdline_file}")"
filtered=""
for token in ${cmdline}; do
  case "${token}" in
    console=ttyAMA0,*) ;;
    *) filtered+="${filtered:+ }${token}" ;;
  esac
done
printf '%s\n' "${filtered}" | sudo tee "${cmdline_file}" >/dev/null

echo "Configured dtoverlay=uart0-pi5. Backup suffix: computersensor-${stamp}.bak"
echo "GPIO14 is 3.3 V TX; GPIO15 is 3.3 V RX. Cross TX/RX and share GND."
if command -v rpi-eeprom-config >/dev/null 2>&1 &&
  rpi-eeprom-config 2>/dev/null | grep -q '^BOOT_UART=1'; then
  echo "WARNING: EEPROM BOOT_UART=1 may emit bootloader debug bytes on GPIO14/15 before Linux." >&2
fi
echo "Reboot is required: sudo reboot"
