# flyhigh

Hey, this is flyhigh - your colleague on the Mac. You talk, it does the work. Opens your apps, switches windows, types, clicks, sends messages, answers you and remembers things. Even when you're far away from your laptop with just an earphone in.

I'm [Hiro DXB](https://x.com/HiroDXB), I invented and built it. I spent days, if not weeks, on this one because I wanted something way lighter and faster than what's out there. The whole thing is around 200 KB, written in C and Objective-C, and it sleeps in a few MB of memory until you call it.

It's free. Download it, fork it, use it.

## Install

You need a Mac with macOS 11 or newer, Intel or Apple Silicon. Open Terminal, paste this and hit Return:

    curl -fsSL https://raw.githubusercontent.com/hirodefi/flyhigh/main/get.sh | bash

It asks you two things - what you want to call it, and which AI model it should think with. Then just do this:

1. Go to System Settings > Privacy & Security > Accessibility and turn on **flyhigh** (you may see it as autohand007, that's its file name)
2. Press **Control Option Space** once and allow the microphone and speech
3. Say **"hey flyhigh"** - when it answers you, tell it what to do

That's it.

Something not working? Run `~/.local/bin/flyhigh doctor` and it tells you what's wrong.
Want it gone? Same line as above, but end it with `| bash -s remove`

One honest note - I use it on an Intel Mac. The Apple Silicon version is there but I haven't tried it on one yet, so tell me how it goes.

## Things you can say

| Say this | And it does this |
|---|---|
| "hey flyhigh, open Notes" | opens it right away |
| "what time is it" or "how much battery is left" | tells you instantly, no AI needed |
| "switch to the budget window" | finds that window and brings it up |
| "type hello in Notes" | opens it and types |
| "remember that my sister lives in Pune" | keeps it, ask about it any time |
| "forget that" | drops the last thing you told it |
| "stop" | stops right there. Esc or moving the mouse works too |
| "I'll call you Nova" | that's your nickname for it, and "hey Nova" wakes it up |
| "bye flyhigh" | closes the window, still listens for its name |
| "flyhigh shut down" | fully off. Click it in the Dock to bring it back |

You can talk over it too. It stops, listens to you, then carries on.

## Pick your own brain

flyhigh is the system, the brain is up to you. Any AI model you like, and you can change it whenever you want. It's all in `~/.autohand007/config`

An open model running on your Mac (a model server on port 11434):

    brain = local
    model = your-model

Any API with a key:

    brain = api
    url = https://example.com/v1/chat/completions
    key = your-key
    model = your-model

Any command that takes a question and prints the answer:

    brain = command
    command = my-tool --quiet

Got more than one? Give each a name like `fast url`, `fast key`, `fast model`, add `brains = local, fast` and just say "use fast".

## What it can and can't do on your Mac

- It asks you before it sends, posts, pays, deletes or installs anything. If you're tired of saying yes to messages, add `send = on` and it sends them without asking
- It never touches your passwords and never takes screenshots. It reads the text of your windows, that's all
- When it needs the brain, it sends your words, the text of the front window, your window titles and the memories that fit to the brain you picked. If that model runs on your Mac, it stays on your Mac
- Your voice is understood on your Mac if macOS supports your language, if not Apple does it. `doctor` tells you which one
- Its memory is a simple file on your Mac. `~/.local/bin/flyhigh memory` shows it, `~/.local/bin/flyhigh forget memory` clears it

## Want to build it yourself?

Run `xcode-select --install` once, then `./dev.sh` in this folder - it tests, builds and installs. For its own voice run `bash voice.sh` (around 100 MB). How everything works is in [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md).

Why C? We tried the same job in C and in Blood 0.0.25 on my Intel Mac. C took 0.29 to 0.31 seconds and 9 KB, Blood took 0.33 to 0.35 seconds and 130 KB. Just our own test, but that settled it for us.

## License

Free for anything noncommercial. Change it, share it, build on it. Just two things stay in every copy - the name flyhigh, and that it was invented and built by Hiro DXB. Full text in [LICENSE](LICENSE).

The voice is downloaded separately and has its own licenses: [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx) (Apache 2.0), [espeak-ng](https://github.com/espeak-ng/espeak-ng) (GPL 3) and a [Piper](https://github.com/rhasspy/piper) voice made from the [Hi-Fi-CAPTAIN](https://ast-astrec.nict.go.jp/en/release/hi-fi-captain/) recordings (CC BY-NC-SA 4.0).
