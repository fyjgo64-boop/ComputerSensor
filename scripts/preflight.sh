#!/usr/bin/env bash
set -euo pipefail

if [[ ! -r /etc/os-release ]]; then
  echo "ERROR: /etc/os-release not found." >&2
  exit 1
fi

source /etc/os-release
arch="$(dpkg --print-architecture 2>/dev/null || uname -m)"
echo "OS=${PRETTY_NAME:-unknown}"
echo "ID=${ID:-unknown} CODENAME=${VERSION_CODENAME:-unknown} ARCH=${arch}"
echo "KERNEL=$(uname -r)"

if [[ "${arch}" != "arm64" && "${arch}" != "aarch64" ]]; then
  echo "ERROR: Raspberry Pi 5 deployment requires a 64-bit arm64 userspace." >&2
  exit 2
fi

if [[ "${ID:-}" == "ubuntu" && "${VERSION_CODENAME:-}" == "noble" ]]; then
  echo "ROUTE=ubuntu-native (ROS 2 Kilted Tier 1 binary route)"
elif [[ "${ID:-}" == "raspbian" || "${ID_LIKE:-}" == *"debian"* || "${ID:-}" == "debian" ]]; then
  echo "ROUTE=raspberry-pi-os-docker (official ROS 2 Raspberry Pi guidance)"
else
  echo "ERROR: This script has no verified Kilted route for this OS." >&2
  exit 3
fi

echo "SERIAL_ALIASES:"
ls -l /dev/serial* 2>/dev/null || true
echo "UART_DEVICES:"
ls -l /dev/ttyAMA* /dev/ttyUSB* /dev/ttyACM* 2>/dev/null || true
echo "USB_SERIAL_BY_ID:"
ls -l /dev/serial/by-id/* 2>/dev/null || true
if command -v lsusb >/dev/null 2>&1; then
  lsusb
fi
if command -v pinctrl >/dev/null 2>&1; then
  pinctrl get 14 || true
  pinctrl get 15 || true
fi
for device in /dev/video0 /dev/ttyAMA0 /dev/ttyUSB0 /dev/ttyACM0; do
  if [[ -e "${device}" ]]; then
    ls -l "${device}"
  fi
done
