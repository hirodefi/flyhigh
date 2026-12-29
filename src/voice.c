// Our own voice. "flyhigh voice" is a helper that turns text into sound with a small neural model (Piper, on this Mac).
// It is started when voice mode opens and is gone when the window closes, so its memory is only used while it can talk.
// The deck below plays the sound inside the app. Pausing it keeps the place, so a sentence can be finished later.
#include "app.h"
#include "core.h"
#include <AudioToolbox/AudioToolbox.h>
#include <dlfcn.h>
#include <dispatch/dispatch.h>
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <mach-o/dyld.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
char *path(const char *);
typedef struct { int id, n, rate; } Head;          // before each piece of sound. n = 0: this text is finished

// ---- the helper. The layout of the engine's settings (sherpa-onnx 1.13.8); only the Piper part is used, the rest stays zero
typedef struct { struct { const char *model, *lexicon, *tokens, *data; float noise, noisew, length; const char *dict; } vits; int threads, debug; const char *provider; void *others[43]; const char *fsts; int sentences; const char *fars; float silence; } Setup;
typedef struct { const float *p; int n, rate; } Sound;
static volatile sig_atomic_t skip; static void onskip(int s) { skip = 1; }
static int put(const void *p, size_t n) { for (const char *c = p; n;) { ssize_t w = write(1, c, n); if (w <= 0) return 0; c += w; n -= w; } return 1; }
static void *engine; static const Sound *(*make)(const void *, const char *, int, float); static void (*done)(const Sound *);
static void *library(void) {      // the engine, next to the voice or, without a voice, next to the ear
  static const char *const at[] = {"voice", "ear"}; for (int i = 0; i < 2; i++) { char a[700], b[40]; snprintf(b, sizeof b, "%s/libonnxruntime.dylib", at[i]); snprintf(a, sizeof a, "%s", path(b)); if (access(a, R_OK) || !dlopen(a, RTLD_NOW)) continue; snprintf(b, sizeof b, "%s/libsherpa-onnx-c-api.dylib", at[i]); void *h = dlopen(path(b), RTLD_NOW); if (h) return h; }
  return 0;
}
static int load(void) {
  char f[3][700];
  snprintf(f[0], 700, "%s", path("voice/voice.onnx")); snprintf(f[1], 700, "%s", path("voice/tokens.txt")); snprintf(f[2], 700, "%s", path("voice/espeak-ng-data"));
  void *h = library(); if (!h) return 2;
  const void *(*create)(const Setup *) = dlsym(h, "SherpaOnnxCreateOfflineTts"); make = dlsym(h, "SherpaOnnxOfflineTtsGenerate"); done = dlsym(h, "SherpaOnnxDestroyOfflineTtsGeneratedAudio");
  if (!create || !make || !done) return 2;
  Setup s = {.vits = {.model = f[0], .lexicon = "", .tokens = f[1], .data = f[2], .noise = .667, .noisew = .8, .length = 1, .dict = ""}, .threads = 2, .provider = "cpu", .fsts = "", .sentences = 1, .fars = "", .silence = .2};
  void *t = (void *)create(&s); if (!t) return 3; engine = t;
  const Sound *w = make(t, "Ready.", 0, 1); if (!w) return 3; done(w);        // the first run is the slow one, so it is not heard
  return 0;
}
int voice_kid(void) {
  int bad = load(); if (bad) return bad; void *t = engine; signal(SIGUSR1, onskip); signal(SIGPIPE, SIG_DFL); char pc[16]; conf("voice pause", pc, sizeof pc); double pause = *pc ? atof(pc) : 1; if (!(pause >= 0 && pause <= 5)) pause = 1;
  char l[2000]; while (fgets(l, sizeof l, stdin)) {
    skip = 0; char *e, say[2400]; int id = strtol(l, &e, 10); float speed = strtof(e, &e); int first = 1, rest = 0; e[strcspn(e, "\n")] = 0; sayable(e, say, sizeof say); e = say;
    for (int k; !skip && (k = clause(e, first)); e += k, first = 0) {
      char c[2000]; memcpy(c, e, k); c[k] = 0; const Sound *a = make(t, c, 0, speed); if (!a) continue;
      int b = 0, z = a->n, edge = a->rate / 50; while (b < z && fabsf(a->p[b]) < .008f) b++; while (z > b && fabsf(a->p[z - 1]) < .008f) z--; b = b > edge ? b - edge : 0; z = z + edge < a->n ? z + edge : a->n;      // its own silence goes, ours comes: the same after every full stop
      int q = rest * (a->rate / 1000.) / speed; rest = breath(e, k) * pause; Head hd = {id, q + z - b, a->rate}; static const float none[4096]; int ok = z <= b || put(&hd, sizeof hd); for (int m; ok && z > b && q; q -= m) { m = q < 4096 ? q : 4096; ok = put(none, m * sizeof(float)); }
      ok = ok && (z <= b || put(a->p + b, (z - b) * sizeof(float))); done(a); if (!ok) return 0;
    }
    Head end = {id, 0, 0}; if (!put(&end, sizeof end)) return 0;
  }
  _exit(0);
}

