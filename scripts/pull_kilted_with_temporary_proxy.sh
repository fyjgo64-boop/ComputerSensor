#!/usr/bin/env bash
set -euo pipefail

proxy_url="${1:-http://127.0.0.1:7897}"
image="${2:-ros:kilted-ros-base-noble}"
dropin_dir=/run/systemd/system/docker.service.d
dropin="${dropin_dir}/90-computersensor-temporary-proxy.conf"

if [[ "${proxy_url}" != http://127.0.0.1:* && "${proxy_url}" != http://localhost:* ]]; then
  echo "ERROR: this helper only accepts a loopback HTTP proxy." >&2
  exit 2
fi
if [[ -e "${dropin}" ]]; then
  echo "ERROR: refusing to overwrite existing ${dropin}." >&2
  exit 3
fi

curl --fail --silent --show-error --location --max-time 20 \
  --proxy "${proxy_url}" \
  'https://auth.docker.io/token?service=registry.docker.io&scope=repository:library/ros:pull' \
  >/dev/null

cleanup() {
  sudo rm -f -- "${dropin}"
  sudo systemctl daemon-reload
  sudo systemctl restart docker
}
trap cleanup EXIT INT TERM

sudo install -d -m 0755 "${dropin_dir}"
printf '%s\n' \
  '[Service]' \
  "Environment=\"HTTP_PROXY=${proxy_url}\"" \
  "Environment=\"HTTPS_PROXY=${proxy_url}\"" \
  'Environment="NO_PROXY=localhost,127.0.0.1"' \
  | sudo tee "${dropin}" >/dev/null
sudo systemctl daemon-reload
sudo systemctl restart docker

docker pull "${image}"
docker image inspect --format 'IMAGE={{.RepoTags}} ID={{.Id}} ARCH={{.Architecture}}' "${image}"
