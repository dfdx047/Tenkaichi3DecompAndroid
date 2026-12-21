#!/bin/bash
set -eu
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
i=port/third_party/imgui
g++ -std=c++17 -I"$i" -Iport/src/gs "$here/check.cpp" "$i"/imgui{,_draw,_tables,_widgets}.cpp -o "$tmp/check"
"$tmp/check"
gcc -std=gnu11 -O1 -DPORT -Iinclude -Iport/include -Iport/src -w -ffunction-sections -fdata-sections \
    -Wno-error=implicit-function-declaration "$here/selector.c" -Wl,--gc-sections -o "$tmp/selector"
"$tmp/selector"
