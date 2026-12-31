#!/bin/bash
# Run on an amd64 Ubuntu 24.04 host. Extract only, never install these packages.
set -euo pipefail
mkdir -p "${HOST_LIBS:?}"
cd "$HOST_LIBS"
curl -fsSL --retry 3 https://archive.debian.org/debian/pool/main/i/isl/libisl19_0.20-2_amd64.deb -o isl.deb
echo 'd51e27d3fcba9bd0fe5f3303b61d08ebbd1a3bc57c40d467338b34f5d4ee762f  isl.deb' | sha256sum -c -
apt-get download libmpc3 libmpfr6 libgmp10 zlib1g
for package in *.deb; do dpkg-deb -x "$package" .; done
