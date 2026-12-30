#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
clang -O1 -fsanitize=address,undefined -I. -I"${SDK:-/tmp/discsdk25}/third_party/fiio_decoder/include" tests/edges.c $(pkg-config --cflags --libs freetype2) -o build/edges-test
build/edges-test
