#!/bin/sh
# libcurl (with WebSockets) and mbedTLS for Android arm64, which BT4's CrossPlay with the PC speaks through
# (port/tools/android.py links them from $BT4_NET_PREFIX, by default <toolchain>/net).
#
#   ANDROID_NDK_HOME=... sh port/tools/android_net.sh
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
TC=${BT3_TOOLCHAIN:-$ROOT/port/build/android-toolchain}
P=${BT4_NET_PREFIX:-$TC/net}
NDK=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/bin
[ -f "$P/lib/libcurl.a" ] && { echo "network libraries: already in $P"; exit 0; }
B=$(mktemp -d)
cd "$B"
curl -sSfL -o curl.tar.xz https://curl.se/download/curl-8.17.0.tar.xz
curl -sSfL -o mbedtls.tar.bz2 https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.5/mbedtls-3.6.5.tar.bz2
sha256sum -c <<SUMS
955f6e729ad6b3566260e8fef68620e76ba3c31acf0a18524416a185acf77992  curl.tar.xz
4a11f1777bb95bf4ad96721cac945a26e04bf19f57d905f241fe77ebeddf46d8  mbedtls.tar.bz2
SUMS
tar -xJf curl.tar.xz
tar -xjf mbedtls.tar.bz2
export CC="$NDK/aarch64-linux-android29-clang" AR="$NDK/llvm-ar" RANLIB="$NDK/llvm-ranlib" STRIP="$NDK/llvm-strip"
export CFLAGS="-O2 -fPIC -fvisibility=hidden"
mkdir -p "$P/lib" "$P/include"
make -C mbedtls-3.6.5 lib CC="$CC" AR="$AR" CFLAGS="$CFLAGS"
cp -r mbedtls-3.6.5/include/mbedtls mbedtls-3.6.5/include/psa "$P/include/"
cp mbedtls-3.6.5/library/*.a "$P/lib/"
cd curl-8.17.0
./configure --host=aarch64-linux-android --prefix="$P" --with-mbedtls="$P" --disable-shared --enable-static \
    --without-zlib --without-brotli --without-zstd --without-libpsl --without-libidn2 --without-nghttp2 \
    --without-nghttp3 --without-ngtcp2 --disable-ldap --disable-ldaps --disable-rtsp --disable-dict --disable-telnet \
    --disable-tftp --disable-pop3 --disable-imap --disable-smtp --disable-gopher --disable-mqtt --disable-ftp \
    --disable-file --disable-smb --disable-manual --disable-docs --enable-websockets \
    --with-ca-path=/system/etc/security/cacerts --without-ca-bundle --disable-ntlm --disable-kerberos-auth \
    --disable-negotiate-auth
make -C lib
make -C lib install
make -C include install
rm -rf "$B"
echo "network libraries: $P"
