#!/usr/bin/env bash
set -euo pipefail

bashrc="${HOME}/.bashrc"
timestamp="$(date +%Y%m%d-%H%M%S)"
pattern='^[[:space:]]*source[[:space:]]+/opt/ros/humble/setup\.bash[[:space:]]*$'

[[ -f "${bashrc}" ]] || { echo "ERROR: ${bashrc} does not exist." >&2; exit 1; }
if ! grep -Eq "${pattern}" "${bashrc}"; then
  echo "No unconditional Humble setup line found; nothing changed."
  exit 0
fi

backup="${bashrc}.computersensor-${timestamp}.bak"
cp --preserve=mode,timestamps "${bashrc}" "${backup}"
sed -i -E "s|${pattern}|# ComputerSensor: disabled stale host Humble setup; Kilted runs in Docker.|" "${bashrc}"
echo "Disabled stale Humble shell setup. Backup: ${backup}"
