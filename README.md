# flyhigh

**Can't afford Skydive? Don't have a big machine or a GPU?**

Meet flyhigh - free, all the code is open, and I think she works better than anything you've used so far. Be on a call with her. Keep talking, and she still gets things done while you talk ;)

**What she can do**

- Opens your apps, finds and switches between all your windows
- Types, clicks, double clicks, right clicks, drags and sends messages for you
- Takes a screenshot and attaches it, or any file, to your email or chat
- Finds, opens, moves and copies your files, puts them in the Trash when you say yes
- Puts windows side by side, changes volume and brightness, plays your music, locks the screen
- Points at things on your screen when you ask "where do I change this?"
- Answers you out loud, and you can talk over her any time
- Remembers what you tell her and what you two were doing
- Works from across the room, with just an earphone in

**Why she's great**

- **Tiny but lethal** - the whole app is just a few hundred KB
- **A drop of your RAM** - around 6 MB while she waits for you, around 160 MB more on a call because of her voice
- **No GPU needed** - she runs on a normal Mac, even an old Intel one
- **Fast** - time, date and battery come back instantly, no AI needed
- **Any brain you like** - a model on your own Mac, any API or any command

I'm [Hiro DXB](https://x.com/HiroDXB), I built her. I spent days, if not weeks, on this one because I wanted something way lighter and faster than what's out there. She's written in C and Objective-C. Download her, fork her, use her.

## Install

You need a Mac with macOS 11 or newer, Intel or Apple Silicon. Open Terminal, paste this and hit Return:

    curl -fsSL --connect-timeout 6 https://raw.githubusercontent.com/hirodefi/flyhigh/main/get.sh | bash

Or simply send this git to your AI/agent and ask it to install - add two permissions (Accessibility and microphone) and you are ready to go in under 10 seconds. If you want her voice too, that's another 27 MB to download.

It asks you three things - do you want flyhigh to talk to you in voice or only text in response, what you want to call it, and which AI model it should think with. Then just do this:

1. macOS asks if flyhigh may control your Mac - click **Open System Settings** and turn on **flyhigh** (it's in Privacy & Security > Accessibility)
2. Press **Control Option Space** once and allow the microphone and speech
3. Say **"hey flyhigh"** - when it answers you, tell it what to do

That's it.

**Voice is optional.** Do you want flyhigh to talk to you in voice, or only text in response? Pick only text and you skip a 27 MB download. You can still speak or type to her, she just answers on the screen. Changed your mind? Same line as above, but end it with `| bash -s voice`

**Want to switch her voice?** Run `~/.local/bin/flyhigh voice kristin` in Terminal - you can pick `kristin`, `ljspeech`, `cori`, `alba`, or `first` to go back to the one she came with.

**Too slow or too fast?** Just tell her "talk faster" or "talk slower", or run `~/.local/bin/flyhigh pace 1.3`.

**She mishears you?** Give her a second ear. It listens to your whole sentence again the moment you pause, takes about a tenth of a second, and everything stays on your Mac. In our test with 48 spoken commands the Mac alone got 28 fully right, with the second ear it was 44. With noise around it went from 8 to 38. Those were computer voices, so your numbers will be different. It's English only, 71 MB to download and around 110 MB more RAM on a call. Same line as above, but end it with `| bash -s ear`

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
| "find my tax file and open it" | looks for it and opens it |
| "put this window on the left" | done, no AI needed |
| "take a screenshot and email it to Sam" | does it, and asks before sending |
| "volume 30" or "next song" | same, instant |
| "show me where to turn on dark mode" | points at it on your screen |
| "stop" | stops right there. Esc or moving the mouse works too |
| "I'll call you Nova" | that's your nickname for it, and "hey Nova" wakes it up |
| "bye flyhigh" | closes the window, still listens for its name |
| "flyhigh shut down" | fully off. Click it in the Dock to bring it back |

While it works you only see its small icon at the bottom left. Click the icon to see what it's doing or to type, click again to hide it.

You can talk over it too. It stops, listens to you, then carries on.

## Pick your own brain

flyhigh is the system, the brain is up to you. Any AI model you like, and you can change it whenever you want. It's all in `~/.flyhigh/config`

Already use an AI tool in Terminal? Just type its name when the installer asks, or any time later:

    ~/.local/bin/flyhigh brain name-of-your-tool

She finds it on your Mac, works out how to talk to it and sets it up herself. Add a model name after it if you want a certain one.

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

Want it to always do something your way? Add a line like `instructions = Use Mail for email. Keep answers short.`

Got more than one brain? Give each a name like `fast url`, `fast key`, `fast model`, add `brains = local, fast` and just say "use fast".

## What it can and can't do on your Mac

- It asks you before it sends, posts, pays, deletes or installs anything. If you're tired of saying yes to messages, add `send = on` and it sends them without asking
- It never touches your passwords. It reads the text of your windows, that's all. It takes a screenshot only when you ask, and it's just a file on your Mac. So it can't see what's inside a picture, a video or a game yet
- It only works with your own files. Hidden files, your Library folder and the system are off limits, and it never writes over a file
- When it needs the brain, it sends your words, the text of the front window, your window titles and the memories that fit to the brain you picked. If that model runs on your Mac, it stays on your Mac
- Your voice is understood on your Mac if macOS supports your language, if not Apple does it. `doctor` tells you which one
- Its memory is a simple file on your Mac. `~/.local/bin/flyhigh memory` shows it, `~/.local/bin/flyhigh forget memory` clears it

## Want to build it yourself?

Run `xcode-select --install` once, then `./dev.sh` in this folder - it tests, builds and installs. For its own voice run `bash voice.sh`, for the second ear `bash ear.sh`. How everything works is in [docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md).

Why C? We tried the same job in C and in Blood 0.0.25 on my Intel Mac. C took 0.29 to 0.31 seconds and 9 KB, Blood took 0.33 to 0.35 seconds and 130 KB. Just our own test, but that settled it for us.

## License

Free for anything noncommercial. Change it, share it, build on it. Just two things stay in every copy - the name flyhigh, and that it was built by Hiro DXB. Full text in [LICENSE](LICENSE).

The second ear is [Peel Listen 1](https://huggingface.co/BananaPeelLabs/peel-listen-1) by Banana Peel Labs (Apache 2.0), also downloaded separately.

The voice is downloaded separately and has its own licenses: [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx) (Apache 2.0), [espeak-ng](https://github.com/espeak-ng/espeak-ng) (GPL 3) and a [Piper](https://github.com/rhasspy/piper) voice made from the [Hi-Fi-CAPTAIN](https://ast-astrec.nict.go.jp/en/release/hi-fi-captain/) recordings (CC BY-NC-SA 4.0), packed smaller by us. The other voices: Kristin, LJSpeech and Cori are public domain, Alba is CC BY 4.0.
