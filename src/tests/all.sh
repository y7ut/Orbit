#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
for suite in host swap release roam selection wall wifi volume playback playlists lyrics edges; do
  sh "tests/$suite.sh"
done
