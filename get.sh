#!/bin/bash
# Installs flyhigh, built by Hiro DXB. Downloads the ready-made app, checks it, and starts it. Add "voice" to talk with it, "ear" to be understood better, "remove" to take it off again.
set -e; [ "$(uname -s)" = Darwin ] || { echo "flyhigh works on a Mac only."; exit 1; }
V=1.2.0; SUM=51def4987c2bb45db27986a632cd1e8afde5ab65d095a14a3afe8fd40e86bf9c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; echo "Fetching flyhigh $V"
curl -fsSL --connect-timeout 6 --retry 3 -o "$T/f.tar.gz" "https://github.com/hirodefi/flyhigh/releases/download/v$V/flyhigh.tar.gz"
echo "$SUM  $T/f.tar.gz" | shasum -a 256 -c - >/dev/null || { echo "The download is not the expected file, so I stopped."; exit 1; }
tar -xzf "$T/f.tar.gz" -C "$T"; cd "$T/flyhigh"
[ "$1" = remove ] && { bash install.sh remove; exit 0; }
W=$1; KEY=; if (: </dev/tty) 2>/dev/null; then KEY=1; fi
if [ -z "$W" ] && [ "$KEY" ] && [ ! -f "$HOME/.flyhigh/voice/voice.onnx" ] && [ ! -f "$HOME/.flyhigh/config" ]; then
  echo; echo "Do you want flyhigh to talk to you in voice, or only text in response?"; echo "  1  voice (another 77 MB to download)"; echo "  2  only text"; echo "You can speak or type to her either way, and change this any time."; printf "Pick 1 or 2: "; read -r Y </dev/tty; case "$Y" in 1*|[vVyY]*) W=voice;; *) W=text;; esac
fi
[ "$W" != voice ] || [ -f "$HOME/.flyhigh/voice/voice.onnx" ] || bash voice.sh || echo "Her voice did not arrive, so the Mac's own voice is used for now."
[ "$W" != ear ] || bash ear.sh || echo "The second ear did not arrive, so the Mac's own is used for now."
export FLYHIGH_MODE="$W"
if [ "$KEY" ]; then bash install.sh </dev/tty; else bash install.sh; fi      # the questions need the keyboard
