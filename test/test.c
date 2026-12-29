// A pretend desktop. Same core, fake hands: checks the guard, waiting, memory and stopping without a Mac.
#include "../src/core.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
static char did[8000], script[4][2000], mem[300000]; static int asks, yes, confirms, stopat = -1, ticks, late, foc = -1, said; static Screen W;
static void rec(const char *a, const char *b) { strcat(did, a); strcat(did, b); strcat(did, "|"); }
static void put(const char *r, const char *n, int f) { Item *i = W.it + W.n++; memset(i, 0, sizeof *i); strcpy(i->role, r); strcpy(i->name, n); i->flags = f; }
static int look(void *m, Screen *s) { ticks++; if (late && ticks > late) { put("button", "Later", 0); late = 0; } *s = W; return 1; }
static int front(void *m, char *o, size_t n) { snprintf(o, n, "%s", W.app); return 1; }
static void drop(void *m, Screen *s) {}
static int press(void *m, Item *i) { rec("press ", i->name); return 1; }
static int focus(void *m, Item *i) { for (foc = 0; foc < W.n; foc++) if (!strcmp(W.it[foc].name, i->name)) return 1; foc = -1; return 0; }
static int focused(void *m, Item *i) { if (foc < 0) return 0; *i = W.it[foc]; return 1; }
static int type(void *m, const char *t) { rec("type ", t); return 1; }
static int key(void *m, const char *t) { rec("key ", t); return 1; }
static int scroll(void *m, int n) { rec("scroll", n > 0 ? "+" : "-"); return 1; }
static int openapp(void *m, const char *a) { rec("open ", a); strcpy(W.app, a); return 1; }
static int url(void *m, const char *a) { rec("url ", a); return 1; }
static int browser(void *m) { rec("browser", ""); return 1; }
static int quitapp(void *m, const char *a) { rec("quit ", a); return 1; }
static int menu(void *m, const char *a) { rec("menu ", a); return 1; }
static int confirm(void *m, const char *a) { confirms++; return yes; }
static void note(void *m, const char *a) {} static void say(void *m, const char *a) { said++; rec("say ", a); }
static int stopped(void *m) { return stopat >= 0 && ticks >= stopat; } static void nap(void *m, int ms) {}
static int askb(void *m, const char *p, int (*line)(void *, char *), void *x) { if (asks > 3) return 0; char b[2000]; strcpy(b, script[asks++]); char *s = 0; for (char *l = strtok_r(b, "\n", &s); l; l = strtok_r(0, "\n", &s)) if (!line(x, l)) break; return 1; }
static size_t load(void *m, char *p, size_t n) { return snprintf(p, n, "%s", mem); }
static void store(void *m, const char *p) { strcpy(mem, p); }
static size_t wins(void *m, char *o, size_t n) { return snprintf(o, n, "Code: All good (front)\nCode: rocket\n"); }
static int win(void *m, const char *t) { rec("window ", t); return windowscore("Code", "rocket", t) > 0; }
static int fakewin(const char *t) { int a = windowscore("Code", "rocket - workshop [SSH: server]", t), b = windowscore("Code", "All good - Studio", t); return a > b ? a : b; }
static char kept[200]; static void keepfact(void *m, const char *s) { strcpy(kept, s); }
static Hands H = {0, look, front, drop, press, focus, focused, type, key, scroll, openapp, url, browser, quitapp, menu, confirm, note, say, stopped, nap, askb, load, store, 0, wins, keepfact, win};
static void reset(void) { *did = 0; memset(script, 0, sizeof script); asks = yes = confirms = ticks = late = said = 0; stopat = foc = -1; memset(&W, 0, sizeof W); strcpy(W.app, "Mail"); }
static int go(const char *t) { *did = 0; asks = confirms = 0; return run(&H, t); }
#define HAS(x) assert(strstr(did, x))
#define NOT(x) assert(!strstr(did, x))
static int fakeapp(const char *a) { return appscore("Safari", a) || appscore("Visual Studio Code", a) || appscore("Google Chrome", a); }
static int plan(const char *t, const char *want) { char o[2000]; int k = instant(t, o, sizeof o); if (want ? !k || strcmp(o, want) : k) { printf("%s -> %s\n", t, k ? o : "(brain)"); return 0; } return 1; }
static int kindof(const char *s, const char *left) { char o[1000]; int k = spoken_kind(s, o, sizeof o); if (left && strcmp(o, left)) { printf("%s -> [%s]\n", s, o); return -1; } return k; }
static char got[300]; static int actok = 1; static int act(void *m, const char *v, const char *a, Item *x, Item *y, char *o, size_t n) { if (!strcmp(v, "runs")) return 0; rec("act ", v); rec("", x ? x->name : a); if (y) rec("onto ", y->name); snprintf(o, n, "%s", got); return actok; }
static void *hold(void *m, void *r) { return r; } static void letgo(void *m, void *r) {}
static void hands(void) {      // the wider set of steps, and its guard
  H.act = act; H.hold = hold; H.letgo = letgo; char o[300];
  #define RUN(s) (strcpy(script[0], s "\ndone x\n"), strcpy(script[1], "done x\n"), *mem = 0, go("handle the window please"))
  reset(); put("row", "Report", 0); put("row", "Archive", 0); put("button", "Delete", 0); put("slider", "Speed", 0); put("field", "Password", FIELD | SECURE); put("row", "Bin", 0);
  RUN("double click Report"); HAS("act double click|Report|"); assert(!confirms); RUN("double click Delete"); NOT("act"); assert(confirms == 1); RUN("right click Report"); HAS("act right click|Report|");
  RUN("drag Report to Archive"); HAS("act drag|Report|onto Archive|"); assert(!confirms); RUN("drag Report to Bin"); NOT("act"); assert(confirms == 1);
  RUN("set Speed = 40"); HAS("act set|Speed|"); RUN("set Report = 40"); NOT("act"); RUN("point Report = open this one"); HAS("act point|Report|"); assert(!*mem);
  RUN("read Password"); NOT("act"); strcpy(got, "my password is hello"); RUN("read clipboard"); assert(asks == 2); strcpy(got, "a long letter"); RUN("read clipboard"); HAS("act read|clipboard|"); assert(asks == 2 && !*mem); *got = 0;
  RUN("trash file ~/a.txt"); NOT("act"); assert(confirms == 1); RUN("open file ~/a.command"); NOT("act"); assert(confirms == 1); RUN("open file ~/a.pdf"); HAS("act open file|~/a.pdf|"); assert(!confirms); yes = 1; RUN("trash file ~/a.txt"); HAS("act trash file|"); yes = 0;
  RUN("move file ~/a b.txt to ~/Documents/c.txt"); HAS("act move file|~/a b.txt to ~/Documents/c.txt|"); assert(!*mem); RUN("find file tax"); HAS("act find file|tax|"); assert(asks == 2); RUN("pause 2"); assert(asks == 1); RUN("pause 900"); assert(asks == 2);
  assert(instant("turn it up", o, 300) && !strcmp(o, "volume up\ndone\n") && instant("set the volume to 30 percent", o, 300) && instant("set volume to 30%", o, 300) && !strcmp(o, "volume 30\ndone\n") && instant("next song", o, 300) && instant("lock my screen", o, 300) && !strcmp(o, "lock\ndone\n") && !instant("volume 300", o, 300));
  RUN("url mailto:sam@example.com?subject=Hi"); HAS("url mailto:sam@example.com"); RUN("url file:///etc/passwd"); NOT("url"); strcpy(got, "~/Desktop/a.png"); *mem = 0; go("take a screenshot"); HAS("act screenshot|"); assert(!asks); *got = 0; RUN("clip file ~/a.png\nkey cmd+v"); HAS("act clip file|~/a.png|key cmd+v|");
  RUN("key cmd+shift+d"); NOT("key"); assert(confirms == 1); RUN("key shift+command+D"); NOT("key"); assert(confirms == 1); send_free = 1; RUN("key cmd+shift+d"); HAS("key cmd+shift+d|"); assert(!confirms); send_free = 0; RUN("key cmd+d"); assert(!confirms);
  reset(); put("button", "Reply", 0); send_free = 1; strcpy(W.app, "Brave Browser"); strcpy(W.title, "Home / X"); RUN("click Reply"); NOT("press"); assert(confirms == 1); strcpy(W.title, "Inbox - Gmail"); RUN("click Reply"); HAS("press Reply"); assert(!confirms); strcpy(W.app, "Mail"); *W.title = 0; RUN("click Reply"); assert(!confirms); send_free = 0;
  H.act = 0; reset(); *mem = 0;
}
int main(void) {
  hands();
  known_app = fakeapp;
  // typing into an app or a session, with and without sending
  assert(plan("type hello there in Code and send", "open Code\ntype hello there\nkey return\ndone\n"));
  assert(plan("type fix the bug in code session flyhigh and press return key", "open code\nclick flyhigh\ntype fix the bug\nkey return\ndone\n"));
  assert(plan("type I live in London", "type I live in London\ndone\n")); assert(plan("type hi in the active session and send it", "type hi\nkey return\ndone\n"));
  assert(plan("type hi in the Bob session", 0));
  assert(plan("open browser and go search for \"vc find\"", "url https://www.google.com/search?q=vc%20find\ndone\n")); assert(plan("search for cats and hit search", "url https://www.google.com/search?q=cats\ndone\n"));
  assert(plan("quit google chrome", "quit google chrome\ndone\n") && plan("close notepad", 0));
  assert(plan("Can you please open the browser?", "browser\ndone\n") && plan("could you close the browser please", "quit browser\ndone\n") && plan("please type yes please", "type yes please\ndone\n") && plan("please", 0));
  // misheard names
  { static const char *const N[] = {"Visual Studio", "Visual Studio Code", "Telegram", "Brave Browser", "Calculator", 0}; char b[300];
    #define FIX(x, y) (strcpy(b, x), hearfix(b, sizeof b, N), strcmp(b, y) ? (printf("%s -> %s\n", x, b), 0) : 1)
    assert(FIX("open we shall judio", "open Visual Studio") && FIX("Can you open visual judio please", "Can you open Visual Studio please") && FIX("open visual studio code", "open visual studio code") && FIX("open tele gram", "open Telegram"));
    assert(FIX("we shall go to the studio today", "we shall go to the studio today") && FIX("type we shall judio", "type we shall judio") && FIX("search for the best brown trousers", "search for the best brown trousers") && FIX("", "")); }
  // talking over the Mac: its own words are not the person's
  { const char *s = "I can see the Finder window. What would you like me to do?";
    assert(barge(s, "I can see the finder window") < 0 && barge(s, "I can sea the find her") < 0 && barge(s, "") < 0);
    const char *h = "I can see the finder open telegram now"; assert(barge(s, h) == (int)(strstr(h, "open") - h)); assert(barge(s, "I can see stop") == 10); }
  // voice
  assert(wake("voice mode") && wake("Hey, flyhigh") && !strcmp("open Notes" , "Hey flyhigh, open Notes" + wake("Hey flyhigh, open Notes")));
  assert(!wake("end voice mode") && !wake("Bye fly high") && !wake("I was telling them the fly high thing") && !wake("butterfly highway") && !wake(""));
  assert(wake_end("and then we all went home hey flyhigh") && wake_end("so anyway voice mode.") && !wake_end("please could you end voice mode") && !wake_end("so the voice mode is good") && !wake_end("yes"));
  assert(kindof("End voice mode.", "") == SAID_END && kindof("open Notes, let\xe2\x80\x99s go", "open Notes") == SAID_GO && kindof("Go!", "") == SAID_GO && kindof("open Notes, go", "open Notes") == SAID_GO);
  assert(kindof("go to bbc.com", "go to bbc.com") == SAID_TASK && kindof("find a place to go", "find a place to go") == SAID_TASK && kindof("Yes.", 0) == SAID_YES && kindof("no", 0) == SAID_NO && kindof("Stop!", 0) == SAID_STOP && kindof("thanks", 0) == SAID_CHAT);
  { char h[400] = ""; habit_add(h, sizeof h, "Notes", 1000); habit_add(h, sizeof h, "Notes", 1000); habit_add(h, sizeof h, "Notes Two", 1000); assert(habit(h, "Notes", 1000) == 2 && habit(h, "Notes Two", 1000) == 1 && !habit(h, "Note", 1000));      // habits grow and fade
    assert(habit(h, "Notes", 1000 + 1209600) == 1 && !habit(h, "Notes", 1000 + 1209600 * 20L)); }
  assert(clause("Done.", 1) == 5 && clause("I opened Notes. It is ready.", 1) == 15 && clause(" ", 1) == 0 && clause("...", 0) == 0 && clause("Version 1.12 is here", 1) == 20);
  { const char *l = "I found three open windows, one of them is the browser, and the others are Notes."; assert(clause(l, 1) == 27 && clause(l, 0) == (int)strlen(l)); }
  assert(sending("Send message") && sending("Send") && sending("Reply") && !sending("Send payment") && !sending("Send $20") && !sending("Send and delete") && !sending("Post reply") && !sending("Delete") && !sending("Sender"));
  { static const char *const lab[] = {"Send message", "Delete", "Send payment"}; for (int i = 0; i < 3; i++) for (send_free = 0; send_free < 2; send_free++) { reset(); put("button", lab[i], 0); sprintf(script[0], "click %s\ndone x\n", lab[i]); *mem = 0; go("handle the window please"); if ((confirms == 0) != (send_free && !i)) { printf("%s, allowed %d: %d questions, did %s\n", lab[i], send_free, confirms, did); assert(0); } }
    for (int i = 0; i < 4; i++) { reset(); send_free = i != 1; put("field", i == 3 ? "Terminal 1" : "Message", FIELD); foc = 0; if (i == 2) put("button", "Pay now", 0); strcpy(script[0], "type hello\nkey enter\ndone x\n"); *mem = 0; go("tell them hello"); if ((confirms == 0) != (i == 0)) { printf("return case %d: %d questions\n", i, confirms); assert(0); } } send_free = 0; reset(); *mem = 0; }
  { const char *T = "rocket - workshop [SSH: server]"; assert(windowscore("Code", T, "rocket") == 80 && windowscore("Code", T, "workshop") == 70 && windowscore("Code", T, "Code: rocket - workshop [SSH: server]") == 100 && windowscore("Code", T, "code rocket") == 50 && windowscore("Code", T, "rokket") == 35 && !windowscore("Code", T, "budget") && !windowscore("Code", T, "Studio")); }
  known_window = fakewin; assert(instant("switch to the rocket window", o, sizeof o) && !strcmp(o, "window rocket\ndone\n")); assert(instant("go to all good", o, sizeof o) && !strcmp(o, "window all good\ndone\n")); assert(instant("open Safari", o, sizeof o) && !strcmp(o, "open Safari\ndone\n")); assert(!instant("switch to the budget window", o, sizeof o));
  reset(); *mem = 0; go("switch to the rocket window"); assert(!strcmp(did, "window rocket|") && !asks); reset(); strcpy(script[0], "window rocket\ndone x\n"); go("show the one where the browser is tested"); HAS("window rocket|"); known_window = 0; reset(); *mem = 0;
  assert(kindof("Yes stop stop", 0) == SAID_STOP && kindof("please stop it now", 0) == SAID_STOP && kindof("stop the music", 0) == SAID_TASK && kindof("yes do it", 0) == SAID_YES);
  assert(stops("Stop reading", 0) && stops("I said stop reading.", 0) && stops("stop what you're doing", 0) && stops("please stop talking now", 0) && !stops("stop the music", 0) && !stops("open the bus stop page", 1) && !stops("", 1) && stops("okay stop the US has struck", 1) && !stops("okay stop the US has struck", 0));
  { reset(); *mem = 0; recent = "You: two headlines\n"; strcpy(script[0], "key down\ndone x\n"); go("read those two"); assert(!*mem); asks = 0; go("yes"); assert(!*mem); go("handle the window please"); recent = ""; reset(); *mem = 0; }
  assert(lookup("what is the news today") && lookup("Find my notes") && !lookup("open Notes and write hello"));
  assert(found("Top news today: a storm is closing airports. Want more?") && !found("I could not find any mail from Sam.") && !found("Which two do you mean?") && !found("Done") && !found("I'm not sure what you mean. Tell me more."));
  assert(fact("What time is it?") == FACT_TIME && fact("what's the time") == FACT_TIME && fact("what day is today") == FACT_DAY && fact("What's today's date") == FACT_DAY && fact("what day is it and what time is it") == FACT_BOTH && fact("what day is tomorrow") == FACT_TOMORROW && fact("how much battery do I have left") == FACT_BATTERY && fact("how many windows are open on my screen") == FACT_WINDOWS);
  assert(fact("how many applications are open right now") == FACT_APPS && needs_brain(&H, "tell me a story about ships") && !needs_brain(&H, "new tab"));
  assert(!fact("what time is it in Tokyo") && !fact("what day is Christmas") && !fact("close all windows") && !fact("open Notes") && !fact("what time is the meeting") && !fact(""));
  assert(sum("what is 12 times 8", o, sizeof o) && !strcmp(o, "96.") && sum("20 percent of 340", o, sizeof o) && !strcmp(o, "68.") && sum("what's 1,200 divided by 7?", o, sizeof o) && !strcmp(o, "171.429.") && !sum("what is 5", o, sizeof o) && !sum("open 3 tabs and 2 windows", o, sizeof o) && !sum("5 divided by 0", o, sizeof o));
  { const char *M = "F\t100\tSam likes short answers\nC\t200\tPerson: news today | You: a storm in Texas closed airports\nC\t300\tPerson: open Notes | You: Done\nC\t400\tPerson: what is in my Notes | You: a shopping list with milk\n"; char b[3000];
    recollect(M, "what did you say about the storms", b, sizeof b); assert(strstr(b, "short answers") && strstr(b, "Texas") && !strstr(b, "milk")); recollect(M, "the shopping", b, sizeof b); assert(strstr(b, "milk") && !strstr(b, "Texas")); recollect(M, "hello", b, sizeof b); assert(strstr(b, "short answers") && !strstr(b, "Texas")); assert(!recollect("", "x", b, sizeof b)); }
  assert(secret("my password is hello") && secret("card 4111 1111 1111 1111") && !secret("my sister lives in Pune") && !secret("call 98765 43210"));
  reset(); *mem = 0; strcpy(script[0], "remember Sam works at night\nsay Good to know.\ndone x\n"); go("I usually work at night by the way"); assert(!strcmp(kept, "Sam works at night") && !*mem); reset();
  assert(identity_ok() && whoami("Who are you?") == 1 && whoami("what's your name") == 1 && whoami("so who are you really") == 1 && whoami("who am I talking to") == 1 && whoami("Who made you") == 2 && whoami("who is your inventor") == 2 && whoami("tell me about yourself") == 3 && whoami("how were you built") == 3 && whoami("which brain are you using right now") == 5 && whoami("what AI model do you use") == 5);
  assert(!whoami("what can you do") && !whoami("who am I") && !whoami("how are you") && !whoami("what do you see") && !whoami("who made this website") && !whoami("open Notes") && !whoami(""));
  { char b[40]; assert(nickname("I'll call you nova.", b, sizeof b) && !strcmp(b, "Nova") && !nickname("I'll call you back tomorrow", b, sizeof b) && !nickname("call me a cab", b, sizeof b)); assert(!wake("hey Nova open Notes")); strcpy(nick, "Nova"); assert(wake("Hey Nova, open Notes") == 10 && wake("hey flyhigh open Notes") && shutoff("nova shut down") && kindof("bye Nova", 0) == SAID_END && !wake("novartis news")); *nick = 0; }
  assert(shutoff("Fly high, shut down.") && shutoff("flyhigh shutdown") && shutoff("shut down flyhigh") && shutoff("Shut down") && shutoff("please turn yourself off") && !shutoff("shut down the mac") && !shutoff("shut down my computer") && !shutoff("turn off bluetooth") && !shutoff("quit Notes") && shutoff("sky high shut down") && wake("hey skyhigh open Notes") == 12 && !shutoff("flyhigh") && !shutoff(""));
  assert(appscore("Google Chrome", "chrome") == 1 && appscore("Notes", "notes") == 3 && !appscore("Notes", "note") && appscore("Brave Browser", "brave") == 2);
  char o[2000]; int m; static Screen s;
  // matching
  reset(); put("text", "Save", 0); put("button", "Save", 0); put("button", "Save as", 0); put("link", "Next", 0); put("link", "Next", 0);
  assert(match(&W, "save", &m) == 1 && !m); assert(match(&W, "\"Save\"", &m) == 1); assert(match(&W, "button Save as", &m) == 2 && !m); assert(match(&W, "Next", &m) == 3 && m); assert(match(&W, "#5", &m) == 4); assert(match(&W, "#99", &m) < 0 && match(&W, "", &m) < 0 && match(&W, "zz", &m) < 0);
  // guard words
  assert(risky("Send") && risky("Delete 3 items") && risky("Pay £20") && risky("Buy now") && risky("Don't Save")); assert(!risky("Sender") && !risky("Postcode") && !risky("Back") && !risky("Repost settings2") && !risky("Undelete"));
  // instant
  assert(instant("open the browser", o, sizeof o) && !strcmp(o, "browser\ndone\n"));
  assert(instant("close the browser", o, sizeof o) && !strcmp(o, "quit browser\ndone\n"));
  assert(instant("quit Safari", o, sizeof o) && !strcmp(o, "quit Safari\ndone\n"));
  assert(instant("close the app", o, sizeof o) && !strcmp(o, "quit front\ndone\n"));
  assert(!instant("close it now please", o, sizeof o));
  assert(instant("Open Safari.", o, sizeof o) && !strcmp(o, "open Safari\ndone\n")); assert(instant("open bbc.co.uk", o, sizeof o) && strstr(o, "url https://bbc.co.uk")); assert(instant("search for a b&c", o, sizeof o) && strstr(o, "q=a%20b%26c\n")); assert(instant("open browser and search for vc find", o, sizeof o) && strstr(o, "url https://www.google.com/search?q=vc%20find\n")); assert(!instant("open Safari and find shoes", o, sizeof o) && !instant("open my last email", o, sizeof o) && !instant("openly", o, sizeof o));
  // streaming pieces
  assert(sse_delta("data: {\"choices\":[{\"delta\":{\"content\":\"a\\n\\\"b\\u00e9\\ud83d\\ude00\"}}]}", o, sizeof o) && !strcmp(o, "a\n\"b\xc3\xa9\xf0\x9f\x98\x80")); assert(!sse_delta("data: {\"delta\":{\"reasoning_content\":\"x\",\"content\":null}}", o, sizeof o) && !sse_delta("data: [DONE]", o, sizeof o)); jesc("a\"\\\n", o, sizeof o); assert(!strcmp(o, "a\\\"\\\\\\u000a"));
  // plan ahead, wait for a late control, remember, then replay with no brain
  reset(); late = 6; put("field", "Subject", FIELD); strcpy(script[0], "open Mail\nfill Subject = Hello\nclick Later\ndone");
  assert(go("t1") == DONE); HAS("open Mail|key cmd+a|type Hello|press Later|"); assert(asks == 1 && *mem); assert(go("t1") == DONE && asks == 0); HAS("press Later");
  // replay that no longer fits: forgotten, brain takes over
  W.n = 1; strcpy(script[0], "done"); assert(go("t1") == DONE && asks == 1 && !*mem);
  // patterns: learned once with a blank, used with other words, guard still on
  reset(); *mem = 0; put("field", "Note", FIELD); strcpy(script[0], "open Notes\nfill Note = buy milk\ndone write a note saying {buy milk}"); assert(go("Write a note saying buy milk") == DONE && asks == 1);
  assert(go("write a note saying call mum at 5") == DONE && asks == 0); HAS("type call mum at 5|"); assert(go("write a note saying buy milk") == DONE && !asks); HAS("type buy milk|"); strcpy(script[0], "done"); assert(go("write a note") == DONE && asks == 1);
  { char a[4000] = "", p2[500], ky[1000]; learn(a, sizeof a, "send Bo hi", "send {Bo} {hi}", "fill To = Bo\nfill Body = hi\n"); assert(recall(a, "send Ann Lee good day", p2, 500, ky, 1000) && !strcmp(p2, "fill To = Ann\nfill Body = Lee good day"));
    learn(a, sizeof a, "x y", "z {y}", "type y\n"); assert(recall(a, "x y", p2, 500, ky, 1000) && !recall(a, "x q", p2, 500, ky, 1000)); learn(a, sizeof a, "see cats", "see {cats}", "click cats\n"); assert(!recall(a, "see dogs", p2, 500, ky, 1000));
    for (int i = 0; i < 500; i++) { char t[40]; sprintf(t, "job %d", i); learn(a, sizeof a, t, "", "key a\n"); assert(strlen(a) < sizeof a); } assert(recall(a, "job 499", p2, 500, ky, 1000) && !recall(a, "job 1", p2, 500, ky, 1000)); }
  // guard: no means no; yes goes ahead; the real label counts, not the brain's words
  reset(); put("button", "Send", 0); strcpy(script[0], "click #1\ndone"); strcpy(script[1], "done"); assert(go("g") == DONE && confirms == 1); NOT("press"); yes = 1; assert(go("g") == DONE); HAS("press Send");
  // return after typing asks; in a search box it does not
  reset(); put("field", "Message", FIELD); put("field", "Search", FIELD | SEARCH); strcpy(script[0], "fill Message = hi\nkey return\ndone"); strcpy(script[1], "done"); go("r"); assert(confirms == 1); NOT("key return"); strcpy(script[0], "fill Search = hi\nkey return\ndone"); go("r2"); assert(!confirms); HAS("key return");
  // "and send" is a yes to one Return, not two; Cmd+Q never closes a guess
  reset(); put("field", "Message", FIELD); foc = 0; go("type hi and send"); assert(!confirms); HAS("type hi|key return|");
  reset(); put("field", "Message", FIELD); strcpy(script[0], "fill Message = a\nkey return\nkey return\ndone"); strcpy(script[1], "done"); go("tell Bo a and send"); assert(confirms == 1);
  reset(); strcpy(script[0], "key cmd+q\ndone"); strcpy(script[1], "done"); go("q"); NOT("key cmd+q");
  // passwords, bad links, option-looking app names, unknown steps
  reset(); put("field", "Password", FIELD | SECURE); strcpy(script[0], "fill Password = x"); strcpy(script[1], "url file:///etc/passwd"); strcpy(script[2], "open -a/bin/sh"); strcpy(script[3], "rm -rf /"); assert(go("p") == FAILED); NOT("type"); NOT("url"); NOT("open"); assert(said == 1);
  // memory never types blind; a password box with the cursor stays empty
  reset(); strcpy(mem, "task: t9\ntype hi\n\n"); strcpy(script[0], "done"); assert(go("t9") == DONE && asks == 1 && !*mem); NOT("type hi");
  reset(); put("field", "Password", FIELD | SECURE); foc = 0; strcpy(script[0], "type x\ndone"); strcpy(script[1], "done"); go("pw"); NOT("type");
  // stop
  reset(); stopat = 3; strcpy(script[0], "click Never\ndone"); assert(go("s") == STOPPED);
  // answers are never replayed
  reset(); *mem = 0; strcpy(script[0], "say 42\ndone"); assert(go("what is it") == DONE && !*mem);
  // junk plans must never crash or loop
  reset(); put("button", "A", 0); srand(7); const char *w[] = {"click", "fill", "=", "#", "#1", "#-9", "key", "+", "\"", "A", " = ", "wait", "menu", ">", "\xff\xfe", "type", "say", "open", "\t"};
  for (int r = 0; r < 20000; r++) { reset(); put("button", "A", 0); for (int k = 0; k < 4; k++) for (int q = rand() % 12; q; q--) { strcat(script[k], w[rand() % 19]); strcat(script[k], rand() % 3 ? " " : "\n"); } go("junk"); }
  for (int i = 0; i < MAXI; i++) { s.n = i + 1; memset(s.it[i].name, 'x', 95); memset(s.it[i].value, 'y', 71); } assert(render(&s, o, sizeof o) == sizeof o - 1);
  // two ears: the second one's words, except where the first knows better
  { char b[200]; assert(second("Close this time", "close<cap> this tab<.>", b, sizeof b) && !strcmp(b, "Close this tab")); assert(second("What's on my screen", "what<cap> is on my screen<?>", b, sizeof b) && !strcmp(b, "What is on my screen"));
    assert(!second("Volume 30", "volume<cap> thirty<.>", b, sizeof b)); assert(!second("open google.com", "open google dot com", b, sizeof b)); assert(second("Close it.", "close it<.>", b, sizeof b));
    assert(!second("hey flyhigh open Notes", "hey flit high open notes", b, sizeof b)); assert(second("hey flyhigh open nodes", "hey fly high open notes", b, sizeof b)); assert(!second("open the budget window on the left", "open", b, sizeof b));
    assert(!second("yes", "<.>", b, sizeof b)); assert(!second("yes", "", b, sizeof b)); assert(!second("flyhigh shut down", "flee high shot town", b, sizeof b)); assert(!second("a", "<cap", b, sizeof b)); char c[5]; second("abc", "abcdefghij", c, sizeof c); assert(strlen(c) == 4); }
  { char b[200]; const char *t[][2] = {{"Mm, yeah?", "Hmm, yeah?"}, {"hm okay", "hmm okay"}, {"Hmmmm...", "Hmm..."}, {"Mm-hmm, sure", "Uh-huh, sure"}, {"mhm", "uh-huh"}, {"it is 5 mm wide", "it is 5 millimetres wide"}, {"5mm", "5mm"}, {"HM and I'm him", "HM and I'm him"}, {"Shh.", "Shush."}, {"hammer home, mum", "hammer home, mum"}, {"", ""}, {"Ask Dr. Smith. Now", "Ask Dr Smith. Now"}};
    for (int i = 0; i < 12; i++) { sayable(t[i][0], b, sizeof b); if (strcmp(b, t[i][1])) { printf("%s -> %s\n", t[i][0], b); assert(0); } } char c[20]; sayable("mm mm mm mm mm mm mm mm", c, sizeof c); assert(strlen(c) < 20); }
  // pauses and pace
  { const char *a = "Dr. Smith is here. Next"; assert(clause(a, 1) == 18 && breath(a, 18) == 400); a = "Meet me at 4 p.m. on Friday. Ok"; assert(clause(a, 1) == 28); a = "It ends at 4 p.m. Then we go."; assert(clause(a, 1) == 17); assert(breath("Really?", 7) == 450 && breath("well, ", 6) == 170 && breath("word", 4) == 0 && breath("", 0) == 0);
    #define NEAR(x, y) assert((x) - (y) < .001 && (y) - (x) < .001)
    NEAR(pace("Talk faster", 1.2), 1.3); NEAR(pace("can you please speak a bit slower?", 1.2), 1.1); NEAR(pace("talk much faster", 1.6), 1.7); NEAR(pace("talk normally", 1.5), 1.2); NEAR(pace("speak faster please", 1.2), 1.3);
    assert(!pace("talk to Sam", 1.2) && !pace("make the video faster", 1.2) && !pace("talk faster to Sam", 1.2) && !pace("", 1.2)); }
  puts("all core checks passed");
}