// ---- the second ear: "flyhigh words" hears a whole sentence again with a small model (Peel Listen 1) and writes it down.
// In: how many samples, how long the names are, the names, the sound. Out: how long the text is, the text.
typedef struct { int rate, dim; const char *enc, *dec, *join; void *a[9]; const char *tokens; int threads, debug; const char *provider, *type, *unit, *bpe; void *b[47]; const char *method; int paths; const char *file; float score; void *c[6]; } Ear;
_Static_assert(sizeof(Ear) == 608 && offsetof(Ear, tokens) == 104 && offsetof(Ear, method) == 528 && offsetof(Ear, score) == 552, "the layout of sherpa-onnx 1.13.8");
static int all(int fd, void *p, size_t n);
int words_kid(void) {
  void *h = library(); if (!h) return 2; char f[6][720]; static const char *const n[] = {"encoder.onnx", "decoder.onnx", "joiner.onnx", "tokens.txt", "bpe.vocab", "low-memory.cfg"}; for (int i = 0; i < 6; i++) { char b[40]; snprintf(b, sizeof b, "ear/%s", n[i]); snprintf(f[i], 720, "%s%s", i == 5 ? "cpu:" : "", path(b)); }
  void *(*create)(const Ear *) = dlsym(h, "SherpaOnnxCreateOfflineRecognizer"), *(*stream)(void *, const char *) = dlsym(h, "SherpaOnnxCreateOfflineStreamWithHotwords"); void (*feed)(void *, int, const float *, int) = dlsym(h, "SherpaOnnxAcceptWaveformOffline"), (*decode)(void *, void *) = dlsym(h, "SherpaOnnxDecodeOfflineStream"), (*drop)(void *) = dlsym(h, "SherpaOnnxDestroyOfflineStream"), (*dropped)(void *) = dlsym(h, "SherpaOnnxDestroyOfflineRecognizerResult"); char **(*result)(void *) = dlsym(h, "SherpaOnnxGetOfflineStreamResult");
  if (!create || !stream || !feed || !decode || !drop || !dropped || !result) return 2;
  Ear e = {.rate = 16000, .dim = 80, .enc = f[0], .dec = f[1], .join = f[2], .tokens = f[3], .threads = 2, .provider = f[5], .type = "transducer", .unit = "bpe", .bpe = f[4], .method = "modified_beam_search", .paths = 4, .score = 1.5};
  void *r = create(&e); if (!r) return 3; signal(SIGPIPE, SIG_DFL);
  for (int k[2]; all(0, k, sizeof k) && k[0] > 0 && k[0] <= 16000 * 30 && k[1] >= 0 && k[1] < 8000;) {
    char hot[8000]; float *p = malloc(k[0] * sizeof *p); if (!p || !all(0, hot, k[1]) || !all(0, p, k[0] * sizeof *p)) break; hot[k[1]] = 0;
    void *s = stream(r, hot); if (!s) break; feed(s, 16000, p, k[0]); decode(r, s); char **t = result(s); int l = t && *t ? (int)strlen(*t) : 0; int ok = put(&l, sizeof l) && put(l ? *t : "", l); if (t) dropped(t); drop(s); free(p); if (!ok) break;
  }
  _exit(0);
}

