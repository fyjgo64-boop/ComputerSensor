#!/usr/bin/env bash
set -euo pipefail

source /etc/os-release
arch="$(dpkg --print-architecture)"
if [[ "${arch}" != "arm64" ]]; then
  echo "ERROR: expected arm64, got ${arch}" >&2
  exit 1
fi
if [[ "${ID:-}" != "debian" && "${ID:-}" != "raspbian" && "${ID_LIKE:-}" != *"debian"* ]]; then
  echo "ERROR: this installer is only for Debian-based Raspberry Pi OS." >&2
  exit 2
fi

# Docker documents arm64 support through its Debian repository. The separate
# raspbian repository is for the 32-bit armhf Raspberry Pi OS route.
docker_repo="debian"

conflicts=()
for package in docker.io docker-compose docker-doc docker-buildx podman-docker containerd runc; do
  if dpkg-query -W -f='${db:Status-Abbrev}' "${package}" 2>/dev/null | grep -q '^ii '; then
    conflicts+=("${package}")
  fi
done
if ((${#conflicts[@]})); then
  echo "ERROR: conflicting distro packages are installed: ${conflicts[*]}" >&2
  echo "Review Docker's official Debian instructions and remove them explicitly before retrying." >&2
  exit 3
fi

sudo apt-get update
sudo apt-get install -y ca-certificates curl
sudo install -m 0755 -d /etc/apt/keyrings
sudo curl -fsSL "https://download.docker.com/linux/${docker_repo}/gpg" -o /etc/apt/keyrings/docker.asc
sudo chmod a+r /etc/apt/keyrings/docker.asc
echo "deb [arch=${arch} signed-by=/etc/apt/keyrings/docker.asc] https://download.docker.com/linux/${docker_repo} ${VERSION_CODENAME} stable" |
  sudo tee /etc/apt/sources.list.d/docker.list >/dev/null
sudo apt-get update
sudo apt-get install -y docker-ce docker-ce-cli containerd.io docker-buildx-plugin docker-compose-plugin
sudo systemctl enable --now docker
sudo docker run --rm hello-world

echo "Docker is ready. Optional: sudo usermod -aG docker \"${USER}\" (then log out/in)."
