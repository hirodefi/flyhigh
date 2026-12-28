#!/bin/bash
# Finds an AI tool you already use in Terminal and sets it as flyhigh's brain. Run: bash brain.sh NAME [model]
# It knows no brands: it looks for the program, reads its help, tries how it likes to be asked, and keeps what works.
C="${FLYHIGH_CONFIG:-$HOME/.flyhigh/config}"; N=; M=
for w in $(printf '%s' "$*" | tr '[:upper:]' '[:lower:]' | tr -cd 'a-z0-9._: -'); do case "$w" in cli|command|the|my|tool|use|app|model|with) ;; *) if [ -z "$N" ]; then N=$w; else M="$M${M:+-}$w"; fi;; esac; done
case "$N" in ""|-*|.*|local|api|url|command|*:*) echo "Tell me the name you type in Terminal to start it."; exit 1;; esac
within() { perl -e 'alarm shift; exec @ARGV' "$@"; }
for v in "$HOME"/.nvm/versions/node/*/bin; do [ -d "$v" ] && MORE="$v:$MORE"; done
X=$(PATH="$PATH:$HOME/.local/bin:$HOME/bin:/opt/homebrew/bin:/usr/local/bin:$HOME/.npm-global/bin:$HOME/.bun/bin:$HOME/.cargo/bin:$MORE" type -P "$N")
[ -n "$X" ] || { echo "I can't find $N on this Mac. Is that the name you type in Terminal to start it?"; exit 1; }
echo "Found $N, trying it out"
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; cd "$D" || exit 1
HELP=$(within 15 "$X" --help </dev/null 2>&1); has() { printf '%s' "$HELP" | grep -qE -- "(^|[ ,])$1([ ,=<[]|\$)"; }
RUN="exec env PATH=\"$(dirname "$X"):/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin\" \"$X\""; ASK="Reply with the single word: ready"; CMD=; STYLE=
if has --input-format && has --output-format && printf '%s' "$HELP" | grep -q stream-json; then      # it can stay open and stream: the fastest way
  T="$RUN"; has --print && T="$T --print"; [ -n "$M" ] && has --model && T="$T --model $M"; has --effort && T="$T --effort low"
  has --tools && T="$T --tools \"\""; has --strict-mcp-config && T="$T --strict-mcp-config"; has --no-session-persistence && T="$T --no-session-persistence"; has --setting-sources && T="$T --setting-sources \"\""      # it only thinks, the hands are flyhigh's
  has --system-prompt && T="$T --system-prompt \"You are flyhigh, the person's colleague on this Mac, built by Hiro DXB. Never introduce yourself as anything else. You only reply with steps, one per line.\""
  T="$T --input-format stream-json --output-format stream-json"; has --include-partial-messages && T="$T --include-partial-messages"; has --verbose && T="$T --verbose"
  printf '{"type":"user","message":{"role":"user","content":[{"type":"text","text":"%s"}]}}\n' "$ASK" | within 60 /bin/sh -c "$T" 2>/dev/null | grep -q '"text_delta"' && { CMD=$T; STYLE=stream; }
fi
if [ -z "$CMD" ]; then
  if [ -n "$M" ]; then set -- "run $M" "-p --model $M" "exec --model $M -"; else set -- "-p" "exec -" "run" "-"; fi
  for a in "$@"; do printf '%s\n' "$ASK" | within 45 /bin/sh -c "$RUN $a" 2>/dev/null | tail -5 | grep -qi 'ready' && { CMD="$RUN $a"; break; }; done
fi
[ -n "$CMD" ] || { echo "$N is here but it gave no answer. Start it once in Terminal and sign in, then run: ~/.local/bin/flyhigh brain $N"; exit 1; }
[ ${#CMD} -lt 900 ] || { echo "The path to $N is too long for me."; exit 1; }
K=$(printf '%s' "$N" | tr -c 'a-z0-9_-' '-'); touch "$C"; chmod 600 "$C"; L=$(sed -n 's/^brains *= *//p' "$C" | head -1); case ", $L," in *", $K,"*) ;; *) L="$L${L:+, }$K";; esac
awk -v k="$K" 'index($0, "brain =") == 1 || index($0, "brains =") == 1 || index($0, k " command =") == 1 || index($0, k " style =") == 1 { next } { print }' "$C" > "$D/c" || exit 1
{ cat "$D/c"; echo "brain = $K"; echo "brains = $L"; [ -z "$STYLE" ] || echo "$K style = $STYLE"; echo "$K command = $CMD"; } > "$D/n" && cat "$D/n" > "$C" && echo "Done, I think with $N${M:+ ($M)} now."
