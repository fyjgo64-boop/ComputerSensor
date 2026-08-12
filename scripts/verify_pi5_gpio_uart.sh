#!/usr/bin/env bash
set -euo pipefail

echo "MODEL=$(tr -d '\0' </proc/device-tree/model 2>/dev/null || true)"
echo "OVERLAYS:"
sudo dtoverlay -l || true
echo "GPIO14/15 PINMUX:"
pinctrl get 14
pinctrl get 15
echo "UART NODES:"
ls -l /dev/ttyAMA* /dev/serial* 2>/dev/null || true
echo "CONSOLE CLAIMS:"
grep -oE 'console=[^ ]+' /proc/cmdline || true
echo "EEPROM BOOT UART:"
rpi-eeprom-config 2>/dev/null | grep '^BOOT_UART=' || true
echo "TTY USERS:"
sudo fuser -v /dev/ttyAMA0 2>/dev/null || true

if [[ ! -c /dev/ttyAMA0 ]]; then
  echo "ERROR: /dev/ttyAMA0 is absent; uart0-pi5 did not bind as expected." >&2
  exit 1
fi
if grep -qE 'console=ttyAMA0,' /proc/cmdline; then
  echo "ERROR: /dev/ttyAMA0 is still claimed by a serial console." >&2
  exit 2
fi
echo "PASS: RP1 UART0 is available as /dev/ttyAMA0."
