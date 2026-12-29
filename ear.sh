#!/bin/bash
# Fetches flyhigh's second ear into ~/.flyhigh/ear: a small model that hears every sentence again and is right more often. English only.
# 71 MB to download, about 18 MB more when her voice is not there. Run: bash ear.sh      Remove: bash ear.sh remove
# Checked by checksum. Pass a folder that already holds the files to use those: bash ear.sh /that/folder
set -e; H="$HOME/.flyhigh"; E="$H/ear"; [ "$1" = remove ] && { rm -rf "$E"; echo "Removed. The Mac's own ear is used."; exit 0; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; R=https://huggingface.co/BananaPeelLabs/peel-listen-1/resolve/e0b0d515b74bdc63f7ca8dd63a95493038d35392; mkdir "$T/ear"
sum() { echo "$1  $2" | shasum -a 256 -c - >/dev/null 2>&1 || { echo "$(basename "$2") is not the expected file, stopped"; exit 1; }; }
get() { if [ -f "$4/$1" ]; then cp "$4/$1" "$T/ear/$2"; else curl -fsSL --connect-timeout 6 --retry 3 -o "$T/ear/$2" "$R/$1"; fi; sum "$3" "$T/ear/$2"; }
echo "Fetching the second ear"
get 71mb/encoder.int8.onnx encoder.onnx 1d4aebf88769c32a29b0c57a27b66cb6e857b2816a42543f44715a92bb903299 "$1"
get 71mb/decoder.int8.onnx decoder.onnx f563130651337cc46c051b1610feca10c546efe0831d4a9e4add25b896543baa "$1"
get 71mb/joiner.int8.onnx joiner.onnx 7aa80a0f34fc9892ced0786ca352e479462386dba265788535a198fa718b2cb7 "$1"
get 71mb/tokens.txt tokens.txt a238b7a0fa67aa6be998ca13dd129d69c50639970583e32232dd149e5448210a "$1"
get bpe.vocab bpe.vocab 61b1d1041920f2c48a351a62775aa03170a90dc1ba1ccbc5da600a8ea94863b1 "$1"
printf 'EnableCpuMemArena=0\nEnableMemPattern=0\n' > "$T/ear/low-memory.cfg"
if [ ! -f "$H/voice/libsherpa-onnx-c-api.dylib" ]; then      # the engine comes with her voice; without a voice it is fetched here
  case "$(uname -m)" in x86_64) A=x64; S=0f88371565a06372889c76266e253abd1b415fcc6f98232cabd968933efb0711;; *) A=arm64; S=ae77050cdae565496059d96f5ab33d77b397a0864282a4e4a26e3b3b3effb948;; esac
  N=sherpa-onnx-v1.13.8-osx-$A-shared-lib; if [ -f "$1/$N.tar.bz2" ]; then cp "$1/$N.tar.bz2" "$T/"; else curl -fsSL --connect-timeout 6 --retry 3 -o "$T/$N.tar.bz2" "https://github.com/k2-fsa/sherpa-onnx/releases/download/v1.13.8/$N.tar.bz2"; fi
  sum $S "$T/$N.tar.bz2"; tar -xjf "$T/$N.tar.bz2" -C "$T"; cp "$T/$N"/lib/libonnxruntime.dylib "$T/$N"/lib/libsherpa-onnx-c-api.dylib "$T/ear/"
fi
mkdir -p "$H"; chmod 700 "$H"; rm -rf "$E"; mv "$T/ear" "$E"
echo "Second ear ready ($(du -sh "$E" | cut -f1 | tr -d ' ')). It is used from the next conversation on. Turn it off with: second ear = off"
