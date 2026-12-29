// What mac.c (hands, brain) and app.m (window, voice, apps) give each other.
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// app.m
int app(void);
int screen_room(double x, double y, int next, double *box);       // the free part of the screen that holds this point, or of the one after it
int sound(const char *what); int media_key(int key);
long clip_text(char *, size_t);                           // -1: marked as secret
void point_at(double x, double y, double w, double h, const char *note);      // a ring and a note on the screen, for some seconds
int clip_file(const char *path); int file_trash(const char *path);
int icon_write(const char *path);                          // draws the app icon into a file
void app_list(void);                                      // fills app_names for the brain
int app_known(const char *name);                          // is there an app with this name on this Mac
int app_find(const char *name, char *path, size_t);       // pid if it is running, and where it lives
int app_pid(const char *bundle);
int app_pids(int *pid, char (*name)[64], int max);         // apps with windows of their own
int app_quit(int pid);                                    // asks, never forces
int ask_person(const char *question);
void ui_note(const char *);                               // starts with \\1 done, \\2 failed
int ui_talking(void);                                     // voice mode is open
double say_wait(const char *);
void voice_doctor(void);
void app_used(const char *name);                          // it was opened: names used most are heard first
// voice.c
enum { DECK_SOUND, DECK_OVER, DECK_LOST }; enum { CLIP_WAKE, CLIP_THINK, CLIP_LOOK, CLIP_LONG, CLIP_FOUND, CLIP_DONE, CLIP_THANKS, CLIP_KINDS };
int clip_make(float speed); const char *deck_clip(int kind, float speed, float volume, void (*tell)(int));
int voice_kid(void), deck_there(void), deck_open(void (*tell)(int)), deck_say(const char *, float speed, float volume), deck_busy(void), deck_pause(void);
void deck_resume(void), deck_clear(void), deck_still(void), deck_close(void);
int unpack(const char *from, const char *to);
int words_kid(void), words_there(void); void words_open(void), words_close(void), words_ask(const float *, int n, const char *names, void (^got)(const char *));      // the second ear
// mac.c
extern volatile int halt; extern int app_mode, by_person; extern char spoken[1200];
int work(const char *task);
int trusted(void);
void brain_early(const char *task);                       // asks ahead, while the person may still be finishing
void talked(const char *who, const char *what);           // keeps the last minutes of the conversation, in memory only
void conf(const char *key, char *out, size_t);
void logline(const char *, ...);
void brain_name(char *, size_t), brain_warm(void), brain_cool(void), brain_fresh(int again), door_open(void);
int brain_set(const char *); int brain_next(char *, size_t);
double now(void);
#ifdef __cplusplus
}
#endif
