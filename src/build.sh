#!/bin/sh
set -eu
cd "$(dirname "$0")"
SDK=${SDK:-/tmp/discsdk25}
HOST_LIBS=${HOST_LIBS:-/tmp/orbit-read.TC42XH/probe/debs}
mkdir -p build/Orbit0710
test -f build/stb_image.h || curl -fsSL https://raw.githubusercontent.com/nothings/stb/f0569113c93ad095470c54bf34a17b36646bbbb5/stb_image.h -o build/stb_image.h
echo '594c2fe35d49488b4382dbfaec8f98366defca819d916ac95becf3e75f4200b3  build/stb_image.h'|shasum -a 256 -c -
cp "$SDK/lib/libdisc_hw.so.1" app.json icon.png NOTICE.txt wifi.sh "$SDK/third_party/freetype/source/docs/FTL.TXT" build/Orbit0710/
docker run --rm --network none --platform linux/amd64 --cap-drop ALL --security-opt no-new-privileges \
-v "$SDK:/sdk:ro" -v "$HOST_LIBS:/deps:ro" -v "$PWD:/src:ro" -w /src ubuntu:24.04 sh -ec '
export LD_LIBRARY_PATH=/deps/usr/lib/x86_64-linux-gnu:/deps/lib/x86_64-linux-gnu
t=/sdk/third_party
/sdk/toolchain/bin/mips-linux-gnu-gcc -O2 -Wall -Wextra -Werror -Ibuild -isystem $t/freetype/source/src/gzip -I/sdk/include -I$t/freetype/include/freetype2 -I$t/tinyalsa/include -I$t/fiio_decoder/include -no-pie -Wl,--dynamic-linker=/lib/ld-linux-mipsn8.so.1 -Wl,-rpath,\$ORIGIN *.c $t/freetype/lib/libfreetype.a /sdk/lib/libdisc_hw.so.1 $t/tinyalsa/lib/libtinyalsa.so -lpthread -ldl -lm -s -o /tmp/orbit
cat /tmp/orbit' >build/orbit.new
chmod +x build/orbit.new
mv build/orbit.new build/Orbit0710/orbit
file build/Orbit0710/orbit
