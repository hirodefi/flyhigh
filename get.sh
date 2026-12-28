#!/bin/bash
# Installs flyhigh, built by Hiro DXB. Downloads the ready-made app, checks it, and starts it. Add "voice" to talk with it, "remove" to take it off again.
set -e; [ "$(uname -s)" = Darwin ] || { echo "flyhigh works on a Mac only."; exit 1; }
V=1.1.1; SUM=6831e3031474fe86ba23c1eea9d6081d56772890e2e57fd5e3b14714ab40dbb0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; echo "Fetching flyhigh $V"
curl -fsSL --connect-timeout 6 --retry 3 -o "$T/f.tar.gz" "https://github.com/hirodefi/flyhigh/releases/download/v$V/flyhigh.tar.gz"
echo "$SUM  $T/f.tar.gz" | shasum -a 256 -c - >/dev/null || { echo "The download is not the expected file, so I stopped."; exit 1; }
tar -xzf "$T/f.tar.gz" -C "$T"; cd "$T/flyhigh"
[ "$1" = remove ] && { bash install.sh remove; exit 0; }
W=$1; KEY=; if (: </dev/tty) 2>/dev/null; then KEY=1; fi
if [ -z "$W" ] && [ "$KEY" ] && [ ! -f "$HOME/.flyhigh/voice/voice.onnx" ] && [ ! -f "$HOME/.flyhigh/config" ]; then
  echo; echo "Do you want to talk with flyhigh, or only type?"; echo "Talking needs her voice, another 77 MB. You can add it any time later."; printf "Talk? y or n: "; read -r Y </dev/tty; case "$Y" in [yY]*) W=voice;; *) W=type;; esac
fi
[ "$W" != voice ] || [ -f "$HOME/.flyhigh/voice/voice.onnx" ] || bash voice.sh || echo "Her voice did not arrive, so the Mac's own voice is used for now."
export FLYHIGH_MODE="$W"
if [ "$KEY" ]; then bash install.sh </dev/tty; else bash install.sh; fi      # the questions need the keyboard
