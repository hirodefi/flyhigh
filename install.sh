#!/bin/bash
# Installs autohand007 (flyhigh) for this user only. Run: bash install.sh      Remove: bash install.sh remove
set -e; cd "$(dirname "$0")"
[ "$(uname -s)" = Darwin ] || { echo "Run this on the Mac."; exit 1; }
APP="$HOME/Applications/autohand007.app"; BIN="$HOME/.local/bin"; ID=lab.destruct.autohand007
# Stop the launch agent first so it cannot relaunch the app while the bundle is being rewritten (that race
# gave macOS an unsigned app and a fresh Accessibility prompt on every install).
launchctl bootout gui/$(id -u)/$ID >/dev/null 2>&1 || true
pkill -x autohand007 2>/dev/null || true
sleep 1
if [ "$1" = remove ]; then launchctl bootout gui/$(id -u)/$ID >/dev/null 2>&1 || true; rm -f "$HOME/Library/LaunchAgents/$ID.plist"; rm -rf "$APP"; rm -f "$BIN/autohand007" "$BIN/flyhigh"; tccutil reset Accessibility $ID >/dev/null 2>&1 || true; echo "Removed. Your settings are still in ~/.autohand007"; exit 0; fi
ICON="$PWD/flyhigh.icns"
case "$(uname -m)" in x86_64) A=x86_64;; *) A=aarch64;; esac
[ -f "autohand007-$A" ] || cd out 2>/dev/null || true; [ -f "autohand007-$A" ] || { echo "Build it first: ./build.sh"; exit 1; }
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$BIN" "$HOME/.autohand007"; chmod 700 "$HOME/.autohand007"
cp "autohand007-$A" "$APP/Contents/MacOS/autohand007.new"; chmod 755 "$APP/Contents/MacOS/autohand007.new"; mv -f "$APP/Contents/MacOS/autohand007.new" "$APP/Contents/MacOS/autohand007"
cp "$ICON" "$APP/Contents/Resources/flyhigh.icns"
cat > "$APP/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>CFBundleIdentifier</key><string>$ID</string><key>CFBundleName</key><string>autohand007</string><key>CFBundleDisplayName</key><string>flyhigh</string><key>CFBundleIconFile</key><string>flyhigh</string><key>CFBundleExecutable</key><string>autohand007</string><key>CFBundlePackageType</key><string>APPL</string><key>NSHumanReadableCopyright</key><string>flyhigh, invented and built by Hiro DXB</string><key>CFBundleShortVersionString</key><string>1.0</string><key>LSMinimumSystemVersion</key><string>11.0</string><key>LSUIElement</key><true/><key>NSHighResolutionCapable</key><true/><key>NSMicrophoneUsageDescription</key><string>autohand007 hears the task you speak. While idle it only waits for a wake phrase.</string><key>NSSpeechRecognitionUsageDescription</key><string>autohand007 turns your spoken task into words on this Mac, with the Mac's own speech.</string></dict></plist>
P
xattr -dr com.apple.quarantine "$APP" 2>/dev/null || true
# Sign with the Mac's own ad-hoc signer unless a fixed local signer is there, so the Accessibility tick survives new builds.
KC="$HOME/.autohand007/sign.keychain-db"; if [ -f "$KC" ] && security unlock-keychain -p ah007 "$KC" 2>/dev/null && codesign --force --keychain "$KC" --sign "autohand007 local signer" --identifier $ID "$APP" 2>/dev/null; then :; else codesign --force --sign - --identifier $ID "$APP"; fi
[ -f "$HOME/.autohand007/config" ] || { cat > "$HOME/.autohand007/config" <<C
# The brain is whatever AI model you like; it is not part of flyhigh. One of:
#   brain = local      an open model on this Mac through a model server          model = its name
#   brain = api        any chat completions address                      url = https://example.com/v1/chat/completions   key = ...   model = ...
#   brain = command    any command that reads a question and prints the answer          command = ...
# Several at once: name them yourself, then say "use fast" or click brain in the window.
#   fast url = ...     fast key = ...     fast model = ...     brains = local, fast
# voice = Daniel     an Apple voice instead of our own, or off
# voice speed = 1.12
# small talk = off   no "yeah?" when called and no "let me check" while thinking
# send = on          sends messages without asking first; paying, deleting, posting and installing still ask
# mic = system       the microphone macOS has chosen, instead of the Mac's own
# ear = off          no wake phrase; only Control Option Space opens it
# api = on           lets other programs of yours send it tasks through ~/.autohand007/door
C
chmod 600 "$HOME/.autohand007/config"; }
ln -sf "$APP/Contents/MacOS/autohand007" "$BIN/autohand007"; ln -sf "$APP/Contents/MacOS/autohand007" "$BIN/flyhigh"
[ -f "$HOME/.autohand007/voice/voice.onnx" ] && "$BIN/autohand007" lines | tail -1      # her short lines, only the missing ones
# Start at login and stay up: the hot key and "voice mode" work straight after a restart. Nothing shows in the Dock.
cat > "$HOME/Library/LaunchAgents/$ID.plist" <<L
<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>Label</key><string>$ID</string><key>ProgramArguments</key><array><string>$APP/Contents/MacOS/autohand007</string><string>app</string></array><key>RunAtLoad</key><true/><key>KeepAlive</key><dict><key>SuccessfulExit</key><false/></dict><key>LimitLoadToSessionType</key><string>Aqua</string><key>ProcessType</key><string>Interactive</string></dict></plist>
L
launchctl bootstrap gui/$(id -u) "$HOME/Library/LaunchAgents/$ID.plist" >/dev/null 2>&1 || true
sleep 1
"$BIN/autohand007" >/dev/null 2>&1 || true
# A flyhigh button in the Dock, put there once. Take it out of the Dock and it stays out.
if [ ! -f "$HOME/.autohand007/dock" ]; then
  defaults read com.apple.dock persistent-apps 2>/dev/null | grep -q autohand007.app || { defaults write com.apple.dock persistent-apps -array-add "<dict><key>tile-data</key><dict><key>file-data</key><dict><key>_CFURLString</key><string>file://$APP/</string><key>_CFURLStringType</key><integer>15</integer></dict><key>file-label</key><string>flyhigh</string></dict><key>tile-type</key><string>file-tile</string></dict>"; killall Dock; }
  touch "$HOME/.autohand007/dock"
