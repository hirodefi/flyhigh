# How flyhigh works

## Files
| File | Job |
|---|---|
| src/core.c, core.h | Decides: plans, finds controls by name, guards risky steps, remembers. Touches nothing itself |
| src/mac.c | Acts: reads windows, clicks, types, talks to the brain, command line, the door for other programs |
| src/app.m, app.h | The flyhigh window, the ear, which apps are there, habits, resting |
| src/voice.c | Our own voice: the helper that makes the sound, and the deck that plays, pauses and drops it |
| brain.sh | Finds an AI tool on this Mac by its name, reads its help, tries it and sets it as the brain. It knows no brands |
| voice.sh | Fetches a voice, checked by checksum. It travels packed, one byte for each weight, and `flyhigh unpack` makes it a normal model again, so it is small to send and just as fast to run |
| tools/pack.py | Packs a voice for sending |
| ear.sh | Fetches the second ear, checked by checksum |
| src/mac.h | The few macOS functions we use, declared by hand, so it builds without Apple's toolkit |
| test/test.c | Checks the core with pretend hands |
| test/brain.c | The real brain with a pretend Mac |
| build.sh, test.sh, dev.sh, install.sh | Build both programs, test, do everything, install or `install.sh remove` |

## One task, start to finish
1. **Instant:** `instant()` answers common things ("open Safari", "search for shoes", "new tab") with no brain.
2. **Memory:** `recall()` looks for a learned task or pattern. If a remembered step no longer fits, that memory is dropped and the brain takes over.
3. **Brain:** it gets the rules, the task, what was done so far and the front window as text. No history, so questions stay small.
4. **Streaming:** each step runs the moment its line arrives, while the brain is still writing.
5. **Looking again:** `look`, or a failed step, sends the new window back. Limits: 15 questions, 4 failures in a row, 120 steps.
6. **Learning:** only clean runs with no failures and no spoken answers are kept.

## Steps the brain can write
`open` app, `url` address, `click` name, `fill` name = text, `type` text, `key` cmd+t, `menu` File > New Window, `scroll` up or down, `wait` name, `look`, `say` text, `done`.
Everything else goes through one door, `act` in core.h:

| Step | What it does |
|---|---|
| `double click`, `right click`, `hover` name, `drag` name to name | The mouse. Open menus are listed after `look` |
| `set` name = number | Sliders and steppers, also in % |
| `select` words | Selects them in the field with the cursor |
| `read` name, clipboard or selection | Gives all of the text, the list of controls only shows the first 72 letters |
| `point` name = note | A ring and a note on the screen, for 9 seconds |
| `arrange` left, right, top, bottom, full, center, minimise, next screen | The front window |
| `volume`, `brightness`, `media`, `lock`, `sleep`, `pause` | The Mac itself |
| `menubar` name or list | The icons at the top right |
| `find file`, `files`, `open file`, `show file`, `move file`, `copy file`, `new folder`, `trash file` | The person's own files |
| `clip file` | Puts a file on the clipboard, so Cmd+V attaches it to a mail or chat |
| `screenshot` | macOS takes it (Shift Command 3), we only hand over the path of the file |
A control is found by exact name first, then start of name, then part of it. A real control beats a label. If several match, the brain must use the number, like `click #12`.

## Memory file
`~/.flyhigh/learned.txt`, plain text. The brain marks the words that can change: `done start a note saying {buy milk}`.
The pattern is only kept when those exact words were typed or filled in. The blank is stored as an invisible character (codes 1 to 4). Oldest tasks go first when it passes 256 KB.

## Guard
- Risky words on the real control ("send", "delete", "pay", "install" and so on, in `risky()`) bring up a question. No answer in 60 seconds means no.
- Return asks after typing, except in search and address boxes. Cmd+Return and Cmd+Delete always ask, and so does Cmd+Shift+D, which sends in mail apps, unless sending is allowed.
- Files: only inside the person's home folder and other disks, never hidden ones or Library, and links are followed first so they cannot lead out. Nothing is written over. The Trash asks, and so does opening a file that can run something.
- Text marked as secret, or that looks like a password or code, is not read from the clipboard.
- A reply on a website is public, so it always asks, also with `send = on`. Mail and chat pages do not count as public.
- Only http, https and mailto addresses open; a mailto opens a filled in mail and sends nothing. App names cannot carry options or paths.
- Steps from memory go through the same guard, and never type unless a text field has the cursor.

The guard is a safety net, not a guarantee: a button with an unusual or non-English label can slip past the word list.

## The brain
A command with `style = stream` can take seconds to start, so it is started when voice mode opens and is ready when you stop talking. It is closed with the box and never kept while idle.
`brain = api`, `local`, `command` or a name the person set up (`NAME url`, `NAME key`, `NAME model`, or `NAME file` for a settings file that already holds them; it is only read). No model is part of flyhigh.

## The ear
AudioQueue gives 16 kHz sound ten times a second. The speech recogniser starts only when the sound is louder than the room, and gets the last second as well, so the first word is not lost. AVAudioEngine was dropped: it kept rebuilding its own device and cost 4 to 10% processor.
A microphone that gives nothing at all for ten seconds is opened again, then with the one macOS has chosen.
Names of apps come most used first (habits.txt: each use adds 1, and that halves every two weeks), so a misheard name leans to the apps in daily use.

