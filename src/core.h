// flyhigh core: plan, match, guard, remember. It touches nothing by itself; every effect comes in through Hands.
#pragma once
#include <stddef.h>
#define MAXI 400
enum { SECURE = 1, SEARCH = 2, FIELD = 4, OFF = 8 };
typedef struct { char role[14], name[96], value[72]; int flags; void *ref; } Item;
typedef struct { char app[64], title[140]; int n; Item it[MAXI]; } Screen;
typedef struct Hands {
  void *me;
  int (*look)(void *, Screen *);            // read the front window as text. 1 = ok
  int (*front)(void *, char *app, size_t);  // only the name of the front app, cheap
  void (*drop)(void *, Screen *);           // let go of a screen's refs
  int (*press)(void *, Item *);
  int (*focus)(void *, Item *);
  int (*focused)(void *, Item *);           // what would receive typing now
  int (*type)(void *, const char *);
  int (*key)(void *, const char *);         // "cmd+shift+t"
  int (*scroll)(void *, int);               // lines, down is positive
  int (*open)(void *, const char *app);
  int (*url)(void *, const char *);
  int (*browser)(void *);                   // the person's default browser
  int (*quit)(void *, const char *app);     // close an app by name, or "front"
  int (*menu)(void *, const char *path);    // "File > New Window"
  int (*confirm)(void *, const char *);     // ask the person. 1 = yes
  void (*note)(void *, const char *);       // progress line
  void (*say)(void *, const char *);        // answer for the person
  int (*stopped)(void *);                   // person pressed Esc or took the mouse
  void (*nap)(void *, int ms);
  // Ask the brain. Calls line() for each finished line as it arrives; line() returns 0 to hang up. 1 = ok
  int (*ask)(void *, const char *prompt, int (*line)(void *, char *), void *);
  size_t (*load)(void *, char *, size_t);   // everything learned, as text
  void (*store)(void *, const char *);
  int (*opened)(void *);                    // the app opened last is in front, whatever it calls itself
  size_t (*windows)(void *, char *, size_t); // every open window, one "App: title" a line
  void (*remember)(void *, const char *);    // keep a fact about the person
  int (*window)(void *, const char *);       // bring the one that fits to the front
  // Everything else a hand can do: verb, its words, and the controls it is about. out gets what was read, or why not. 1 = ok
  int (*act)(void *, const char *verb, const char *arg, Item *, Item *, char *out, size_t);
  void *(*hold)(void *, void *ref); void (*letgo)(void *, void *ref);     // keep one control while looking for another
} Hands;
enum { DONE = 0, STOPPED = 1, FAILED = 2 };
int run(const Hands *, const char *task);
size_t ask_text(const Hands *, const char *task, const char *log, const Screen *, char *out, size_t);
size_t recollect(const char *all, const char *task, char *out, size_t); int secret(const char *text);
int identity_ok(void); int whoami(const char *said); int nickname(const char *said, char *out, size_t); extern char nick[40];
int needs_brain(const Hands *, const char *task);
// Pieces, open for tests
int match(const Screen *, const char *name, int *many);
int risky(const char *label);
int sending(const char *label); extern int send_free;
int instant(const char *task, char *plan, size_t);
size_t render(const Screen *, char *, size_t);
int sse_delta(const char *line, char *out, size_t);
int cli_delta(const char *line, char *out, size_t);
size_t jesc(const char *, char *, size_t);
int recall(const char *all, const char *task, char *plan, size_t, char *key, size_t);
void learn(char *all, size_t, const char *task, const char *marked, const char *plan);
extern const char RULES[];
int windowscore(const char *app, const char *title, const char *want);
extern int (*known_window)(const char *);   // how well an open window fits, 0 to 100
extern int (*known_app)(const char *); extern const char *app_names, *recent, *self_now, *memory, *standing;
int soundslike(const char *said, const char *name);
int barge(const char *saying, const char *heard);
void sayable(const char *s, char *out, size_t n);      // "mm" and "hm" as a sound, not as letters
#define PACE 1.2      // how fast she talks unless told otherwise; 1 is the pace of the recordings
int breath(const char *s, int n);      // ms of quiet after these words
double pace(const char *t, double was);      // "talk faster"
int second(const char *first, const char *t, char *out, size_t n);      // the second ear: takes its words when they are the better ones
int hearfix(char *text, size_t, const char *const *names);
int wake(const char *said);
int wake_end(const char *said);
int spoken_kind(const char *said, char *task, size_t);
enum { SAID_TASK, SAID_END, SAID_GO, SAID_STOP, SAID_YES, SAID_NO, SAID_CHAT, SAID_OFF };
int stops(const char *said, int speaking);
int lookup(const char *task);               // is it a question to look up, rather than something to do
enum { FACT_TIME = 1, FACT_DAY, FACT_BOTH, FACT_TOMORROW, FACT_YESTERDAY, FACT_BATTERY, FACT_WINDOWS, FACT_APPS };
int fact(const char *said); int sum(const char *said, char *out, size_t);
int found(const char *answer);              // an answer, and not "I could not" or a question back
int shutoff(const char *said);              // "flyhigh shut down": flyhigh itself, never the Mac
int appscore(const char *app, const char *want);
int clause(const char *text, int first);                  // how much of it to say in one go
double habit(const char *all, const char *name, long now);
void habit_add(char *all, size_t, const char *name, long now);
