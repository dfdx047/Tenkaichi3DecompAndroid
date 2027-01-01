#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 DFD (dfdx047)
# Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

"""Build libdrchdr.a (static Android arm64 CHD reader using libchdr+lzma+zstd)
and libdrchd.so (JNI bridge for Kotlin IsoImage/IsoVerifier)."""
import concurrent.futures
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
TC = pathlib.Path(os.environ.get("BT3_TOOLCHAIN", str(ROOT / "port/build/android-toolchain")))
LLVM = pathlib.Path(os.environ.get("BT3_LLVM", str(TC / "llvm")))
SYSROOT = pathlib.Path(os.environ.get("BT3_SYSROOT", str(TC / "ndk/sysroot")))
API = os.environ.get("BT3_ANDROID_API", "29")

CLANG = str(LLVM / "bin/clang")
AR = str(LLVM / "bin/llvm-ar")
STRIP = str(LLVM / "bin/llvm-strip")

OUT = ROOT / "port/build/android/chdr"
OBJ = OUT / "obj"
STATIC_LIB = ROOT / "port/build/android/libdrchdr.a"
JNI_SO = ROOT / "android/app/src/main/jniLibs/arm64-v8a/libdrchd.so"

TARGET = [f"--target=aarch64-linux-android{API}", f"--sysroot={SYSROOT}"]
INCLUDES = [
    f"-I{ROOT / 'third_party/libchdr/include'}",
    f"-I{ROOT / 'third_party/lzma/include'}",
    f"-I{ROOT / 'third_party/zstd/lib'}",
    f"-I{ROOT / 'third_party/zstd/lib/common'}",
    f"-I{ROOT / 'port/src'}",
]
CFLAGS = (
    [CLANG] + TARGET + [
        "-c", "-O2", "-fPIC", "-fno-strict-aliasing", "-w",
        "-DZSTD_DISABLE_ASM=1", "-D_7ZIP_ST=1", "-DHAVE_ZSTD=1",
    ] + INCLUDES
)

SOURCES = [
    ROOT / "third_party/libchdr/src/libchdr_bitstream.c",
    ROOT / "third_party/libchdr/src/libchdr_cdrom.c",
    ROOT / "third_party/libchdr/src/libchdr_chd.c",
    ROOT / "third_party/libchdr/src/libchdr_flac.c",
    ROOT / "third_party/libchdr/src/libchdr_huffman.c",
    ROOT / "third_party/lzma/src/7zAlloc.c",
    ROOT / "third_party/lzma/src/7zArcIn.c",
    ROOT / "third_party/lzma/src/7zBuf.c",
    ROOT / "third_party/lzma/src/7zCrc.c",
    ROOT / "third_party/lzma/src/7zCrcOpt.c",
    ROOT / "third_party/lzma/src/7zDec.c",
    ROOT / "third_party/lzma/src/7zFile.c",
    ROOT / "third_party/lzma/src/7zStream.c",
    ROOT / "third_party/lzma/src/Bcj2.c",
    ROOT / "third_party/lzma/src/Bra.c",
    ROOT / "third_party/lzma/src/Bra86.c",
    ROOT / "third_party/lzma/src/CpuArch.c",
    ROOT / "third_party/lzma/src/Delta.c",
    ROOT / "third_party/lzma/src/Lzma2Dec.c",
    ROOT / "third_party/lzma/src/LzmaDec.c",
    ROOT / "third_party/zstd/lib/common/debug.c",
    ROOT / "third_party/zstd/lib/common/entropy_common.c",
    ROOT / "third_party/zstd/lib/common/error_private.c",
    ROOT / "third_party/zstd/lib/common/fse_decompress.c",
    ROOT / "third_party/zstd/lib/common/xxhash.c",
    ROOT / "third_party/zstd/lib/common/zstd_common.c",
    ROOT / "third_party/zstd/lib/decompress/huf_decompress.c",
    ROOT / "third_party/zstd/lib/decompress/zstd_ddict.c",
    ROOT / "third_party/zstd/lib/decompress/zstd_decompress.c",
    ROOT / "third_party/zstd/lib/decompress/zstd_decompress_block.c",
    ROOT / "port/src/dr_chd.c",
]


def compile_one(src: pathlib.Path):
    o = OBJ / (src.stem + ".o")
    if o.exists() and o.stat().st_mtime >= src.stat().st_mtime:
        return o, None
    r = subprocess.run(CFLAGS + [str(src), "-o", str(o)], capture_output=True, text=True)
    if r.returncode != 0:
        return None, f"{src.name}:\n{r.stderr}"
    return o, None


def main():
    OBJ.mkdir(parents=True, exist_ok=True)
    objs = []
    errors = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
        for o, err in ex.map(compile_one, SOURCES):
            if err:
                errors.append(err)
            else:
                objs.append(o)
    if errors:
        print("\n".join(errors), file=sys.stderr)
        sys.exit(1)

    STATIC_LIB.parent.mkdir(parents=True, exist_ok=True)
    if STATIC_LIB.exists():
        STATIC_LIB.unlink()
    r = subprocess.run([AR, "rcs", str(STATIC_LIB)] + [str(o) for o in objs], capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stderr, file=sys.stderr)
        sys.exit(1)
    print(f"libdrchdr.a OK ({STATIC_LIB.stat().st_size >> 10} KB)")

    # Build JNI shared library libdrchd.so
    jni_o = OBJ / "chd_jni.o"
    r = subprocess.run(CFLAGS + [str(ROOT / "android/app/src/main/cpp/chd_jni.c"), "-o", str(jni_o)], capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stderr, file=sys.stderr)
        sys.exit(1)

    JNI_SO.parent.mkdir(parents=True, exist_ok=True)
    rt = TC / "ndk/clang_rt"
    link_cmd = [
        CLANG, *TARGET, "-shared", "-fPIC", "-O2",
        str(jni_o), str(STATIC_LIB),
        f"-L{rt}", "-lz", "-llog",
        "-Wl,-z,max-page-size=16384", "-Wl,-z,noexecstack",
        "-o", str(JNI_SO),
    ]
    r = subprocess.run(link_cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stderr, file=sys.stderr)
        sys.exit(1)
    subprocess.run([STRIP, "--strip-debug", str(JNI_SO)], check=False)
    print(f"libdrchd.so OK ({JNI_SO.stat().st_size >> 10} KB)")


if __name__ == "__main__":
    main()
