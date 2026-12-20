#!/usr/bin/env bash
# Linux x86_64 after port/tools/undefined.py. Point CPATH, LIBRARY_PATH and
# LD_LIBRARY_PATH to SDL3 if it is not installed in the default location.
set -eu
cd "$(dirname "$0")/../../.."
dir="$(mktemp -d)"
trap 'rm -rf "$dir"' EXIT
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-offscreen}"
export SDL_AUDIODRIVER=dummy
unset BT4_GL_LEGACY_UNIFORMS BT4_DYNAMIC_GEOMETRY BT4_PTBR_ROOT
for t in rollback files bank texture timing gl gpu; do
    src="port/tests/performance/$t.c"
    extra=()
    case "$t" in
        bank) extra=(port/third_party/miniz/miniz.c) ;;
        timing) src=port/tests/tag_timing/test_tag_timing.c; extra=(-lcurl) ;;
        gl|gpu) if [[ "${CPU_ONLY:-}" == 1 ]]; then continue; fi ;;
    esac
    "${CC:-gcc}" -std=gnu11 -O2 -ffunction-sections -fdata-sections -Iport/include -Iport/src \
        -Iport/src/gs -Iport/build/gen/gs "$src" "${extra[@]}" -Wl,--gc-sections -lSDL3 -lm -pthread -o "$dir/$t"
    (cd "$dir"; "./$t")
    if [[ "$t" == gl ]]; then (cd "$dir"; BT4_DYNAMIC_GEOMETRY=0 ./gl); fi
done
