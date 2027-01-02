#!/bin/bash
# disc_chd.sh OUT     the small library with which the setup reads disc images packed as .chd (launcher/src/chd.c and third_party/libchdr). OUT: libdiscchd.so beside ps3.py in the download. Needs only the C library
set -e; K=$(cd "$(dirname "$0")/../.."; pwd); O="$1"; [ -n "$O" ] || { echo "disc_chd.sh OUT"; exit 1; }; CC=${CC:-$(command -v clang-20 || command -v clang || command -v gcc)}
$CC -O2 -w -fPIC -shared -fvisibility=hidden -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--no-undefined -s "-ffile-prefix-map=$K=kit" "-I$K/third_party" -o "$O" "$K/launcher/src/chd.c" "$K/third_party/libchdr/all.c"
echo "$O: $(stat -c %s "$O") bytes"