fi
# Asked once, and only when a person is at the keyboard
if [ -t 0 ] && ! grep -q '^nickname *=' "$HOME/.autohand007/config"; then
  echo; echo "Hi, I'm flyhigh, your colleague: a light and fast system built by Hiro DXB."; printf "What do you want to call me? Pick a nickname, or press Return for flyhigh: "; read -r N; [ -z "$N" ] || "$BIN/autohand007" nickname "$N"
  if ! grep -q '^brain *=' "$HOME/.autohand007/config"; then
    C="$HOME/.autohand007/config"; echo; echo "Which AI model should I think with? You can change it any time."
    echo "  1  an open model on this Mac"; echo "  2  an API address and key"; echo "  3  a command on this Mac"; printf "Pick 1 to 3, or press Return to choose later: "; read -r K
    case "$K" in
      1) printf "Model name: "; read -r M; printf 'brain = local\nmodel = %s\n' "$M" >> "$C";;
      2) printf "Address (ends in /v1/chat/completions): "; read -r U; printf "Model name: "; read -r M; printf "Key (not shown): "; read -rs Q; echo; printf 'brain = api\nurl = %s\nmodel = %s\nkey = %s\n' "$U" "$M" "$Q" >> "$C";;
      3) printf "Command that reads a question and prints the answer: "; read -r U; printf 'brain = command\ncommand = %s\n' "$U" >> "$C";;
    esac
  fi
  launchctl kickstart -k gui/$(id -u)/$ID >/dev/null 2>&1 || true
fi
echo "Installed ($A, $(du -k "$APP/Contents/MacOS/autohand007" | cut -f1) KB)."
echo "1. Turn on flyhigh (or autohand007) in System Settings, Privacy & Security, Accessibility."
echo "2. Press Control Option Space and say what you want done."
[ -f "$HOME/.autohand007/voice/voice.onnx" ] || echo "3. For flyhigh's own voice: bash voice.sh"
echo "Check it any time with: ~/.local/bin/flyhigh doctor"
