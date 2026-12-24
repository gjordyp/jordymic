#!/bin/sh
cd "$(dirname "$0")" || exit 1
CC="${NDK:-$LOCALAPPDATA/Android/sdk/ndk/28.2.13676358}/toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe"
"$CC" --target=armv7a-linux-androideabi21 -static -O2 -Wall -Wextra -Wno-missing-field-initializers -o jordymicd jordymicd.c && ls -l jordymicd
