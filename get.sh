#!/bin/bash
# Installs flyhigh, invented and built by Hiro DXB. Downloads the ready-made app, checks it, and starts it. Add "remove" to take it off again.
set -e; [ "$(uname -s)" = Darwin ] || { echo "flyhigh works on a Mac only."; exit 1; }
V=1.0; SUM=e915b4eb56e5cef5d4786463d5a2b69f6cfa4d1d3c56b0a556975f0abbdbb29f
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; echo "Fetching flyhigh $V"
curl -fsSL -o "$T/f.tar.gz" "https://github.com/hirodefi/flyhigh/releases/download/v$V/autohand007.tar.gz"
echo "$SUM  $T/f.tar.gz" | shasum -a 256 -c - >/dev/null || { echo "The download is not the expected file, so I stopped."; exit 1; }
tar -xzf "$T/f.tar.gz" -C "$T"; cd "$T/autohand007"
[ "$1" = remove ] && { bash install.sh remove; exit 0; }
[ -f "$HOME/.autohand007/voice/voice.onnx" ] || bash voice.sh || echo "The voice did not arrive, so the Mac's own voice is used for now."
if (: </dev/tty) 2>/dev/null; then bash install.sh </dev/tty; else bash install.sh; fi      # the questions need the keyboard
