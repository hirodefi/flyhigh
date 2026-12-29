#!/bin/bash
# Installs flyhigh for this user only. Run: bash install.sh      Remove: bash install.sh remove
set -e; cd "$(dirname "$0")"; HERE=$PWD
[ "$(uname -s)" = Darwin ] || { echo "Run this on the Mac."; exit 1; }
APP="$HOME/Applications/flyhigh.app"; BIN="$HOME/.local/bin"; ID=com.hirodxb.flyhigh
# Stop the launch agent first so it cannot relaunch the app while the bundle is being rewritten (that race
# gave macOS an unsigned app and a fresh Accessibility prompt on every install).
launchctl bootout gui/$(id -u)/$ID >/dev/null 2>&1 || true
pkill -x flyhigh 2>/dev/null || true
sleep 1
if [ "$1" = remove ]; then launchctl bootout gui/$(id -u)/$ID >/dev/null 2>&1 || true; rm -f "$HOME/Library/LaunchAgents/$ID.plist"; 
  for P in Accessibility Microphone SpeechRecognition; do tccutil reset $P $ID >/dev/null 2>&1 || true; done      # while the app is still there, or macOS refuses
  rm -rf "$APP"; rm -f "$BIN/flyhigh" "$HOME/.flyhigh/dock"
  D=$(mktemp); defaults export com.apple.dock "$D"; I=0; F=      # our Dock button, and nothing else
  while U=$(/usr/libexec/PlistBuddy -c "Print :persistent-apps:$I" "$D" 2>/dev/null); do case "$U" in *"$APP/"*) /usr/libexec/PlistBuddy -c "Delete :persistent-apps:$I" "$D"; F=1;; *) I=$((I+1));; esac; done
  [ -z "$F" ] || { defaults import com.apple.dock "$D"; killall Dock; }; rm -f "$D"
  echo "Removed. Your settings and the voice are still in ~/.flyhigh, delete that folder if you don't want them."; exit 0
fi
case "$(uname -m)" in x86_64) A=x86_64;; *) A=aarch64;; esac
[ -f "flyhigh-$A" ] || cd out 2>/dev/null || true; [ -f "flyhigh-$A" ] || { echo "Build it first: ./build.sh"; exit 1; }
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$BIN" "$HOME/.flyhigh"; chmod 700 "$HOME/.flyhigh"
cp "flyhigh-$A" "$APP/Contents/MacOS/flyhigh.new"; chmod 755 "$APP/Contents/MacOS/flyhigh.new"; mv -f "$APP/Contents/MacOS/flyhigh.new" "$APP/Contents/MacOS/flyhigh"
"$APP/Contents/MacOS/flyhigh" icon "$APP/Contents/Resources/flyhigh.icns" || true; cp "$HERE/brain.sh" "$HERE/voice.sh" "$HERE/ear.sh" "$APP/Contents/Resources/"      # it draws its own icon
cat > "$APP/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>CFBundleIdentifier</key><string>$ID</string><key>CFBundleName</key><string>flyhigh</string><key>CFBundleDisplayName</key><string>flyhigh</string><key>CFBundleIconFile</key><string>flyhigh</string><key>CFBundleExecutable</key><string>flyhigh</string><key>CFBundlePackageType</key><string>APPL</string><key>NSHumanReadableCopyright</key><string>flyhigh, built by Hiro DXB</string><key>CFBundleShortVersionString</key><string>1.4.0</string><key>LSMinimumSystemVersion</key><string>11.0</string><key>LSUIElement</key><true/><key>NSHighResolutionCapable</key><true/><key>NSMicrophoneUsageDescription</key><string>flyhigh hears the task you speak. While idle it only waits for a wake phrase.</string><key>NSSpeechRecognitionUsageDescription</key><string>flyhigh turns your spoken task into words on this Mac, with the Mac's own speech.</string></dict></plist>
P
xattr -dr com.apple.quarantine "$APP" 2>/dev/null || true
# Sign with the Mac's own ad-hoc signer unless a fixed local signer is there, so the Accessibility tick survives new builds.
KC="$HOME/.flyhigh/sign.keychain-db"; if [ -f "$KC" ] && security unlock-keychain -p flyhigh "$KC" 2>/dev/null && codesign --force --keychain "$KC" --sign "$(security find-identity "$KC" | awk '/\) [0-9A-F]+ /{print $2; exit}')" --identifier $ID "$APP" 2>/dev/null; then :; else codesign --force --sign - --identifier $ID "$APP" 2>/dev/null; tccutil reset Accessibility $ID >/dev/null 2>&1 || true; fi      # each version is a new program to macOS: an old tick would look on and not work
[ -f "$HOME/.flyhigh/config" ] || { cat > "$HOME/.flyhigh/config" <<C
# The brain is whatever AI model you like; it is not part of flyhigh. One of:
#   brain = local      an open model on this Mac through a model server          model = its name
#   brain = api        any chat completions address                      url = https://example.com/v1/chat/completions   key = ...   model = ...
#   brain = command    any command that reads a question and prints the answer          command = ...
# Several at once: name them yourself, then say "use fast" or click brain in the window.
#   fast url = ...     fast key = ...     fast model = ...     brains = local, fast
# voice = Daniel     an Apple voice instead of our own, or off
# voice speed = 1.2  or say "talk faster"
# voice pause = 1    how long she stops at a full stop: 0.5 is half, 2 is double
# small talk = off   no "yeah?" when called and no "let me check" while thinking
# send = on          sends messages without asking first; paying, deleting, posting and installing still ask
# instructions = Use Mail for email. Keep answers short.
# mic = system       the microphone macOS has chosen, instead of the Mac's own
# second ear = off   only the Mac's own ear, also when the second one is there
# ear = off          no wake phrase; only Control Option Space opens it
# api = on           lets other programs of yours send it tasks through ~/.flyhigh/door
C
chmod 600 "$HOME/.flyhigh/config"; }
F="$HOME/.flyhigh/config"      # only text in response. "voice" takes that back
case "$FLYHIGH_MODE" in text) grep -q '^voice *=' "$F" || echo 'voice = off' >> "$F";; voice) sed -i '' -e '/^voice = off$/d' "$F";; esac
ln -sf "$APP/Contents/MacOS/flyhigh" "$BIN/flyhigh"
[ -f "$HOME/.flyhigh/voice/voice.onnx" ] && "$BIN/flyhigh" lines | tail -1      # her short lines, only the missing ones
# Start at login and stay up: the hot key and "voice mode" work straight after a restart. Nothing shows in the Dock.
cat > "$HOME/Library/LaunchAgents/$ID.plist" <<L
<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>Label</key><string>$ID</string><key>ProgramArguments</key><array><string>$APP/Contents/MacOS/flyhigh</string><string>app</string></array><key>RunAtLoad</key><true/><key>KeepAlive</key><dict><key>SuccessfulExit</key><false/></dict><key>LimitLoadToSessionType</key><string>Aqua</string><key>ProcessType</key><string>Interactive</string></dict></plist>
L
launchctl bootstrap gui/$(id -u) "$HOME/Library/LaunchAgents/$ID.plist" >/dev/null 2>&1 || true
sleep 1
"$BIN/flyhigh" >/dev/null 2>&1 || true
# A flyhigh button in the Dock, put there once. Take it out of the Dock and it stays out.
if [ ! -f "$HOME/.flyhigh/dock" ]; then
  defaults read com.apple.dock persistent-apps 2>/dev/null | grep -q flyhigh.app || { defaults write com.apple.dock persistent-apps -array-add "<dict><key>tile-data</key><dict><key>file-data</key><dict><key>_CFURLString</key><string>file://$APP/</string><key>_CFURLStringType</key><integer>15</integer></dict><key>file-label</key><string>flyhigh</string></dict><key>tile-type</key><string>file-tile</string></dict>"; killall Dock; }
  touch "$HOME/.flyhigh/dock"