## Voice
`flyhigh voice` is a helper that starts with voice mode and ends when the window goes. It loads a Piper model through sherpa-onnx and sends back sound one sentence at a time; a long first sentence stops at a comma, so it starts sooner. It holds about 160 MB while open and uses no processor while waiting.
While a conversation is open the microphone goes through the echo cancelling of macOS (the one phone calls use), so she does not hear herself: measured, what is left of her voice is more than 50 times smaller. It starts beside the light way and hands back to it, so no word is lost. Bluetooth earphones make no echo and do without. On other speakers her words are kept from the recogniser until somebody is clearly louder. `echo = off` turns it off.
The second ear (optional, `bash ear.sh`, English only) is `flyhigh words`, a helper like the voice: it starts with a conversation, ends with it and holds about 110 MB. The Mac's own recogniser still wakes her and writes while you talk. After a quarter of a second of quiet the whole sentence goes to the second ear, which knows the names of your apps and answers in 0.1 to 0.2 seconds, inside the pause that is waited anyway. Its words are taken unless the first ear heard figures, an address or the wake phrase, or it lost half the sentence. Longer than 28 seconds, over her own voice, or when it fails, the first ear's words stay. Measured on 12 commands in four computer voices: clean 44 of 48 fully right against 28 with the first ear alone, noisy 38 against 8. `second ear = off` turns it off.
When the person starts talking the deck pauses in place, and goes on when they have finished. "stop" drops the rest. If the helper fails, the Apple voice says the line.
"Mm", "hm" and "mhm" have no vowel, so the voice would spell them letter by letter. `sayable` in the core writes them as a sound it knows before they are spoken.
Short lines ("Yeah?", "Let me check") are made once by `flyhigh lines` and kept in ~/.flyhigh/voice/said, so they play at once. They are said when it is called without a task, when the brain has been thinking for half a second, and then again after pauses of 2, 3.5, 5 seconds and so on. An answer that took a while opens with "found it" or the like, but not when nothing was found. None of these are shown in the window.

## Memory and speed
`SELF` in core.c tells the brain what flyhigh is; a line from mac.c adds the time, the brain in use and how long the last answers took.
~/.flyhigh/memory.txt holds one line per fact (F) and per conversation (C). `recollect()` picks all recent facts and up to five conversations that share the rarest words with the task; those go to the brain with it. Lines that look like passwords, codes or card numbers are not kept. "remember that ..." and "forget that" work without the brain.
Time, day, date, battery, open windows and apps, and simple sums are answered by `known()` in about a millisecond.
Thinking ahead: after 0.4 s of silence the question goes to the brain while the person may still be finishing. If they say more, that answer is dropped, which costs one extra question. Nothing is done before they have finished. The next one warms up while the present one answers.

## The voice they hear
The voice (hfc_female) was made from recordings that allow non-commercial use only. Another one is needed before flyhigh is sold.

## Resting
A minute after its last use the program starts itself anew in the same process, which gives back what the window and speech took.

## Reading Chromium apps (VS Code, Brave, Chrome, Slack)
They report an empty AXVisibleRows, which must be ignored, and squash everything scrolled out of view to 1 point, which must be skipped.

## Settings: ~/.flyhigh/config
| Line | Meaning |
|---|---|
| `brain = ` | local (a model server on this Mac), api, command, or a name you set up |
| `brains = a, b` | The ones the brain button goes through |
| `url = `, `key = `, `model = ` | For `brain = api`; `model` also for local. A brain of your own name takes `NAME url`, `NAME key`, `NAME model` |
| `NAME command`, `NAME style = stream` | A command as a brain, and whether it stays open with one JSON message per line |
| `voice = ` | Name of an Apple voice, or off. Without it our own voice answers, or the best Apple one if voice.sh was not run |
| `send = on` | Presses Send and Return in message boxes without asking. Not for money, terminals, posting or deleting |
| `memory = off` | Keeps no facts or conversations |
| `early = off` | Does not think ahead |
| `mic = system` | Use the microphone macOS has chosen. Without it the Mac's own is used, also with earphones in |
| `voice speed`, `voice pitch`, `voice volume` | 1.2 (1 is the pace of the recordings), 0.96 (Apple voices only) and 0.8 unless changed. "talk faster" and `flyhigh pace` change the first |
| `voice pause` | 1. The quiet after a full stop is 400 ms, a question 450, a comma that ends a piece 170, all shorter when she talks faster. This multiplies them |
| `ear = off` | No wake phrase, microphone closed while idle |
| `gate = off` | Send all sound to the recogniser, if quiet speech is missed |
| `stats = off` | Start with the CPU row hidden |
| `api = on` | Other programs of this user can send one task per line to ~/.flyhigh/door. They act with flyhigh's permissions, so leave it off unless you use it |
| `trace = on` | Writes everything the ear hears to log.txt. Only for finding faults |

## When something is wrong
| What you see | What to do |
|---|---|
| Nothing on Control Option Space | `open ~/Applications/flyhigh.app`; another app may use the same keys |
| Permission is on but it does nothing | Turn it off and on in System Settings, or remove the entry and install again |
| The brain did not answer | `~/.local/bin/flyhigh doctor`; if it is a command, try it once in Terminal |
| It cannot find a button | `~/.local/bin/flyhigh look 3`, switch to the app, see what it reads |
| It stops by itself | The mouse moved more than about 60 points, or Esc was pressed |