// A voice travels packed, one byte for each weight (tools/pack.py). Here it becomes the normal model again, so it runs at full speed
int unpack(const char *from, const char *to) {
  FILE *f = fopen(from, "r"); if (!f) return 1; int h[3]; int (*s)[2] = 0; char *b = 0; int ok = 0, at = 0; if (fread(h, 4, 3, f) != 3 || memcmp(h, "FLYV", 4) || h[1] <= 0 || h[1] > 1 << 28 || h[2] < 0 || h[2] > 10000) goto end;
  s = malloc(h[2] * sizeof *s + 1); b = malloc(h[1]); if (!s || !b || fread(s, sizeof *s, h[2], f) != (size_t)h[2]) goto end;
  for (int i = 0; i <= h[2]; i++) {
    int p = i < h[2] ? s[i][0] : h[1], l = i < h[2] ? s[i][1] : 0; if (p < at || l < 0 || l % 4 || l > h[1] - p || fread(b + at, 1, p - at, f) != (size_t)(p - at)) goto end; at = p + l;
    for (int k = 0; k < l / 4; k += 64) { float q, w[64]; signed char c[64]; int n = l / 4 - k < 64 ? l / 4 - k : 64; if (fread(&q, 4, 1, f) != 1 || fread(c, 1, n, f) != (size_t)n) goto end; for (int j = 0; j < n; j++) w[j] = c[j] * q; memcpy(b + p + k * 4, w, n * 4); }
  }
  FILE *o = fopen(to, "w"); if (o) { ok = fwrite(b, 1, h[1], o) == (size_t)h[1]; ok &= !fclose(o); }
end: fclose(f); free(s); free(b); return !ok;
}

// ---- small talk: short lines made once in the same voice and kept as sound (about 40 KB a second), so they play at once,
// also before the helper has loaded. A changed line or pace gets a new file.
static const char *const LINES[CLIP_KINDS][24] = {
  {"Yeah?", "Hey, I'm here.", "Yes, I'm here.", "Everything okay?", "What do you want me to do?", "I'm listening.", "Hey! What's up?", "Hmm, yeah?", "Ready when you are.", "Hi, go ahead.", "Yes? Tell me.", "Ahh, I'm awake.", "Right here.", "What can I do for you?", 0},
  {"Hmm, let me think.", "Okay, one sec.", "Oh, let me see.", "Hmm, give me a moment.", "Right, let me see.", "Okay, on it.", "Let me work that out.", "Sure, just a second.", "Alright, let me look.", "Got it, one moment.", 0},
  {"Hmm, checking.", "Looking that up, please wait a sec.", "Let me find that for you.", "Okay, let me check.", "One sec, I'm looking.", "Let me have a look.", "Searching now.", "Good question, let me check.", 0},
  {"Hmm, this is interesting.", "Hmm, taking longer, huh.", "Please bear with me.", "This is taking a bit more time.", "Still on it.", "Almost there.", "Still looking, hang on.", "Hmm, this one takes a little longer.", "Just a bit more.", "Okay, okay, nearly there.", "Hmm, let me see.", "Still here, still working on it.", "Oh, this is a tricky one.", "Not long now.", "Hmm, one more moment.", "Hang in there.", 0},
  {"Ahh, found it.", "Yes, got it.", "Okay, here it is.", "Got what you're looking for.", "Ah, here we go.", "Alright, so.", "Okay, so.", "There it is.", "Found it.", "Oh, here's what I found.", "Right, here you go.", "Yes! Here it is.", 0},
  {"Done.", "All done.", "There you go.", "Okay, that's done.", "Done, all yours.", "All set.", "That's sorted.", "Done and done.", "Okay, finished.", "And, done.", 0},
  {"Anytime.", "You're welcome.", "Of course.", "Happy to help.", "No problem at all.", "Sure thing.", "My pleasure.", 0}};