fi
# Asked once, and only when a person is at the keyboard
if [ -t 0 ] && ! grep -q '^nickname *=' "$HOME/.flyhigh/config"; then
  echo; echo "Hi, I'm flyhigh, your colleague: a light and fast system built by Hiro DXB."; printf "What do you want to call me? Pick a nickname, or press Return for flyhigh: "; read -r N; [ -z "$N" ] || "$BIN/flyhigh" nickname "$N"
  if ! grep -q '^brain *=' "$HOME/.flyhigh/config"; then
    C="$HOME/.flyhigh/config"; echo; echo "Which AI model should I think with? You can change it any time."
    echo "Type the name of the AI tool you use in Terminal and I set it up myself, or pick a number:"; echo "  1  an open model on this Mac"; echo "  2  an API address and key"; echo "  3  my own command"; printf "Name or number, or press Return to choose later: "; read -r K
    case "$K" in
      1) printf "Model name: "; read -r M; printf 'brain = local\nmodel = %s\n' "$M" >> "$C";;
      2) printf "Address (ends in /v1/chat/completions): "; read -r U; printf "Model name: "; read -r M; printf "Key (not shown): "; read -rs Q; echo; printf 'brain = api\nurl = %s\nmodel = %s\nkey = %s\n' "$U" "$M" "$Q" >> "$C";;
      3) printf "Command that reads a question and prints the answer: "; read -r U; printf 'brain = command\ncommand = %s\n' "$U" >> "$C";;
      "") ;;
      *) bash "$APP/Contents/Resources/brain.sh" "$K" || true;;
    esac
  fi
  launchctl kickstart -k gui/$(id -u)/$ID >/dev/null 2>&1 || true
fi
echo "Installed ($A, $(du -k "$APP/Contents/MacOS/flyhigh" | cut -f1) KB)."
echo "1. macOS asks if flyhigh may control this Mac: click Open System Settings and turn on flyhigh."
echo "2. Press Control Option Space and say or type what you want done."
[ -f "$HOME/.flyhigh/voice/voice.onnx" ] || echo "3. Want her to answer in voice later? Run the install line again, ending with: | bash -s voice"
echo "Check it any time with: ~/.local/bin/flyhigh doctor"
