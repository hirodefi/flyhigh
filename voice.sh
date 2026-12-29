#!/bin/bash
# Fetches flyhigh's own voice into ~/.flyhigh/voice (about 77 MB to download, 100 MB on disk). Run: bash voice.sh      Remove: bash voice.sh remove
# Checked by checksum. Pass a folder that already holds the two downloads to use those: bash voice.sh /that/folder
set -e; V="$HOME/.flyhigh/voice"; [ "$1" = remove ] && { [ ! -d "$HOME/.flyhigh/ear" ] || mv -f "$V"/lib*.dylib "$HOME/.flyhigh/ear/" 2>/dev/null || true; rm -rf "$V"; echo "Removed. The Apple voice is used."; exit 0; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; R=https://github.com/k2-fsa/sherpa-onnx/releases/download
case "$(uname -m)" in x86_64) A=x64; S=0f88371565a06372889c76266e253abd1b415fcc6f98232cabd968933efb0711;; *) A=arm64; S=ae77050cdae565496059d96f5ab33d77b397a0864282a4e4a26e3b3b3effb948;; esac
E=sherpa-onnx-v1.13.8-osx-$A-shared-lib; M=vits-piper-en_US-hfc_female-medium
get() { if [ -f "$4/$2.tar.bz2" ]; then cp "$4/$2.tar.bz2" "$T/"; else echo "Fetching $2"; curl -fL# --connect-timeout 6 --retry 3 -o "$T/$2.tar.bz2" "$R/$1/$2.tar.bz2"; fi; echo "$3  $T/$2.tar.bz2" | shasum -a 256 -c - >/dev/null || { echo "$2 is not the expected file, stopped"; exit 1; }; tar -xjf "$T/$2.tar.bz2" -C "$T"; }
get v1.13.8 $E $S "$1" & P=$!; get tts-models $M 3fffdceb0c65bd9415a085d09c3cb88cc82f9d74a6ca453f8ce7fc5eaee81ff8 "$1"; wait $P      # both at once
N="$V.new"; rm -rf "$N"; mkdir -p "$N/espeak-ng-data/lang/gmw"; cp "$T/$E"/lib/libonnxruntime.dylib "$T/$E"/lib/libsherpa-onnx-c-api.dylib "$T/$M/tokens.txt" "$T/$M/MODEL_CARD" "$N/"; cp "$T/$M"/*.onnx "$N/voice.onnx"
D="$T/$M/espeak-ng-data"; cp "$D"/{phontab,phonindex,phondata,intonations,en_dict} "$N/espeak-ng-data/"; cp "$D"/lang/gmw/en* "$N/espeak-ng-data/lang/gmw/"      # English only
rm -rf "$V"; mv "$N" "$V"; [ -x "$HOME/.local/bin/flyhigh" ] && "$HOME/.local/bin/flyhigh" lines | tail -1
echo "Voice ready ($(du -sh "$V" | cut -f1 | tr -d ' ')). Say something with: flyhigh say hello"