static char *clipfile(const char *t, float speed, char *o, size_t n) { uint32_t h = 2166136261u; for (const char *p = t; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u; snprintf(o, n, "%s", path("voice/said")); size_t k = strlen(o); snprintf(o + k, n - k, "/%08x-%d", h, (int)(speed * 100 + .5)); return o; }
int clip_make(float speed) {       // "flyhigh lines": makes what is missing
  char f[700], g[720]; int made = 0; mkdir(path("voice/said"), 0700);
  for (int k = 0; k < CLIP_KINDS; k++) for (int i = 0; LINES[k][i]; i++) {
    if (!access(clipfile(LINES[k][i], speed, f, sizeof f), R_OK)) continue; if (!engine && load()) { puts("The voice files are not there. Run: bash voice.sh"); return 1; }
    const Sound *a = make(engine, LINES[k][i], 0, speed); if (!a || a->n <= 0) continue; int16_t *v = malloc(a->n * 2); for (int x = 0; x < a->n; x++) { float y = a->p[x]; v[x] = (y > 1 ? 1 : y < -1 ? -1 : y) * 32767; }
    snprintf(g, sizeof g, "%s.new", f); FILE *o = fopen(g, "w"); if (o) { int32_t r = a->rate; int ok = fwrite(&r, 4, 1, o) == 1 && fwrite(v, 2, a->n, o) == (size_t)a->n; ok &= !fclose(o); if (ok && !rename(g, f)) { made++; printf("%.1f s  %s\n", (double)a->n / a->rate, LINES[k][i]); } } free(v); done(a);
  }
  char end[16]; snprintf(end, sizeof end, "-%d", (int)(speed * 100 + .5)); DIR *d = opendir(path("voice/said")); for (struct dirent *x; d && (x = readdir(d));) { size_t l = strlen(x->d_name), m = strlen(end); if (*x->d_name != '.' && (l < m || strcmp(x->d_name + l - m, end))) { snprintf(g, sizeof g, "voice/said/%s", x->d_name); unlink(path(g)); } } if (d) closedir(d);      // those of another pace
  printf("%d lines made\n", made); fflush(stdout); _exit(0);
}

// ---- the deck. Everything but the reader and the sound callback runs on the main thread
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER; static AudioQueueRef out; static pid_t kid; static int to = -1, id, live, broken, paused, turning; static float loudness = .8; static atomic_int waiting, finished; static void (*tell)(int);
static void played(void *u, AudioQueueRef q, AudioQueueBufferRef b) { AudioQueueFreeBuffer(q, b); if (atomic_fetch_sub(&waiting, 1) == 1) tell(DECK_OVER); }
static void play(const Head *h, const float *p) {      // under the lock
  if (h->id < live) return;
  if (!out) { AudioStreamBasicDescription f = {h->rate, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 4, 1, 4, 1, 32, 0}; if (AudioQueueNewOutput(&f, played, 0, 0, 0, 0, &out)) { out = 0; return; } }
  AudioQueueBufferRef b; UInt32 n = h->n * sizeof(float); if (AudioQueueAllocateBuffer(out, n, &b)) return; memcpy(b->mAudioData, p, n); b->mAudioDataByteSize = n;
  AudioQueueSetParameter(out, kAudioQueueParam_Volume, loudness); int fresh = !atomic_fetch_add(&waiting, 1); if (AudioQueueEnqueueBuffer(out, b, 0, 0)) { atomic_fetch_sub(&waiting, 1); return; }
  if (paused) return; if (!turning) turning = !AudioQueueStart(out, 0); if (fresh) tell(DECK_SOUND);
}
static int all(int fd, void *p, size_t n) { for (char *c = p; n;) { ssize_t r = read(fd, c, n); if (r <= 0) return 0; c += r; n -= r; } return 1; }
typedef struct { int fd; pid_t pid; } Line;
static void *reader(void *a) {
  Line l = *(Line *)a; free(a); Head h; int any = 0;
  while (all(l.fd, &h, sizeof h) && h.n >= 0 && h.n < 1 << 23) {
    any = 1; if (!h.n) { atomic_store(&finished, h.id); if (!atomic_load(&waiting)) tell(DECK_OVER); continue; }
    float *p = malloc(h.n * sizeof *p); int ok = p && all(l.fd, p, h.n * sizeof *p); if (ok) { pthread_mutex_lock(&lk); play(&h, p); pthread_mutex_unlock(&lk); } free(p); if (!ok) break;
  }
  close(l.fd); int st = 0; waitpid(l.pid, &st, 0); pthread_mutex_lock(&lk); int mine = kid == l.pid, lost = mine && atomic_load(&finished) < id && id >= live; if (mine) { kid = 0; close(to); to = -1; live = id + 1; if (!any || lost) broken++; } pthread_mutex_unlock(&lk);
  if (lost) { logline("voice: the helper ended (%d)", st); tell(DECK_LOST); } return 0;
}
int deck_there(void) { return broken < 2 && !access(path("voice/voice.onnx"), R_OK) && !access(path("voice/libsherpa-onnx-c-api.dylib"), R_OK); }
static pid_t helper(const char *what, int *up, int *down) {      // this program again, with a pipe each way
  char me[1024]; uint32_t n = sizeof me; if (_NSGetExecutablePath(me, &n)) return 0;
  int in[2], back[2]; if (pipe(in)) return 0; if (pipe(back)) { close(in[0]); close(in[1]); return 0; } fcntl(in[1], F_SETFD, FD_CLOEXEC); fcntl(back[0], F_SETFD, FD_CLOEXEC);
  posix_spawn_file_actions_t f; posix_spawnattr_t at; posix_spawn_file_actions_init(&f); posix_spawnattr_init(&at); posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT); posix_spawn_file_actions_adddup2(&f, in[0], 0); posix_spawn_file_actions_adddup2(&f, back[1], 1); posix_spawn_file_actions_addopen(&f, 2, "/dev/null", O_WRONLY, 0);
  pid_t p = 0; int e = posix_spawn(&p, me, &f, &at, (char *[]){"flyhigh", (char *)what, 0}, environ); posix_spawn_file_actions_destroy(&f); posix_spawnattr_destroy(&at); close(in[0]); close(back[1]);
  if (e) { close(in[1]); close(back[0]); return 0; } *up = in[1]; *down = back[0]; return p;
}
int deck_open(void (*t)(int)) {
  tell = t; if (kid) return 1; if (!deck_there()) return 0; int up, down; pid_t p = helper("voice", &up, &down); if (!p) return 0;
  pthread_mutex_lock(&lk); kid = p; to = up; pthread_mutex_unlock(&lk); Line *l = malloc(sizeof *l); *l = (Line){down, p}; pthread_t th; pthread_create(&th, 0, reader, l); pthread_detach(th); return 1;
}
int deck_say(const char *s, float speed, float volume) {
  char l[2000]; int n = snprintf(l, sizeof l, "%d %.2f ", id + 1, speed); for (; *s && n < (int)sizeof l - 4; s++) if (*s != '\n' && *s != '\r') l[n++] = *s; else { if (isalnum((unsigned char)l[n - 1])) l[n++] = '.'; l[n++] = ' '; } l[n++] = '\n';      // a new line is a stop too
  pthread_mutex_lock(&lk); loudness = volume; id++; int ok = to >= 0 && write(to, l, n) == n; if (!ok) id--; pthread_mutex_unlock(&lk); return ok;
}
int deck_busy(void) { return atomic_load(&waiting) > 0 || (id >= live && atomic_load(&finished) < id); }
int deck_pause(void) { pthread_mutex_lock(&lk); int was = !paused; paused = 1; if (out && turning) AudioQueuePause(out); turning = 0; pthread_mutex_unlock(&lk); return was; }
void deck_resume(void) { pthread_mutex_lock(&lk); paused = 0; if (out && atomic_load(&waiting)) turning = !AudioQueueStart(out, 0); pthread_mutex_unlock(&lk); }
void deck_clear(void) { pthread_mutex_lock(&lk); if (kid && atomic_load(&finished) < id) kill(kid, SIGUSR1); live = id + 1; paused = turning = 0; if (out) AudioQueueStop(out, true); pthread_mutex_unlock(&lk); }
void deck_still(void) { pthread_mutex_lock(&lk); if (out && !atomic_load(&waiting)) { AudioQueuePause(out); turning = 0; } pthread_mutex_unlock(&lk); }      // nothing left to say: the speaker rests
void deck_close(void) { deck_clear(); pthread_mutex_lock(&lk); if (to >= 0) close(to); to = -1; kid = 0; AudioQueueRef q = out; out = 0; pthread_mutex_unlock(&lk); if (q) AudioQueueDispose(q, true); }
// Plays one of the short lines, not one of the last few again. Gives its words, or 0 when there is nothing to play
const char *deck_clip(int kind, float speed, float volume, void (*t)(int)) {
  static int lately[CLIP_KINDS][4]; static int at[CLIP_KINDS]; int n = 0, i = 0; while (LINES[kind][n]) n++;
  for (int again = 1, tries = 0; again && tries < 50; tries++) { i = arc4random_uniform(n); again = 0; for (int k = 0; k < 4; k++) again |= lately[kind][k] == i + 1; } lately[kind][at[kind]++ % 4] = i + 1;
  char f[700]; FILE *o = fopen(clipfile(LINES[kind][i], speed, f, sizeof f), "r"); if (!o) return 0; static int16_t v[22050 * 6]; int32_t r = 0; size_t m = fread(&r, 4, 1, o) == 1 ? fread(v, 2, sizeof v / 2, o) : 0; fclose(o); if (!m || r < 8000 || r > 48000) return 0;
  float *p = malloc(m * sizeof *p); if (!p) return 0; for (size_t x = 0; x < m; x++) p[x] = v[x] / 32768.f; tell = t; pthread_mutex_lock(&lk); loudness = volume; Head h = {live, (int)m, r}; play(&h, p); pthread_mutex_unlock(&lk); free(p); return LINES[kind][i];
}

