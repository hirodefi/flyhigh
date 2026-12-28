#!/bin/sh
# Builds the Intel and Apple Silicon programs into out/ with Apple's clang. ./build.sh fast builds only this Mac's kind.
set -e; cd "$(dirname "$0")"; mkdir -p out
xcrun --find clang >/dev/null 2>&1 || { echo "Run this once first: xcode-select --install"; exit 1; }
FW="-framework Cocoa -framework ApplicationServices -framework Carbon -framework AudioToolbox -framework CoreAudio -framework IOKit -lcurl"
OPT="-std=gnu11 -Oz -flto -fno-exceptions -Wall -Wno-unused-parameter -Wno-multichar -Wno-misleading-indentation -Wno-dangling-else -Wno-deprecated-declarations -mmacosx-version-min=${MIN:-11.0}"
one() { xcrun clang -arch $1 $OPT -fobjc-arc -Wl,-dead_strip -o out/autohand007-$2 src/core.c src/mac.c src/voice.c src/app.m $FW; strip out/autohand007-$2; codesign --force --sign - out/autohand007-$2 2>/dev/null; }
if [ "$(uname -m)" = arm64 ]; then one arm64 aarch64; [ "$1" = fast ] || one x86_64 x86_64; else one x86_64 x86_64; [ "$1" = fast ] || one arm64 aarch64; fi
[ "$1" = fast ] && { ls -l out/autohand007-*; exit 0; }
P=out/autohand007; mkdir -p $P; cp LICENSE install.sh voice.sh flyhigh.icns README.md out/autohand007-x86_64 out/autohand007-aarch64 $P/; chmod 755 $P/autohand007-*; COPYFILE_DISABLE=1 tar -C out --uid 0 --gid 0 --uname root --gname wheel --no-xattrs -czf out/autohand007.tar.gz autohand007; ls -l out/autohand007-* out/autohand007.tar.gz
