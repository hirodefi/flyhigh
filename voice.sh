#!/bin/bash
# Fetches a voice for flyhigh into ~/.flyhigh/voice (about 16 MB, and 10 MB once for the engine; 100 MB on disk). Run: bash voice.sh      Remove: bash voice.sh remove
# Another voice: bash voice.sh kristin (or ljspeech, cori, alba, and first for the one it came with)
# Checked by checksum. Pass a folder that already holds the downloads to use those: bash voice.sh first /that/folder
set -e; H="$HOME/.flyhigh"; V="$H/voice"; HERE=$(cd "$(dirname "$0")" && pwd)
[ "$1" = remove ] && { [ ! -d "$H/ear" ] || mv -f "$V"/lib*.dylib "$H/ear/" 2>/dev/null || true; rm -rf "$V"; echo "Removed. The Apple voice is used."; exit 0; }
case "$(uname -m)" in x86_64) A=x64; B=x86_64; S=0f88371565a06372889c76266e253abd1b415fcc6f98232cabd968933efb0711;; *) A=arm64; B=aarch64; S=ae77050cdae565496059d96f5ab33d77b397a0864282a4e4a26e3b3b3effb948;; esac
case "${1:-first}" in
  first) M=a0bbbb2e309b737abfd9a6cc30c609f79c36f77ae1931b07b5c7b3f065c17f5f;;
  kristin) M=520e60c6b56081232d84839b58cee38a51aebf2e29006f47819d723ed2fccaa0;;
  ljspeech) M=ec43e9c47ce3bf2c70f5228f9ad24221868c8b4f2a452dbb8fdc5bb9bed3ca8b;;
  cori) M=f1f6aafad91aab6b07e630f15d0e5e62cd0f7e9128f607459d1cc1a4f5e556bc;;
  alba) M=b34617c73686e56371f1d7d419f2883c4e8b1965e44bd35626ab481e6088f517;;
  *) echo "I know these voices: first, kristin, ljspeech, cori, alba"; exit 1;;
esac
FLY=; for X in "$HERE/flyhigh-$B" "$HERE/out/flyhigh-$B" "$HERE/../MacOS/flyhigh" "$HOME/.local/bin/flyhigh"; do [ -x "$X" ] && { FLY=$X; break; }; done; [ "$FLY" ] || { echo "Install flyhigh first: bash install.sh"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
get() { if [ -f "$4/$2" ]; then cp "$4/$2" "$T/"; else curl -fsSL --connect-timeout 6 --retry 3 -o "$T/$2" "$1/$2"; fi; echo "$3  $T/$2" | shasum -a 256 -c - >/dev/null 2>&1 || { echo "$2 is not the expected file, stopped"; exit 1; }; }
echo "Fetching the voice"; N="$V.new"; rm -rf "$N"; mkdir -p "$N"; E=sherpa-onnx-v1.13.8-osx-$A-shared-lib; P=
for X in "$V" "$H/ear"; do [ -f "$X/libsherpa-onnx-c-api.dylib" ] && [ -f "$X/libonnxruntime.dylib" ] && { cp "$X"/lib*.dylib "$N/"; P=have; break; }; done      # the engine is here already
[ "$P" ] || { get https://github.com/k2-fsa/sherpa-onnx/releases/download/v1.13.8 $E.tar.bz2 $S "$2" & P=$!; }      # both at once
get https://github.com/hirodefi/flyhigh/releases/download/voices "voice-${1:-first}.tar.gz" $M "$2"; tar -xzf "$T/voice-${1:-first}.tar.gz" -C "$N"
[ "$P" = have ] || { wait $P; tar -xjf "$T/$E.tar.bz2" -C "$T"; cp "$T/$E"/lib/libonnxruntime.dylib "$T/$E"/lib/libsherpa-onnx-c-api.dylib "$N/"; }
"$FLY" unpack "$N/voice.pack" "$N/voice.onnx" || { echo "The voice could not be unpacked, stopped"; rm -rf "$N"; exit 1; }; rm "$N/voice.pack"
rm -rf "$V"; mv "$N" "$V"; "$FLY" lines | tail -1
echo "Voice ready ($(du -sh "$V" | cut -f1 | tr -d ' ')). She uses it from the next conversation on. Try it: flyhigh say hello"
