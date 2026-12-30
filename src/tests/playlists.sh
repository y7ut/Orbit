#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
clang -Wall -Wextra -Werror -fsanitize=address,undefined -I. -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" tests/playlists.c playlists.c -o "$tmp/test"
(cd "$tmp" && ./test)