// ---- asking the second ear. One thing at a time, on a line of its own, so nothing ever waits for it
static atomic_int earpid; static int eup = -1, edown = -1, ebad; static dispatch_queue_t line(void) { static dispatch_queue_t q; static dispatch_once_t o; dispatch_once(&o, ^{ q = dispatch_queue_create("words", DISPATCH_QUEUE_SERIAL); }); return q; }
static void earend(void) { pid_t p = atomic_exchange(&earpid, 0); if (!p) return; kill(p, SIGKILL); close(eup); close(edown); eup = edown = -1; waitpid(p, 0, 0); }
int words_there(void) { return !access(path("ear/encoder.onnx"), R_OK) && (!access(path("ear/libsherpa-onnx-c-api.dylib"), R_OK) || !access(path("voice/libsherpa-onnx-c-api.dylib"), R_OK)); }
void words_open(void) { dispatch_async(line(), ^{ if (!atomic_load(&earpid) && ebad < 2 && words_there()) atomic_store(&earpid, helper("words", &eup, &edown)); }); }
void words_close(void) { dispatch_async(line(), ^{ earend(); }); }
// The sound is copied. What comes back is given on that line; nothing comes back when it failed
void words_ask(const float *p, int n, const char *names, void (^got)(const char *)) {
  int k[2] = {n, (int)strlen(names)}; size_t z = sizeof k + k[1] + n * sizeof *p; char *b = malloc(z); if (!b) return; memcpy(b, k, sizeof k); memcpy(b + sizeof k, names, k[1]); memcpy(b + sizeof k + k[1], p, n * sizeof *p);
  dispatch_async(line(), ^{
    if (atomic_load(&earpid)) { size_t d = 0; while (d < z) { ssize_t w = write(eup, b + d, z - d); if (w <= 0) break; d += w; }
      int l = -1; char t[4000]; struct pollfd w = {edown, POLLIN, 0}; if (d == z && poll(&w, 1, 10000) == 1 && all(edown, &l, sizeof l) && l >= 0 && l < (int)sizeof t && all(edown, t, l)) { t[l] = 0; got(t); } else { ebad++; logline("ear: the second one did not answer"); earend(); } }
    free(b); });
}
