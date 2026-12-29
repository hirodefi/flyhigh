// flyhigh for macOS: the hands, the brain connection and the command line. The window and the voice are in app.m.
#include "core.h"
#include "app.h"
#include "mac.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <libproc.h>
#include <mach-o/dyld.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define UTF8 0x08000100
#define MIN2(a, b) ((a) < (b) ? (a) : (b))
extern char **environ;
static CFStringRef S(const char *s) {      // each name is made once and kept
  static struct { const char *k; CFStringRef v; } c[64]; static int n;
  for (int i = 0; i < n; i++) if (!strcmp(c[i].k, s)) return c[i].v;
  CFStringRef v = CFStringCreateWithCString(0, s, UTF8); if (n < 64) { c[n].k = s; c[n++].v = v; } return v;
}
double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
int app_mode, by_person; volatile int halt; static CGPoint mouse0;

// ---- reading the window
enum { A_ROLE, A_SUB, A_TITLE, A_DESC, A_VALUE, A_HELP, A_PLACE, A_ENABLED, A_POS, A_SIZE, A_KIDS, A_VISROWS, A_N };
static const char *AN[] = {"AXRole", "AXSubrole", "AXTitle", "AXDescription", "AXValue", "AXHelp", "AXPlaceholderValue", "AXEnabled", "AXPosition", "AXSize", "AXChildren", "AXVisibleRows"};
static CFArrayRef attrs(void) { static CFArrayRef a; if (!a) { const void *v[A_N]; for (int i = 0; i < A_N; i++) v[i] = S(AN[i]); a = CFArrayCreate(0, v, A_N, kCFTypeArrayCallBacks); } return a; }
static void text(CFTypeRef v, char *o, size_t n) {
  *o = 0; if (!v) return;
  if (CFGetTypeID(v) == CFStringGetTypeID()) {
    CFIndex need = CFStringGetLength(v) * 4 + 1; if (need > 1 << 20) return;
    char *b = malloc(need); if (b && CFStringGetCString(v, b, need, UTF8)) {
      size_t k = 0; int sp = 1;
      for (char *p = b; *p && k + 1 < n; p++) { int w = (unsigned char)*p <= ' '; if (w && sp) continue; o[k++] = w ? ' ' : *p; sp = w; }
      if (k + 1 >= n) while (k && ((unsigned char)o[k - 1] & 0xC0) == 0x80) k--;       // never cut a letter in half
      if (k && (unsigned char)o[k - 1] >= 0xC0) k--;
      while (k && o[k - 1] == ' ') k--; o[k] = 0;
    }
    free(b);
  } else if (CFGetTypeID(v) == CFNumberGetTypeID()) { double d; if (CFNumberGetValue(v, 13, &d)) snprintf(o, n, "%g", d); }
  else if (CFGetTypeID(v) == CFBooleanGetTypeID()) snprintf(o, n, "%s", CFBooleanGetValue(v) ? "on" : "not on");
}
static const char *kind(const char *r) {
  static const char *m[][2] = {{"AXButton", "button"}, {"AXLink", "link"}, {"AXTextField", "field"}, {"AXTextArea", "field"}, {"AXComboBox", "field"}, {"AXCheckBox", "checkbox"}, {"AXRadioButton", "option"}, {"AXPopUpButton", "popup"}, {"AXMenuButton", "popup"},
    {"AXMenuItem", "menuitem"}, {"AXStaticText", "text"}, {"AXHeading", "text"}, {"AXSlider", "slider"}, {"AXDisclosureTriangle", "expander"}, {"AXImage", "image"}, {"AXCell", "cell"}, {"AXRow", "row"}, {"AXSwitch", "checkbox"}, {"AXIncrementor", "stepper"}, {0, 0}};
  for (int i = 0; m[i][0]; i++) if (!strcmp(r, m[i][0])) return m[i][1];
  return 0;
}
typedef struct { Screen *s; CGRect win; int seen; double end; } Walk;
static int get(CFArrayRef v, int i, CFTypeID t, CFTypeRef *o) { *o = CFArrayGetValueAtIndex(v, i); return *o && CFGetTypeID(*o) == t; }
static void label(CFTypeRef e, char *o, size_t n, int depth) {      // a button or row with no name of its own takes the first words inside it
  CFArrayRef v = 0; CFTypeRef k; if (depth > 3 || AXUIElementCopyMultipleAttributeValues(e, attrs(), 0, &v) || !v) return;
  int from[] = {A_TITLE, A_DESC, A_VALUE}; for (int i = 0; i < 3 && !*o; i++) if (get(v, from[i], CFStringGetTypeID(), &k)) text(k, o, n);
  if (!*o && get(v, A_KIDS, CFArrayGetTypeID(), &k)) for (CFIndex i = 0; i < CFArrayGetCount(k) && i < 6 && !*o; i++) label(CFArrayGetValueAtIndex(k, i), o, n, depth + 1);
  CFRelease(v);
}
static int describe(CFTypeRef e, CFArrayRef v, Item *it, CGRect *r) {
  char role[48] = "", sub[48] = ""; CFTypeRef t; memset(it, 0, sizeof *it); memset(r, 0, sizeof *r);
  if (get(v, A_ROLE, CFStringGetTypeID(), &t)) text(t, role, sizeof role); if (get(v, A_SUB, CFStringGetTypeID(), &t)) text(t, sub, sizeof sub);
  if (get(v, A_POS, AXValueGetTypeID(), &t)) AXValueGetValue(t, 1, &r->o); if (get(v, A_SIZE, AXValueGetTypeID(), &t)) AXValueGetValue(t, 2, &r->s);
  const char *k = kind(role); if (!k) return 0;
  snprintf(it->role, sizeof it->role, "%s", k); int field = !strcmp(k, "field");
  if (field) it->flags |= FIELD; if (!strcmp(sub, "AXSecureTextField")) it->flags |= SECURE; if (!strcmp(sub, "AXSearchField")) it->flags |= SEARCH;
  if (get(v, A_ENABLED, CFBooleanGetTypeID(), &t) && !CFBooleanGetValue(t)) it->flags |= OFF;
  int from[] = {A_TITLE, A_DESC, A_PLACE, A_HELP}; for (int i = 0; i < 4 && !*it->name; i++) if (get(v, from[i], CFStringGetTypeID(), &t)) text(t, it->name, sizeof it->name);
  if (!(it->flags & SECURE)) { t = CFArrayGetValueAtIndex(v, A_VALUE); text(t, it->value, sizeof it->value); }
  if (!strcmp(k, "text") || (!*it->name && !field)) { if (*it->value) { text(CFArrayGetValueAtIndex(v, A_VALUE), it->name, sizeof it->name); *it->value = 0; } }
  if (!*it->name && strcmp(k, "text") && strcmp(k, "image") && !field) label(e, it->name, sizeof it->name, 1);
  if (field && (strcasestr(it->name, "address and search") || strcasestr(it->name, "search or enter") || !strncasecmp(it->name, "search", 6))) it->flags |= SEARCH;
  if (!*it->name && field) snprintf(it->name, sizeof it->name, "unnamed field");
  return *it->name != 0;
}
static void walk(Walk *w, CFTypeRef e, int depth) {
  if (depth > 60 || w->s->n >= MAXI || ++w->seen > 4000 || now() > w->end) return;
  CFArrayRef v = 0; if (AXUIElementCopyMultipleAttributeValues(e, attrs(), 0, &v) || !v) return;
  Item it; CGRect r; int ok = describe(e, v, &it, &r), sized = r.s.w > 0 && r.s.h > 0;
  int in = r.o.x < w->win.o.x + w->win.s.w && r.o.y < w->win.o.y + w->win.s.h && r.o.x + r.s.w > w->win.o.x && r.o.y + r.s.h > w->win.o.y;
  if (sized && ((!in && w->win.s.w > 0) || r.s.h <= 1 || r.s.w <= 1)) { CFRelease(v); return; }          // scrolled out of view (Chromium squashes that to 1 point): skip it and everything inside
  int leaf = 0;
  if (ok && sized && strcmp(it.role, "image")) {
    Item *last = w->s->n ? w->s->it + w->s->n - 1 : 0;
    if (!last || strcmp(last->name, it.name) || strcmp(it.role, "text")) { it.ref = (void *)CFRetain(e); w->s->it[w->s->n++] = it; }
    leaf = !strcmp(it.role, "button") || !strcmp(it.role, "link") || !strcmp(it.role, "text") || !strcmp(it.role, "checkbox") || !strcmp(it.role, "option") || !strcmp(it.role, "popup");
  }
  CFTypeRef k; if (!leaf && ((get(v, A_VISROWS, CFArrayGetTypeID(), &k) && CFArrayGetCount(k)) || get(v, A_KIDS, CFArrayGetTypeID(), &k))) for (CFIndex i = 0, n = CFArrayGetCount(k); i < n; i++) walk(w, CFArrayGetValueAtIndex(k, i), depth + 1);
  CFRelease(v);
}
static CFTypeRef attr(CFTypeRef e, const char *n) { CFTypeRef v = 0; return e && !AXUIElementCopyAttributeValue(e, S(n), &v) ? v : 0; }
static int frontpid(void) {
  static AXUIElementRef sys; if (!sys) { sys = AXUIElementCreateSystemWide(); AXUIElementSetMessagingTimeout(sys, 1); }
  int pid = 0; CFTypeRef a = attr(sys, "AXFocusedApplication"); if (a) { AXUIElementGetPid(a, &pid); CFRelease(a); }
  if (pid && pid != getpid()) return pid;
  pid = 0; CFArrayRef l = CGWindowListCopyWindowInfo(1 | 16, 0);           // front to back, normal windows only
  for (CFIndex i = 0; l && i < CFArrayGetCount(l); i++) { CFDictionaryRef d = CFArrayGetValueAtIndex(l, i); int lay = 1, p = 0; CFTypeRef x = CFDictionaryGetValue(d, kCGWindowLayer), y = CFDictionaryGetValue(d, kCGWindowOwnerPID); if (x) CFNumberGetValue(x, 9, &lay); if (y) CFNumberGetValue(y, 9, &p); if (!lay && p != getpid()) { pid = p; break; } }
  if (l) CFRelease(l); return pid;
}
static AXUIElementRef frontapp(void) {
  static AXUIElementRef a; static int have; int p = frontpid(); if (!p) return 0;
  if (p != have) { if (a) CFRelease(a); a = AXUIElementCreateApplication(p); have = p; AXUIElementSetMessagingTimeout(a, 1); AXUIElementSetAttributeValue(a, S("AXManualAccessibility"), kCFBooleanTrue); char t[64]; CFTypeRef n = attr(a, "AXTitle"); text(n, t, sizeof t); if (n) CFRelease(n);
    static const char *web[] = {"Chrome", "Edge", "Brave", "Arc", "Vivaldi", "Opera", "Chromium", 0}; for (int i = 0; web[i]; i++) if (strstr(t, web[i])) AXUIElementSetAttributeValue(a, S("AXEnhancedUserInterface"), kCFBooleanTrue); }   // these only describe their pages when asked
  return a;
}
static int h_front(void *m, char *o, size_t n) { *o = 0; CFTypeRef t = attr(frontapp(), "AXTitle"); text(t, o, n); if (t) CFRelease(t); return *o != 0; }
static void h_drop(void *m, Screen *s) { for (int i = 0; i < s->n; i++) if (s->it[i].ref) CFRelease(s->it[i].ref); s->n = 0; }
static CGPoint menuat; static double menut;      // where a menu was opened, and when
static int h_look(void *m, Screen *s) {
  h_drop(m, s); *s->app = *s->title = 0; AXUIElementRef a = frontapp(); if (!a) return 0;
  CFTypeRef t = attr(a, "AXTitle"), w = attr(a, "AXFocusedWindow"); text(t, s->app, sizeof s->app); if (t) CFRelease(t); if (!w) w = attr(a, "AXMainWindow"); if (!w) return 1;
  Walk k = {s, {{0, 0}, {0, 0}}, 0, now() + 900}; if ((t = attr(w, "AXTitle"))) { text(t, s->title, sizeof s->title); CFRelease(t); }
  if ((t = attr(w, "AXPosition"))) { AXValueGetValue(t, 1, &k.win.o); CFRelease(t); } if ((t = attr(w, "AXSize"))) { AXValueGetValue(t, 2, &k.win.s); CFRelease(t); }
  walk(&k, w, 0); CFRelease(w);
  // An open menu (right click, popup) is not inside the window: climb from what has the focus to the menu itself, and look among the app's own parts
  CFTypeRef f = 0, top = 0; char r[48]; if (now() - menut < 20000 && AXUIElementCopyElementAtPosition(a, menuat.x, menuat.y, &f)) f = 0; if (!f) f = attr(a, "AXFocusedUIElement"); k.win.s.w = 0; k.end = now() + 300;
  for (int i = 0; f && i < 8; i++) { CFTypeRef x = attr(f, "AXRole"); text(x, r, sizeof r); if (x) CFRelease(x); if (!strcmp(r, "AXMenu")) { if (top) CFRelease(top); top = CFRetain(f); } else if (strcmp(r, "AXMenuItem")) break; x = attr(f, "AXParent"); CFRelease(f); f = x; } if (f) CFRelease(f);
  if (!top && (t = attr(a, "AXChildren"))) { for (CFIndex i = 0; i < CFArrayGetCount(t) && !top; i++) { CFTypeRef e = CFArrayGetValueAtIndex(t, i), x = attr(e, "AXRole"); text(x, r, sizeof r); if (x) CFRelease(x); if (!strcmp(r, "AXMenu")) top = CFRetain(e); } CFRelease(t); }
  if (top) { walk(&k, top, 0); CFRelease(top); }
  return 1;
}

// ---- moving
static void h_nap(void *m, int ms) { usleep(ms * 1000); }
static void h_say(void *m, const char *s);
static CGPoint mouse(void) { CGEventRef e = CGEventCreate(0); CGPoint p = CGEventGetLocation(e); CFRelease(e); return p; }
static int nomouse;                         // a check of the brain alone moves nothing, so the mouse does not stop it
static int h_stopped(void *m) {
  if (nomouse) return halt;
  if (halt) return 1; if (CGEventSourceKeyState(1, 53)) return halt = 1;                // the real Esc key
  CGPoint p = mouse(); if (fabs(p.x - mouse0.x) + fabs(p.y - mouse0.y) > 60) return halt = 1; return 0;     // the person took the mouse
}
static void post(CGEventRef e) { if (e) { CGEventPost(0, e); CFRelease(e); } }
static int middle(Item *t, CGPoint *c);
static int h_press(void *m, Item *t) {
  if (!strcmp(t->role, "popup")) { if (middle(t, &menuat)) menut = now(); } else if (strcmp(t->role, "menuitem")) menut = 0;
  if (strcmp(t->role, "field") && strcmp(t->role, "row") && strcmp(t->role, "cell") && strcmp(t->role, "text")) { AXError e = AXUIElementPerformAction(t->ref, S("AXPress")); if (!e || e == -25204) return 1; }     // -25204: it opened something and is busy, which is a yes
  CFTypeRef v; CGRect r = {{0, 0}, {0, 0}}; if ((v = attr(t->ref, "AXPosition"))) { AXValueGetValue(v, 1, &r.o); CFRelease(v); } if ((v = attr(t->ref, "AXSize"))) { AXValueGetValue(v, 2, &r.s); CFRelease(v); }
  if (r.s.w <= 0 || h_stopped(0)) return 0;
  CGPoint c = {r.o.x + r.s.w / 2, r.o.y + r.s.h / 2}; mouse0 = c;
  post(CGEventCreateMouseEvent(0, 5, c, 0)); usleep(8000); post(CGEventCreateMouseEvent(0, 1, c, 0)); usleep(8000); post(CGEventCreateMouseEvent(0, 2, c, 0)); usleep(15000); mouse0 = mouse(); return 1;
}
static int h_focused(void *m, Item *o) { CFTypeRef f = attr(frontapp(), "AXFocusedUIElement"); if (!f) return 0; CFArrayRef v = 0; CGRect r; memset(o, 0, sizeof *o); int ok = !AXUIElementCopyMultipleAttributeValues(f, attrs(), 0, &v) && v; if (ok) { describe(f, v, o, &r); CFRelease(v); } CFRelease(f); return ok; }
static int h_focus(void *m, Item *t) { if (AXUIElementSetAttributeValue(t->ref, S("AXFocused"), kCFBooleanTrue)) { if (!h_press(m, t)) return 0; } Item f; for (int i = 0; i < 20; i++) { if (h_focused(m, &f) && f.flags & FIELD) return 1; usleep(15000); } return h_press(m, t) && (usleep(60000), 1); }
static int h_type(void *m, const char *s) {
  uint16_t u[20]; int n = 0; const unsigned char *p = (void *)s;
  while (*p || n) {
    unsigned c = 0; int full = !*p;
    if (*p) { int l = *p < 0x80 ? 1 : *p < 0xE0 ? 2 : *p < 0xF0 ? 3 : 4; c = l == 1 ? *p : *p & (0xFF >> (l + 1)); p++; while (--l > 0 && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 63); if (c > 0xFFFF) { u[n++] = 0xD800 + ((c - 0x10000) >> 10); u[n++] = 0xDC00 + ((c - 0x10000) & 1023); } else if (c >= 32) u[n++] = c; full = n >= 18 || !*p; }
    if (full && n) { if (h_stopped(m)) return 0; for (int d = 1; d >= 0; d--) { CGEventRef e = CGEventCreateKeyboardEvent(0, 0, d); if (!e) return 0; CGEventSetFlags(e, 0); CGEventKeyboardSetUnicodeString(e, n, u); post(e); } usleep(4000); n = 0; }
  }
  return 1;
}
static int h_key(void *m, const char *k) {
  static const struct { const char *n; int c; } K[] = {{"a", 0}, {"s", 1}, {"d", 2}, {"f", 3}, {"h", 4}, {"g", 5}, {"z", 6}, {"x", 7}, {"c", 8}, {"v", 9}, {"b", 11}, {"q", 12}, {"w", 13}, {"e", 14}, {"r", 15}, {"y", 16}, {"t", 17}, {"1", 18}, {"2", 19}, {"3", 20}, {"4", 21}, {"6", 22}, {"5", 23}, {"=", 24}, {"9", 25}, {"7", 26}, {"-", 27}, {"8", 28}, {"0", 29}, {"]", 30}, {"o", 31}, {"u", 32}, {"[", 33}, {"i", 34}, {"p", 35}, {"return", 36}, {"enter", 36}, {"l", 37}, {"j", 38}, {"'", 39}, {"k", 40}, {";", 41}, {"\\", 42}, {",", 43}, {"/", 44}, {"n", 45}, {"m", 46}, {".", 47}, {"tab", 48}, {"space", 49}, {"`", 50}, {"delete", 51}, {"backspace", 51}, {"esc", 53}, {"escape", 53}, {"left", 123}, {"right", 124}, {"down", 125}, {"up", 126}, {"home", 115}, {"end", 119}, {"pageup", 116}, {"pagedown", 121}, {"forwarddelete", 117}, {"f1", 122}, {"f2", 120}, {"f3", 99}, {"f4", 118}, {"f5", 96}, {"f6", 97}, {"f7", 98}, {"f8", 100}, {"f9", 101}, {"f10", 109}, {"f11", 103}, {"f12", 111}, {0, 0}};
  char b[64]; snprintf(b, sizeof b, "%s", k); uint64_t f = 0; int code = -1; char *sv = 0;
  for (char *t = strtok_r(b, "+ ", &sv); t; t = strtok_r(0, "+ ", &sv)) {
    if (!strcasecmp(t, "cmd") || !strcasecmp(t, "command")) f |= 1 << 20; else if (!strcasecmp(t, "shift")) f |= 1 << 17; else if (!strcasecmp(t, "ctrl") || !strcasecmp(t, "control")) f |= 1 << 18; else if (!strcasecmp(t, "alt") || !strcasecmp(t, "option") || !strcasecmp(t, "opt")) f |= 1 << 19;
    else { code = -1; for (int i = 0; K[i].n; i++) if (!strcasecmp(t, K[i].n)) code = K[i].c; if (code < 0) return 0; }
  }
  if (code < 0) return 0; if (code >= 115) f |= 1 << 23;
  for (int d = 1; d >= 0; d--) { CGEventRef e = CGEventCreateKeyboardEvent(0, code, d); if (!e) return 0; CGEventSetFlags(e, f); post(e); usleep(6000); } return 1;
}
// Where the front window is
static int frame(CGRect *r, AXUIElementRef *win) {
  AXUIElementRef a = frontapp(); CFTypeRef w = attr(a, "AXFocusedWindow"), v; if (!w) w = attr(a, "AXMainWindow"); memset(r, 0, sizeof *r); if (!w) return 0;
  if ((v = attr(w, "AXPosition"))) { AXValueGetValue(v, 1, &r->o); CFRelease(v); } if ((v = attr(w, "AXSize"))) { AXValueGetValue(v, 2, &r->s); CFRelease(v); }
  if (win) *win = w; else CFRelease(w); return r->s.w > 0;
}
static int h_scroll(void *m, int n) { CGEventRef e = CGEventCreateScrollWheelEvent(0, 1, 1, -n); CGRect r; CGPoint p = mouse(); if (e && frame(&r, 0) && (p.x < r.o.x || p.y < r.o.y || p.x > r.o.x + r.s.w || p.y > r.o.y + r.s.h)) CGEventSetLocation(e, (CGPoint){r.o.x + r.s.w / 2, r.o.y + r.s.h / 2}); post(e); return 1; }     // the front window scrolls, wherever the mouse is
static int spawn(char *const a[]) { pid_t p; int st; if (posix_spawn(&p, a[0], 0, 0, a, environ)) return 0; while (waitpid(p, &st, 0) < 0) if (errno != EINTR) return 0; return WIFEXITED(st) && !WEXITSTATUS(st); }
// Already running with a window: bring it forward at once. Otherwise let macOS open it.
// ---- every open window. Titles only, from the same Accessibility permission, no pictures. With want, brings the best fit to the front
unsigned char CFEqual(CFTypeRef, CFTypeRef);
static int windows(const char *want, int raise, char *o, size_t n, size_t *len) {
  int pid[60]; char name[60][64]; int m = app_pids(pid, name, 60), fp = frontpid(), top = 0, tpid = 0; CFTypeRef best = 0; size_t k = 0;
  for (int turn = 0; turn < 2; turn++) for (int i = 0; i < m; i++) {       // the front app first
    if ((pid[i] == fp) == turn) continue; AXUIElementRef e = AXUIElementCreateApplication(pid[i]); AXUIElementSetMessagingTimeout(e, .3); CFTypeRef w = attr(e, "AXWindows"), f = pid[i] == fp ? attr(e, "AXFocusedWindow") : 0;
    if (w && CFGetTypeID(w) == CFArrayGetTypeID()) for (CFIndex c = 0; c < CFArrayGetCount(w) && c < 40; c++) {
      CFTypeRef x = CFArrayGetValueAtIndex(w, c), v = attr(x, "AXTitle"), mi = attr(x, "AXMinimized"); char t[160]; text(v, t, sizeof t); int small = mi && CFGetTypeID(mi) == CFBooleanGetTypeID() && CFBooleanGetValue(mi), front = f && CFEqual(f, x); if (v) CFRelease(v); if (mi) CFRelease(mi);
      if (!*t && strcmp(name[i], "Finder")) snprintf(t, sizeof t, "(no title)"); if (!*t) continue;      // Finder's desktop is not a window
      if (o && k + 260 < n) k += snprintf(o + k, n - k, "%s: %s%s%s\n", name[i], t, front ? " (front)" : "", small ? " (minimised)" : "");
      if (want) { int sc = windowscore(name[i], t, want); if (sc && !front) sc++; if (sc > top) { top = sc; if (best) CFRelease(best); best = CFRetain(x); tpid = pid[i]; } }
    }
    if (f) CFRelease(f); if (w) CFRelease(w); CFRelease(e);
  }
  if (raise && best) {
    AXUIElementRef e = AXUIElementCreateApplication(tpid); AXUIElementSetMessagingTimeout(e, .5); AXUIElementSetAttributeValue(best, S("AXMinimized"), kCFBooleanFalse); AXUIElementPerformAction(best, S("AXRaise")); AXUIElementSetAttributeValue(best, S("AXMain"), kCFBooleanTrue); AXUIElementSetAttributeValue(e, S("AXFrontmost"), kCFBooleanTrue);
    int ok = 0; for (int i = 0; i < 40 && !ok; i++) { if (frontpid() == tpid) { CFTypeRef f = attr(e, "AXFocusedWindow"); ok = f && CFEqual(f, best); if (f) CFRelease(f); } if (!ok) usleep(40000); } CFRelease(e); if (!ok) top = 0;
  }
  if (best) CFRelease(best); if (len) *len = k; return top;
}
static size_t h_windows(void *m, char *o, size_t n) { size_t k = 0; *o = 0; windows(0, 0, o, n, &k); return k; }
static int h_window(void *m, const char *t) { char b[200]; snprintf(b, sizeof b, "%s", t); char *e = strstr(b, " (front)"); if (!e) e = strstr(b, " (minimised)"); if (e) *e = 0; return windows(b, 1, 0, 0, 0) > 0; }
static int windowfits(const char *t) { return windows(t, 0, 0, 0, 0); }

static char openedapp[1024];
static int h_opened(void *m) { char p[4096]; size_t n = strlen(openedapp); return n && proc_pidpath(frontpid(), p, sizeof p) > 0 && !strncmp(p, openedapp, n) && p[n] == '/'; }      // VS Code calls itself "Code"
static int h_open(void *m, const char *a) {
  char full[1024] = ""; int pid = app_find(a, full, sizeof full); snprintf(openedapp, sizeof openedapp, "%s", full); if (*full) app_used(full);
  if (pid) { AXUIElementRef e = AXUIElementCreateApplication(pid); AXUIElementSetMessagingTimeout(e, .5); CFTypeRef w = attr(e, "AXWindows"); int has = w && CFGetTypeID(w) == CFArrayGetTypeID() && CFArrayGetCount(w) > 0; if (w) CFRelease(w); if (has) has = !AXUIElementSetAttributeValue(e, S("AXFrontmost"), kCFBooleanTrue); CFRelease(e); if (has) return 1; }
  return *full ? spawn((char *[]){"/usr/bin/open", full, 0}) : spawn((char *[]){"/usr/bin/open", "-a", (char *)a, 0});
}
static int h_url(void *m, const char *u) { return spawn((char *[]){"/usr/bin/open", (char *)u, 0}); }
// The app the person set as default for web links (Brave here, not Safari). Found once from Launch Services.
static CFStringRef defbrowser(void) { static CFStringRef b; static int done; if (!done) { done = 1; b = LSCopyDefaultHandlerForURLScheme(S("https")); if (!b) b = LSCopyDefaultHandlerForURLScheme(S("http")); } return b; }
static int h_browser(void *m) { CFStringRef b = defbrowser(); if (!b) return h_open(m, "Safari"); char id[200]; if (!CFStringGetCString(b, id, sizeof id, UTF8)) return 0; return spawn((char *[]){"/usr/bin/open", "-b", id, 0}); }
// Ask an app to quit: by name, "front" or "browser". Never forced: it may be holding unsaved work.
static int h_quit(void *m, const char *name) {
  int pid = 0; char id[200] = "";
  if (!strcasecmp(name, "front")) pid = frontpid(); else if (!strcasecmp(name, "browser")) { CFStringRef b = defbrowser(); if (b) CFStringGetCString(b, id, sizeof id, UTF8); pid = app_pid(id); } else pid = app_find(name, 0, 0);
  if (!pid) return 0; if (!app_quit(pid)) return 0;
  for (int t = 0; t < 60; t++) { if (kill(pid, 0) && errno == ESRCH) return 1; if (h_stopped(m)) return 0; usleep(50000); }
  h_say(m, "It is still open. It may be asking about unsaved work."); return 1;
}
static int h_menu(void *m, const char *path) {
  char b[300]; snprintf(b, sizeof b, "%s", path); CFTypeRef at = attr(frontapp(), "AXMenuBar"); int ok = 0; char *sv = 0;
  for (char *w = strtok_r(b, ">", &sv); w && at;) {
    char *next = strtok_r(0, ">", &sv); while (*w == ' ') w++; for (size_t l = strlen(w); l && w[l - 1] == ' ';) w[--l] = 0;
    CFTypeRef hit = 0, ks = attr(at, "AXChildren");
    for (int lvl = 0; ks && lvl < 2 && !hit; lvl++) for (CFIndex i = 0; i < CFArrayGetCount(ks) && !hit; i++) { CFTypeRef e = CFArrayGetValueAtIndex(ks, i), t = attr(e, "AXTitle"); char s[128]; text(t, s, sizeof s); if (t) CFRelease(t); if (lvl ? !strncasecmp(s, w, strlen(w)) : !strcasecmp(s, w)) hit = CFRetain(e); }
    if (ks) CFRelease(ks); CFRelease(at); at = hit; if (!hit) break;
    if (!next) { CFTypeRef on = attr(hit, "AXEnabled"); ok = !(on && CFGetTypeID(on) == CFBooleanGetTypeID() && !CFBooleanGetValue(on)); if (on) CFRelease(on); if (ok) { AXError e = AXUIElementPerformAction(hit, S("AXPress")); ok = !e || e == -25204; } break; }
    CFTypeRef sub = attr(hit, "AXChildren"); CFRelease(at); at = sub && CFArrayGetCount(sub) ? CFRetain(CFArrayGetValueAtIndex(sub, 0)) : 0; if (sub) CFRelease(sub); w = next;      // step into the menu without opening it on screen
  }
  if (at) CFRelease(at); return ok;
}

// ---- everything else a hand does
static void home(char *p, size_t n);
static int middle(Item *t, CGPoint *c) { CFTypeRef v; CGRect r = {{0, 0}, {0, 0}}; if ((v = attr(t->ref, "AXPosition"))) { AXValueGetValue(v, 1, &r.o); CFRelease(v); } if ((v = attr(t->ref, "AXSize"))) { AXValueGetValue(v, 2, &r.s); CFRelease(v); } *c = (CGPoint){r.o.x + r.s.w / 2, r.o.y + r.s.h / 2}; return r.s.w > 0; }
static void mev(int type, CGPoint p, int button, int count) { CGEventRef e = CGEventCreateMouseEvent(0, type, p, button); if (e && count) CGEventSetIntegerValueField(e, 1, count); mouse0 = p; post(e); usleep(9000); }
static void *h_hold(void *m, void *r) { return r ? (void *)CFRetain(r) : 0; } static void h_letgo(void *m, void *r) { if (r) CFRelease(r); }
// What a program prints, at most n bytes and five seconds
static int prints(char *const a[], char *o, size_t n) {
  int p[2]; if (pipe(p)) return 0; posix_spawn_file_actions_t f; posix_spawn_file_actions_init(&f); posix_spawn_file_actions_adddup2(&f, p[1], 1); posix_spawn_file_actions_addclose(&f, p[0]); pid_t id; int bad = posix_spawn(&id, a[0], &f, 0, a, environ); posix_spawn_file_actions_destroy(&f); close(p[1]); if (bad) { close(p[0]); return 0; }
  size_t k = 0; double end = now() + 5000; while (k + 1 < n) { struct pollfd q = {p[0], POLLIN, 0}; int left = end - now(); if (left <= 0 || poll(&q, 1, left) <= 0) break; ssize_t r = read(p[0], o + k, n - 1 - k); if (r <= 0) break; k += r; } o[k] = 0; close(p[0]); kill(id, SIGTERM); while (waitpid(id, 0, 0) < 0 && errno == EINTR) {} return 1;
}
// Files: only the person's own, never hidden ones, their Library or this program's settings. The folder is resolved, so a link cannot lead elsewhere.
static int inside(const char *r) { const char *h = getenv("HOME"); char home_[1024]; if (strstr(r, "/.")) return 0; if (!strncmp(r, "/Volumes/", 9)) return 1; if (!h || !realpath(h, home_)) return 0; size_t l = strlen(home_); if (strncmp(r, home_, l) || (r[l] && r[l] != '/')) return 0; return strncasecmp(r + l, "/Library", 8) || (r[l + 8] && r[l + 8] != '/'); }
static int place(const char *in, char *o, int there) {      // o is 1024 long
  char b[1100], dir[1024]; snprintf(b, sizeof b, "%s", in); size_t l = strlen(b); if (l > 1 && *b == '"' && b[l - 1] == '"') { b[l - 1] = 0; memmove(b, b + 1, l - 1); } home(b, sizeof b); l = strlen(b); while (l > 1 && b[l - 1] == '/') b[--l] = 0; if (*b != '/' || strstr(b, "/../") || (l > 2 && !strcmp(b + l - 3, "/.."))) return 0;
  if (there) return realpath(b, o) && inside(o);
  char *s = strrchr(b, '/'); if (!s[1] || strlen(s) > 250) return 0; *s = 0; if (!realpath(*b ? b : "/", dir) || snprintf(o, 1024, "%s/%s", dir, s + 1) >= 1024) return 0; return inside(o);
}
static size_t tidy(const char *p, char *o, size_t n) { const char *h = getenv("HOME"); size_t l = h ? strlen(h) : 0; return snprintf(o, n, "%s%s\n", l && !strncmp(p, h, l) ? "~" : "", l && !strncmp(p, h, l) ? p + l : p); }
typedef struct { char name[256]; time_t at; int dir; } Ent;
static int newer(const void *a, const void *b) { time_t x = ((const Ent *)a)->at, y = ((const Ent *)b)->at; return x < y ? 1 : x > y ? -1 : 0; }
static int listing(const char *p, char *o, size_t n) {
  DIR *d = opendir(p); if (!d) { snprintf(o, n, "that folder could not be opened, macOS may be asking the person first"); return 0; } int k = 0, cap = 2000; Ent *e = calloc(cap, sizeof *e); struct dirent *x;
  while (e && k < cap && (x = readdir(d))) { if (*x->d_name == '.') continue; char f[1300]; struct stat s; snprintf(f, sizeof f, "%s/%s", p, x->d_name); if (lstat(f, &s)) continue; snprintf(e[k].name, 256, "%s", x->d_name); e[k].at = s.st_mtime; e[k++].dir = S_ISDIR(s.st_mode); } closedir(d);
  if (e) qsort(e, k, sizeof *e, newer); size_t z = tidy(p, o, n); for (int i = 0; e && i < k && i < 40 && z + 300 < n; i++) { char w[20]; struct tm t; localtime_r(&e[i].at, &t); strftime(w, sizeof w, "%d %b %H:%M", &t); z += snprintf(o + z, n - z, "%s%s  (%s)\n", e[i].name, e[i].dir ? "/" : "", w); } if (k > 40) snprintf(o + z, n - z, "and %d more\n", k - 40); free(e); return 1;
}
static int files(const char *v, const char *a, char *o, size_t n) {
  char p[1024], q[1024]; struct stat s;
  if (!strcmp(v, "runs")) return !place(a, p, 1) || (!stat(p, &s) && S_ISREG(s.st_mode) && s.st_mode & 0111);
  if (!strcmp(v, "find file")) { const char *h = getenv("HOME"); if (!*a || !h) return 0; char *b = calloc(1, 200000), *sv = 0; int k = 0; size_t z = 0; if (!b) return 0; prints((char *[]){"/usr/bin/mdfind", "-onlyin", (char *)h, "-name", (char *)a, 0}, b, 200000); for (char *l = strtok_r(b, "\n", &sv); l && k < 15 && z + 1100 < n; l = strtok_r(0, "\n", &sv)) if (inside(l) && !strstr(l, "/node_modules/")) { z += tidy(l, o + z, n - z); k++; } free(b); if (!k) snprintf(o, n, "no file with that name\n"); return 1; }
  static const char *const no = "only files in the person's own folders, and not hidden ones";
  if (!strcmp(v, "move file") || !strcmp(v, "copy file")) {
    char x[1100]; const char *to = 0; for (const char *c = a; (c = strstr(c, " to ")); c++) if (c[4] == '~' || c[4] == '/' || c[4] == '"') to = c; if (!to || (size_t)(to - a) >= sizeof x) { snprintf(o, n, "write it as: %s path to path", v); return 0; } memcpy(x, a, to - a); x[to - a] = 0;
    if (!place(x, p, 1) || !place(to + 4, q, 0)) { snprintf(o, n, "%s", no); return 0; }
    if (!stat(q, &s) && S_ISDIR(s.st_mode)) { char in[1300]; snprintf(in, sizeof in, "%s%s", q, strrchr(p, '/')); if (!place(in, q, 0)) { snprintf(o, n, "%s", no); return 0; } }
    if (!lstat(q, &s)) { snprintf(o, n, "something with that name is already there"); return 0; }
    if (*v == 'c') return spawn((char *[]){"/bin/cp", "-Rnp", p, q, 0}); if (!renamex_np(p, q, 4)) return 1; snprintf(o, n, errno == EXDEV ? "that is another disk, copy it instead" : "it could not be moved: %s", strerror(errno)); return 0;
  }
  if (!strcmp(v, "new folder")) { if (!place(a, p, 0)) { snprintf(o, n, "%s", no); return 0; } if (!mkdir(p, 0755)) return 1; snprintf(o, n, "%s", strerror(errno)); return 0; }
  if (!place(a, p, 1)) { snprintf(o, n, "it is not there, or it is not one of the person's own files"); return 0; }
  if (!strcmp(v, "files")) return listing(p, o, n);
  if (!strcmp(v, "open file")) return spawn((char *[]){"/usr/bin/open", p, 0}); if (!strcmp(v, "show file")) return spawn((char *[]){"/usr/bin/open", "-R", p, 0});
  if (!strcmp(v, "clip file")) return clip_file(p);
  if (!strcmp(v, "trash file")) { if (!strcmp(strrchr(p, '/'), "/Desktop") || !strcmp(strrchr(p, '/'), "/Documents") || !strcmp(strrchr(p, '/'), "/Downloads") || realpath("/Volumes", q) == 0 || !strcmp(p, getenv("HOME"))) { snprintf(o, n, "not that folder"); return 0; } return file_trash(p); }
  return 0;
}
// The icons at the top right: every app may have some, also those without windows
static int extras(const char *want, char *o, size_t n) {
  int pid[80], c = 0, hit = 0; size_t z = 0; CFArrayRef l = CGWindowListCopyWindowInfo(0, 0); for (CFIndex i = 0; l && i < CFArrayGetCount(l) && c < 80; i++) { CFDictionaryRef d = CFArrayGetValueAtIndex(l, i); int lay = 0, p = 0; CFTypeRef x = CFDictionaryGetValue(d, kCGWindowLayer), y = CFDictionaryGetValue(d, kCGWindowOwnerPID); if (x) CFNumberGetValue(x, 9, &lay); if (y) CFNumberGetValue(y, 9, &p); if (lay != 25 || p == getpid()) continue; int k = 0; while (k < c && pid[k] != p) k++; if (k == c) pid[c++] = p; } if (l) CFRelease(l);
  CFTypeRef best = 0; int top = 0;
  for (int i = 0; i < c; i++) { AXUIElementRef e = AXUIElementCreateApplication(pid[i]); AXUIElementSetMessagingTimeout(e, .3); CFTypeRef bar = attr(e, "AXExtrasMenuBar"), ks = attr(bar, "AXChildren"), an = attr(e, "AXTitle"); char app[64]; text(an, app, sizeof app); if (an) CFRelease(an);
    if (ks && CFGetTypeID(ks) == CFArrayGetTypeID()) for (CFIndex q = 0; q < CFArrayGetCount(ks); q++) { CFTypeRef t = CFArrayGetValueAtIndex(ks, q); char nm[96] = ""; static const char *const by[] = {"AXTitle", "AXDescription", "AXHelp"}; for (int w = 0; w < 3 && !*nm; w++) { CFTypeRef v = attr(t, by[w]); text(v, nm, sizeof nm); if (v) CFRelease(v); } if (!*nm) snprintf(nm, sizeof nm, "%s", app); if (!*nm) continue;
      if (!want) z += z + 200 < n ? snprintf(o + z, n - z, "%s%s%s%s\n", nm, strcmp(nm, app) ? " (" : "", strcmp(nm, app) ? app : "", strcmp(nm, app) ? ")" : "") : 0; else { int sc = !strcasecmp(nm, want) ? 4 : !strncasecmp(nm, want, strlen(want)) ? 3 : strcasestr(nm, want) ? 2 : strcasestr(app, want) ? 1 : 0; if (sc > top) { top = sc; if (best) CFRelease(best); best = CFRetain(t); } } }
    if (ks) CFRelease(ks); if (bar) CFRelease(bar); CFRelease(e); }
  if (!want) return 1; if (best) { AXError e = AXUIElementPerformAction(best, S("AXPress")); hit = !e || e == -25204; CFRelease(best); } if (!hit) snprintf(o, n, "no icon with that name, see menubar list"); return hit;
}
static int arrange(const char *a, char *o, size_t n) {
  CGRect r; AXUIElementRef w; double b[4]; if (!frame(&r, &w)) { snprintf(o, n, "there is no window in front"); return 0; } int ok = 0;
  if (!strncasecmp(a, "minimi", 6)) ok = !AXUIElementSetAttributeValue(w, S("AXMinimized"), kCFBooleanTrue);
  else { int next = !strcasecmp(a, "next screen"); if (!screen_room(r.o.x + r.s.w / 2, r.o.y + r.s.h / 2, next, b)) snprintf(o, n, next ? "there is only one screen" : "no screen found"); else {
    double x = b[0], y = b[1], W = b[2], H = b[3]; int good = 1; if (!strcasecmp(a, "left")) W /= 2; else if (!strcasecmp(a, "right")) x += W / 2, W /= 2; else if (!strcasecmp(a, "top")) H /= 2; else if (!strcasecmp(a, "bottom")) y += H / 2, H /= 2; else if (next || !strncasecmp(a, "cent", 4)) { double cw = r.s.w < W ? r.s.w : W, ch = r.s.h < H ? r.s.h : H; x += (W - cw) / 2; y += (H - ch) / 2; W = cw; H = ch; } else if (strcasecmp(a, "full")) good = 0;
    if (!good) snprintf(o, n, "arrange takes left, right, top, bottom, full, center, minimise or next screen"); else { CGPoint p = {x, y}; CGSize s = {W, H}; CFTypeRef vp = AXValueCreate(1, &p), vs = AXValueCreate(2, &s); AXUIElementSetAttributeValue(w, S("AXSize"), vs); ok = !AXUIElementSetAttributeValue(w, S("AXPosition"), vp); AXUIElementSetAttributeValue(w, S("AXSize"), vs); CFRelease(vp); CFRelease(vs); if (!ok) snprintf(o, n, "this window does not let itself be moved"); } } }
  CFRelease(w); return ok;
}
static int choose(const char *want, char *o, size_t n) {      // selects words in the field with the cursor
  CFTypeRef f = attr(frontapp(), "AXFocusedUIElement"), v = attr(f, "AXValue"); int ok = 0; if (v && *want && CFGetTypeID(v) == CFStringGetTypeID()) { CFIndex z = CFStringGetLength(v) * 4 + 1; char *b = z < 1 << 22 ? malloc(z) : 0, *hit = b && CFStringGetCString(v, b, z, UTF8) ? strcasestr(b, want) : 0;
    if (hit) { struct { CFIndex at, len; } r = {0, 0}; for (char *p = b; p < hit + strlen(want); p++) { int u = ((unsigned char)*p & 0xC0) == 0x80 ? 0 : (unsigned char)*p >= 0xF0 ? 2 : 1; if (p < hit) r.at += u; else r.len += u; } CFTypeRef x = AXValueCreate(4, &r); ok = !AXUIElementSetAttributeValue(f, S("AXSelectedTextRange"), x); CFRelease(x); } free(b); }
  if (v) CFRelease(v); if (f) CFRelease(f); if (!ok) snprintf(o, n, "those words are not in the field that has the cursor"); return ok;
}
static void all_text(CFTypeRef e, char *o, size_t n, size_t *k, int depth, double end) {      // everything written inside a control
  if (depth > 30 || *k + 8 > n || now() > end) return; CFTypeRef sr = attr(e, "AXSubrole"); char s[48]; text(sr, s, sizeof s); if (sr) CFRelease(sr); if (!strcmp(s, "AXSecureTextField")) return;
  CFTypeRef v = attr(e, "AXValue"); size_t was = *k; if (v && CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetLength(v)) { CFIndex z = CFStringGetLength(v) * 4 + 1; char *b = z < 1 << 22 ? malloc(z) : 0; if (b && CFStringGetCString(v, b, z, UTF8)) { size_t l = strlen(b); if (l > n - *k - 2) { l = n - *k - 2; while (l && ((unsigned char)b[l] & 0xC0) == 0x80) l--; } memcpy(o + *k, b, l); *k += l; o[(*k)++] = '\n'; o[*k] = 0; } free(b); } if (v) CFRelease(v); if (*k > was) return;
  CFTypeRef c = attr(e, "AXChildren"); if (c && CFGetTypeID(c) == CFArrayGetTypeID() && CFArrayGetCount(c)) for (CFIndex i = 0; i < CFArrayGetCount(c); i++) all_text(CFArrayGetValueAtIndex(c, i), o, n, k, depth + 1, end); else { CFTypeRef t = attr(e, "AXTitle"); char b[300]; text(t, b, sizeof b); if (t) CFRelease(t); if (*b && *k + strlen(b) + 2 < n) *k += snprintf(o + *k, n - *k, "%s\n", b); } if (c) CFRelease(c);
}
// macOS takes the picture itself, the same as Shift Command 3, so no Screen Recording permission is needed. We only find the file
static time_t newest(const char *d, char *o, size_t n) { DIR *f = opendir(d); struct dirent *x; time_t top = 0; if (!f) return -1; while ((x = readdir(f))) { char p[1300]; struct stat s; size_t l = strlen(x->d_name); if (*x->d_name == '.' || l < 5 || (strcasecmp(x->d_name + l - 4, ".png") && strcasecmp(x->d_name + l - 4, ".jpg") && strcasecmp(x->d_name + l - 5, ".heic"))) continue; snprintf(p, sizeof p, "%s/%s", d, x->d_name); if (!lstat(p, &s) && s.st_birthtime > top) { top = s.st_birthtime; snprintf(o, n, "%s", p); } } closedir(f); return top; }
static int shoot(char *o, size_t n) {
  char d[1100], p[1300] = ""; prints((char *[]){"/usr/bin/defaults", "read", "com.apple.screencapture", "location", 0}, d, sizeof d); d[strcspn(d, "\r\n")] = 0; if (*d == '~') home(d, sizeof d); if (*d != '/') snprintf(d, sizeof d, "%s/Desktop", getenv("HOME")); time_t t0 = time(0); if (newest(d, p, sizeof p) < 0) { snprintf(o, n, "I may not look in the folder where screenshots go"); return 0; }
  if (!h_key(0, "cmd+shift+3")) return 0; for (int i = 0; i < 100; i++) { usleep(100000); if (h_stopped(0)) return 0; if (newest(d, p, sizeof p) >= t0) { tidy(p, o, n); return 1; } } snprintf(o, n, "the picture did not appear"); return 0;
}
static int h_act(void *m, const char *v, const char *a, Item *t, Item *u, char *o, size_t n) {
  CGPoint c, d; *o = 0;
  if (!strcmp(v, "double click") || !strcmp(v, "right click") || !strcmp(v, "hover")) { if (!middle(t, &c) || h_stopped(m)) return 0; mev(5, c, 0, 0); if (*v == 'd') for (int i = 1; i < 3; i++) mev(1, c, 0, i), mev(2, c, 0, i); else if (*v == 'r') { mev(3, c, 1, 1); mev(4, c, 1, 1); menuat = (CGPoint){c.x + 12, c.y + 12}; menut = now(); } usleep(15000); mouse0 = mouse(); return 1; }
  if (!strcmp(v, "drag")) { if (!middle(t, &c) || !middle(u, &d) || h_stopped(m)) return 0; mev(5, c, 0, 0); mev(1, c, 0, 1); usleep(150000); int ok = 1; CGPoint p = c; for (int i = 1; i <= 25 && ok; i++) { p = (CGPoint){c.x + (d.x - c.x) * i / 25, c.y + (d.y - c.y) * i / 25}; mev(6, p, 0, 1); if (halt || CGEventSourceKeyState(1, 53)) ok = 0; } if (!ok) { halt = 1; mev(6, c, 0, 1); p = c; } usleep(250000); mev(2, p, 0, 1); usleep(15000); mouse0 = mouse(); return ok; }
  if (!strcmp(v, "point")) { if (!app_mode) { snprintf(o, n, "pointing works from the flyhigh window"); return 0; } CGPoint z = {0, 0}; CGSize s = {0, 0}; CFTypeRef q; if ((q = attr(t->ref, "AXPosition"))) { AXValueGetValue(q, 1, &z); CFRelease(q); } if ((q = attr(t->ref, "AXSize"))) { AXValueGetValue(q, 2, &s); CFRelease(q); } if (s.w <= 0) return 0; point_at(z.x, z.y, s.w, s.h, a); return 1; }
  if (!strcmp(v, "set")) { double w = atof(a), x = 0, lo = 0, hi = 0; CFTypeRef q; if (!isdigit((unsigned char)*a) && *a != '-' && *a != '.') { snprintf(o, n, "set needs a number"); return 0; } if ((q = attr(t->ref, "AXMinValue"))) { if (CFGetTypeID(q) == CFNumberGetTypeID()) CFNumberGetValue(q, 13, &lo); CFRelease(q); } if ((q = attr(t->ref, "AXMaxValue"))) { if (CFGetTypeID(q) == CFNumberGetTypeID()) CFNumberGetValue(q, 13, &hi); CFRelease(q); }
    if (strchr(a, '%') && hi > lo) w = lo + (hi - lo) * w / 100; if (hi > lo) w = w < lo ? lo : w > hi ? hi : w; CFTypeRef num = CFNumberCreate(0, 13, &w); AXUIElementSetAttributeValue(t->ref, S("AXValue"), num); CFRelease(num); double was = 1e300, step = hi > lo ? (hi - lo) / 50 : .5;
    for (int i = 0; i < 200; i++) { q = attr(t->ref, "AXValue"); int num_ = q && CFGetTypeID(q) == CFNumberGetTypeID() && CFNumberGetValue(q, 13, &x); if (q) CFRelease(q); if (!num_) return 0; if (fabs(x - w) <= step) return 1; if ((i && x == was) || h_stopped(m)) break; was = x; if (AXUIElementPerformAction(t->ref, S(x < w ? "AXIncrement" : "AXDecrement"))) break; usleep(15000); } snprintf(o, n, "it stopped at %g, its range is %g to %g", x, lo, hi); return 0; }
  if (!strcmp(v, "read")) { size_t k = 0; if (t) all_text(t->ref, o, n, &k, 0, now() + 1500); else if (!strcasecmp(a, "clipboard")) { if (clip_text(o, n) < 0) { snprintf(o, n, "it is marked as secret, so it is not read"); return 0; } } else { CFTypeRef f = attr(frontapp(), "AXFocusedUIElement"), s = attr(f, "AXSelectedText"); text(s, o, n); if (s) CFRelease(s); if (f) CFRelease(f); } return 1; }
  if (!strcmp(v, "select")) return choose(a, o, n); if (!strcmp(v, "arrange")) return arrange(a, o, n); if (!strcmp(v, "menubar")) return extras(strcasecmp(a, "list") ? a : 0, o, n);
  if (!strcmp(v, "volume")) return sound(a); if (!strcmp(v, "brightness")) return !strcasecmp(a, "up") || !strcasecmp(a, "down") ? media_key(strcasecmp(a, "up") ? 3 : 2) : 0;
  if (!strcmp(v, "media")) return media_key(!strcasecmp(a, "next") ? 17 : !strncasecmp(a, "prev", 4) ? 18 : 16);
  if (!strcmp(v, "screenshot")) return shoot(o, n);
  if (!strcmp(v, "lock")) return h_key(m, "ctrl+cmd+q"); if (!strcmp(v, "sleep")) return spawn((char *[]){"/usr/bin/pmset", "sleepnow", 0});
  return files(v, a, o, n);
}
static int h_confirm(void *m, const char *q) { int y = ask_person(q); mouse0 = mouse(); return y; }       // no answer means no

// ---- files: ~/.flyhigh/config and memory.
char *path(const char *f) { static char p[2][600]; static int i; i ^= 1; const char *h = getenv("HOME"); snprintf(p[i], 600, "%s/.flyhigh%s%s", h ? h : ".", *f ? "/" : "", f); return p[i]; }
void conf(const char *key, char *o, size_t n) { *o = 0; FILE *f = fopen(path("config"), "r"); char l[1000]; size_t k = strlen(key); if (!f) return; while (fgets(l, sizeof l, f)) { char *e = strchr(l, '='); if (*l == '#' || !e) continue; char *q = e; while (q > l && q[-1] == ' ') q--; if ((size_t)(q - l) != k || strncmp(l, key, k)) continue; e++; while (*e == ' ') e++; e[strcspn(e, "\r\n")] = 0; snprintf(o, n, "%s", e); } fclose(f); }
// A brain of the person's own naming: "NAME url", "NAME key" and "NAME model" in the config, or "NAME file", a settings file that holds them already.
// Such a file is only read; the key is never copied.
static void home(char *p, size_t n) { if (*p != '~') return; char t[600]; const char *h = getenv("HOME"); snprintf(t, sizeof t, "%s%s", h ? h : "", p + 1); snprintf(p, n, "%s", t); }
static void own(const char *who, int what, char *o, size_t n) {   // 0 url, 1 key, 2 model
  static const char *const part[] = {"url", "key", "model"}; char k[80], p[600]; snprintf(k, sizeof k, "%.40s %s", who, part[what]); conf(k, o, n); if (*o) return;
  snprintf(k, sizeof k, "%.40s file", who); conf(k, p, sizeof p); if (!*p) return; home(p, sizeof p);
  FILE *f = fopen(p, "r"); if (!f) return; char b[16384]; size_t l = fread(b, 1, sizeof b - 1, f); b[l] = 0; fclose(f);
  static const char *const names[3][3] = {{"_BASE_URL\"", "\"url\"", "\"base_url\""}, {"_AUTH_TOKEN\"", "_API_KEY\"", "\"key\""}, {"_MODEL\"", "\"model\"", "\"model_name\""}}; char *v = 0; for (int i = 0; i < 3 && !v; i++) if ((v = strstr(b, names[what][i]))) v += strlen(names[what][i]); if (!v) return;
  v = strchr(v, '"'); if (!v) return; v++; char *e = strchr(v, '"'); if (!e) return; size_t z = e - v; if (z >= n) z = n - 1; memcpy(o, v, z); o[z] = 0;
  if (what == 0 && *o && !strstr(o, "/chat/completions")) { size_t q = strlen(o); while (q && o[q - 1] == '/') o[--q] = 0; snprintf(o + q, n - q, "/v1/chat/completions"); }
}
static size_t h_load(void *m, char *o, size_t n) { FILE *f = fopen(path("learned.txt"), "r"); if (!f) return 0; size_t r = fread(o, 1, n, f); fclose(f); return r; }
static void h_store(void *m, const char *s) { char t[600]; snprintf(t, sizeof t, "%s", path("learned.new")); int d = open(t, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (d < 0) return; size_t l = strlen(s); int ok = write(d, s, l) == (ssize_t)l; ok &= !close(d); if (ok) rename(t, path("learned.txt")); }

// ---- the brain: a model on this Mac, an address, or a command
typedef struct { int (*line)(void *, char *); void *x; char raw[65536], txt[8192]; size_t rn, tn; int stop, sse, got, plain; double t0, first; } Str;
static double t_first, t_all;
static size_t words(Str *s, const char *p) { for (; *p && !s->stop; p++) { if (!s->got) { s->got = 1; s->first = now(); } if (*p == '\n') { s->txt[s->tn] = 0; s->tn = 0; if (!s->line(s->x, s->txt)) s->stop = 1; } else if (s->tn + 1 < sizeof s->txt) s->txt[s->tn++] = *p; } return !s->stop; }
static size_t feed(char *p, size_t a, size_t b, void *v) {
  Str *s = v; size_t n = a * b;
  for (size_t i = 0; i < n; i++) if (p[i] == '\n') {
    s->raw[s->rn] = 0; s->rn = 0; char o[8192];
    if (sse_delta(s->raw, o, sizeof o)) { if (!words(s, o)) return 0; }
    else if (!s->sse && *s->raw && strncmp(s->raw, "data:", 5)) { if (!words(s, s->raw)) return 0; }     // some addresses answer in one piece, not in pieces
  } else if (s->rn + 1 < sizeof s->raw) s->raw[s->rn++] = p[i];
  return h_stopped(0) ? (s->stop = 1, 0) : n;
}
static int prog(void *v, int64_t a, int64_t b, int64_t c, int64_t d) { return h_stopped(0); }
static void last(Str *s) { if (s->rn && !s->stop) { s->raw[s->rn] = 0; s->rn = 0; if (s->sse) { char o[8192]; if (sse_delta(s->raw, o, sizeof o) && !words(s, o)) return; } else if (*s->raw && strncmp(s->raw, "data:", 5)) words(s, s->raw); } if (s->tn && !s->stop) { s->txt[s->tn] = 0; s->tn = 0; if (!s->line(s->x, s->txt)) s->stop = 1; } }
static int findtool(const char *name, char *o, size_t n) {      // the newest copy of a command that really exists
  const char *h = getenv("HOME"); char g[700], best[600] = ""; time_t bt = 0; struct stat st;
  if (*name == '/' || *name == '~') { snprintf(o, n, "%s", name); home(o, n); return !access(o, X_OK); }
  const char *w[] = {"%s/.nvm/versions/node/*/bin/%s", "%s/.local/bin/%s", "%s/../../opt/homebrew/bin/%s", "%s/../../usr/local/bin/%s", 0};
  for (int i = 0; w[i]; i++) { snprintf(g, sizeof g, w[i], h ? h : "", name); glob_t gl; if (glob(g, 0, 0, &gl)) continue; for (size_t k = 0; k < gl.gl_pathc; k++) if (!stat(gl.gl_pathv[k], &st) && !access(gl.gl_pathv[k], X_OK) && st.st_mtime > bt) { bt = st.st_mtime; snprintf(best, sizeof best, "%s", gl.gl_pathv[k]); } globfree(&gl); }
  snprintf(o, n, "%s", best); return *best != 0;
}
// Which brain. No model or product is part of flyhigh. "local" is a model server on this Mac, "api" is any address that speaks the usual chat completions
// format, "command" is any program that reads the question and prints the answer. Any other name is one the person set up: NAME url or NAME command.
static int brain_cmd(const char *b, char *o, size_t n) { char k[80]; if (!strcmp(b, "command")) conf("command", o, n); else { snprintf(k, sizeof k, "%.40s command", b); conf(k, o, n); } return *o != 0; }
// "NAME style = stream": a command that stays open and takes and gives one JSON message per line. It can be started ahead, so it answers sooner
static int streams(const char *b) { char k[80], v[20], c[1000]; snprintf(k, sizeof k, "%.40s style", b); conf(k, v, sizeof v); return !strcmp(v, "stream") && brain_cmd(b, c, sizeof c); }
static int brain_ok(const char *b) { char u[1000]; if (!strcmp(b, "local") || !strcmp(b, "api") || !strcmp(b, "url") || brain_cmd(b, u, sizeof u)) return 1; own(b, 0, u, sizeof u); return !strncmp(u, "http", 4); }
void brain_name(char *o, size_t n) { conf("brain", o, n); if (!*o) snprintf(o, n, "local"); }
// The shell line for a command: the folder where its program really is comes first in the search path
static void shellline(const char *cmd, char *o, size_t n) {
  char w[200] = "", t[600] = "", b[1000]; snprintf(b, sizeof b, "%s", cmd); char *sv = 0; int skip = 0; for (char *x = strtok_r(b, " ", &sv); x; x = strtok_r(0, " ", &sv)) { if (skip) { skip = 0; continue; } if (!strcmp(x, "-u")) { skip = 1; continue; } if (!strcmp(x, "env") || !strcmp(x, "exec") || strchr(x, '=')) continue; snprintf(w, sizeof w, "%s", x); break; }
  if (findtool(w, t, sizeof t)) { char *sl = strrchr(t, '/'); if (sl) *sl = 0; } else *t = 0; snprintf(o, n, "PATH=\"%s%s$HOME/.local/bin:/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin\"; export PATH; %s", t, *t ? ":" : "", cmd);
}
int brain_next(char *o, size_t n) {         // the one after this in "brains = a, b, c"
  char l[300], now1[40]; conf("brains", l, sizeof l); brain_name(now1, sizeof now1); char *sv = 0, *first = 0; int hit = 0; for (char *b = strtok_r(l, ", ", &sv); b; b = strtok_r(0, ", ", &sv)) { if (!first) first = b; if (hit) { snprintf(o, n, "%s", b); return 1; } hit = !strcmp(b, now1); } if (!first || !strcmp(first, now1)) return 0; snprintf(o, n, "%s", first); return 1;
}
static int isconf(const char *l, const char *key) { size_t n = strlen(key); if (strncmp(l, key, n)) return 0; l += n; while (*l == ' ') l++; return *l == '='; }
static int conf_set(const char *key, const char *b) {
  char all[8192] = "", l[1000]; size_t k = 0; FILE *f = fopen(path("config"), "r"); if (f) { while (fgets(l, sizeof l, f)) if (!isconf(l, key) && k + strlen(l) < sizeof all) k += snprintf(all + k, sizeof all - k, "%s", l); fclose(f); }
  int d = open(path("config.new"), O_WRONLY | O_CREAT | O_TRUNC, 0600); if (d < 0) return 0; dprintf(d, "%s%s%s = %s\n", all, k && all[k - 1] != '\n' ? "\n" : "", key, b); close(d);
  char t[600]; snprintf(t, sizeof t, "%s", path("config.new")); rename(t, path("config")); return 1;
}
int brain_set(const char *b) {
  if (!brain_ok(b)) return 0;
  int ok = conf_set("brain", b); brain_cool(); return ok;
}
// A command can take seconds to start. So one that streams is started when the person begins to talk, and is ready when they stop.
// It lives for one task (or one open voice box) and is never kept while idle.
typedef struct { pid_t pid; int in, out, used; char *early; } Cl; static Cl cl, nx;      // the one in use, and the next one, which warms up while this one answers
 static pthread_mutex_t clm = PTHREAD_MUTEX_INITIALIZER;
static void cool(void) { if (!cl.pid) return; int st; close(cl.in); close(cl.out); killpg(cl.pid, 15); for (int i = 0; i < 50 && !waitpid(cl.pid, &st, WNOHANG); i++) { if (i == 40) killpg(cl.pid, 9); usleep(10000); } free(cl.early); memset(&cl, 0, sizeof cl); }
static int alive(Cl *c) { int st; if (!c->pid) return 0; if (!waitpid(c->pid, &st, WNOHANG)) return 1; close(c->in); close(c->out); free(c->early); memset(c, 0, sizeof *c); return 0; }
static int start(Cl *c) {
  char who[40], cmd[1000], full[1900]; brain_name(who, sizeof who); if (!streams(who) || !brain_cmd(who, cmd, sizeof cmd)) return 0; shellline(cmd, full, sizeof full);
  int a[2], b[2]; if (pipe(a)) return 0; if (pipe(b)) { close(a[0]); close(a[1]); return 0; }
  posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa); posix_spawn_file_actions_adddup2(&fa, a[0], 0); posix_spawn_file_actions_adddup2(&fa, b[1], 1); posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0); posix_spawn_file_actions_addchdir_np(&fa, path(""));
  posix_spawnattr_t at; posix_spawnattr_init(&at); posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETPGROUP); posix_spawnattr_setpgroup(&at, 0);
  int bad = posix_spawn(&c->pid, "/bin/sh", &fa, &at, (char *[]){"/bin/sh", "-c", full, 0}, environ); posix_spawn_file_actions_destroy(&fa); posix_spawnattr_destroy(&at); close(a[0]); close(b[1]);
  if (bad) { close(a[1]); close(b[0]); c->pid = 0; return 0; }
  c->in = a[1]; c->out = b[0]; fcntl(c->in, F_SETFD, FD_CLOEXEC); fcntl(c->out, F_SETFD, FD_CLOEXEC); fcntl(c->out, F_SETFL, O_NONBLOCK); return 1;
}
static int warm(void) { if (alive(&cl)) return 1; if (alive(&nx)) { cl = nx; memset(&nx, 0, sizeof nx); return 1; } return start(&cl); }
static void coolall(void) { cool(); if (alive(&nx)) { cl = nx; memset(&nx, 0, sizeof nx); cool(); } }
void brain_warm(void) { char b[40]; brain_name(b, sizeof b); if (!streams(b)) return; if (pthread_mutex_trylock(&clm)) return; warm(); pthread_mutex_unlock(&clm); }
void brain_cool(void) { pthread_mutex_lock(&clm); coolall(); pthread_mutex_unlock(&clm); }
void brain_fresh(int again) { pthread_mutex_lock(&clm); if (!again) coolall(); else if (cl.used) { cool(); warm(); } pthread_mutex_unlock(&clm); }      // the next task starts with a clean head
static void send_to(const char *prompt) { size_t n = strlen(prompt) * 6 + 200, k; char *b = malloc(n), *e = malloc(n); jesc(prompt, e, n); k = snprintf(b, n, "{\"type\":\"user\",\"message\":{\"role\":\"user\",\"content\":\"%s\"}}\n", e);
  for (size_t w = 0; w < k;) { ssize_t r = write(cl.in, b + w, k - w); if (r > 0) w += r; else if (errno != EINTR) break; } free(b); free(e); cl.used = 1; if (app_mode && !alive(&nx)) start(&nx); }
// The question went out while the person was still finishing. It fits when everything up to the windows is the same. The window may have changed
// since then, so numbers in the answer are not trusted: such a step becomes a fresh look.
static int samehead(const char *a, const char *b) { const char *x = strstr(a, "\nOpen windows:\n"), *y = strstr(b, "\nOpen windows:\n"); return x && y && x - a == y - b && !memcmp(a, b, x - a); }
static int (*realline)(void *, char *); static int nonumbers(void *x, char *l) { char *p = strchr(l, '#'); char lk[] = "look"; return realline(x, p && p[1] >= '0' && p[1] <= '9' && (strstr(l, "click") || strstr(l, "fill") || strstr(l, "wait")) ? lk : l); }
static int bystream(const char *prompt, Str *s) {
  pthread_mutex_lock(&clm); int over = 0; if (!warm()) { pthread_mutex_unlock(&clm); return 0; }
  int early = cl.early && samehead(cl.early, prompt); if (cl.early && !early) { cool(); if (!warm()) { pthread_mutex_unlock(&clm); return 0; } }
  if (early) { if (strcmp(cl.early, prompt)) { realline = s->line; s->line = nonumbers; } free(cl.early); cl.early = 0; } else send_to(prompt);
  double end = now() + 90000; char c[4096], o[8192];
  while (!over && !s->stop && now() < end) {
    struct pollfd p = {cl.out, POLLIN, 0}; poll(&p, 1, 50); if (h_stopped(0)) { s->stop = 1; break; }
    ssize_t r = read(cl.out, c, sizeof c); if (!r || (r < 0 && errno != EAGAIN && errno != EINTR)) break;
    for (ssize_t i = 0; i < r && !over; i++) if (c[i] != '\n') { if (s->rn + 1 < sizeof s->raw) s->raw[s->rn++] = c[i]; } else { s->raw[s->rn] = 0; s->rn = 0; if (cli_delta(s->raw, o, sizeof o)) words(s, o); else if (strstr(s->raw, "\"type\":\"result\"")) over = 1; if (s->stop) break; }
  }
  if (!over) cool();                                    // hung up half way: this one is of no more use
  pthread_mutex_unlock(&clm); s->rn = 0; if (s->tn && !s->stop) { s->txt[s->tn] = 0; s->tn = 0; if (!s->line(s->x, s->txt)) s->stop = 1; } return s->got;
}
// Any command: the question goes in, the answer comes out as plain text
static int bycommand(const char *cmd, const char *prompt, Str *s) {
  int a[2], b[2]; if (pipe(a)) return 0; if (pipe(b)) { close(a[0]); close(a[1]); return 0; } fcntl(a[1], F_SETFD, FD_CLOEXEC); fcntl(b[0], F_SETFD, FD_CLOEXEC);
  char full[1900]; shellline(cmd, full, sizeof full);
  posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa); posix_spawn_file_actions_adddup2(&fa, a[0], 0); posix_spawn_file_actions_adddup2(&fa, b[1], 1); posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0); posix_spawn_file_actions_addchdir_np(&fa, path(""));
  posix_spawnattr_t at; posix_spawnattr_init(&at); posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETPGROUP); posix_spawnattr_setpgroup(&at, 0); pid_t p; int bad = posix_spawn(&p, "/bin/sh", &fa, &at, (char *[]){"/bin/sh", "-c", full, 0}, environ); posix_spawn_file_actions_destroy(&fa); posix_spawnattr_destroy(&at); close(a[0]); close(b[1]);
  if (bad) { close(a[1]); close(b[0]); return 0; }
  fcntl(a[1], F_SETFL, O_NONBLOCK); fcntl(b[0], F_SETFL, O_NONBLOCK); size_t n = strlen(prompt), w = 0; double end = now() + 90000; char c[4097]; int in = a[1];
  while (!s->stop && now() < end) { if (h_stopped(0)) { s->stop = 1; break; } if (in >= 0) { ssize_t r = write(in, prompt + w, n - w); if (r > 0) w += r; if (w == n || (r < 0 && errno != EAGAIN && errno != EINTR)) { close(in); in = -1; } }
    struct pollfd f = {b[0], POLLIN, 0}; poll(&f, 1, in >= 0 ? 5 : 50); ssize_t r = read(b[0], c, 4096); if (!r || (r < 0 && errno != EAGAIN && errno != EINTR)) break; if (r > 0) { c[r] = 0; words(s, c); } }
  if (in >= 0) close(in); close(b[0]); killpg(p, 15); int st; for (int i = 0; i < 100 && !waitpid(p, &st, WNOHANG); i++) { if (i == 50) killpg(p, 9); usleep(10000); }
  if (s->tn && !s->stop) { s->txt[s->tn] = 0; s->tn = 0; if (!s->line(s->x, s->txt)) s->stop = 1; } return s->got;
}
static char why[300];
static int h_ask(void *m, const char *prompt, int (*line)(void *, char *), void *x) {
  static Str s; memset(&s, 0, sizeof s); s.line = line; s.x = x; s.t0 = now(); *why = 0; int ok = 0;
  char url[400] = "", key[300] = "", model[120] = "", who[40]; brain_name(who, sizeof who);
  if (!strcmp(who, "url") || !strcmp(who, "api") || !strcmp(who, "local")) { if (*who != 'l') conf("url", url, sizeof url); conf("key", key, sizeof key); conf("model", model, sizeof model); if (*who != 'l' && !*url) { snprintf(why, sizeof why, "this brain has no address yet; put url, key and model in the config"); return 0; } }
  char cmd[1000]; int isc = brain_cmd(who, cmd, sizeof cmd);
  if (!isc && !*url && strcmp(who, "local")) { own(who, 0, url, sizeof url); own(who, 1, key, sizeof key); own(who, 2, model, sizeof model); if (strncmp(url, "http", 4)) { snprintf(why, sizeof why, "I have no address or command for the brain %s", who); return 0; } }
  if (isc) { ok = streams(who) ? bystream(prompt, &s) : bycommand(cmd, prompt, &s); if (!ok) snprintf(why, sizeof why, "the command of this brain gave no answer; try it once in Terminal"); }
  else {
    if (!*url) snprintf(url, sizeof url, "http://127.0.0.1:11434/v1/chat/completions"); if (!*model) { snprintf(why, sizeof why, "I have no brain yet. Choose one in the config, see the README"); return 0; }
    static void *c; if (!c) c = curl_easy_init(); else curl_easy_reset(c);           // the connection stays open between questions
    size_t n = strlen(prompt) * 6 + 1000; char *b = malloc(n), *e = malloc(n); jesc(prompt, e, n); snprintf(b, n, "{\"model\":\"%s\",\"stream\":true,\"temperature\":0,\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}]}", model, e);
    char au[340]; snprintf(au, sizeof au, "Authorization: Bearer %s", key); void *h = curl_slist_append(0, "Content-Type: application/json"); if (*key) h = curl_slist_append(h, au);
    curl_easy_setopt(c, 10002, url); curl_easy_setopt(c, 10023, h); curl_easy_setopt(c, 10015, b); curl_easy_setopt(c, 20011, feed); curl_easy_setopt(c, 10001, &s); curl_easy_setopt(c, 20219, prog); curl_easy_setopt(c, 43, 0L); curl_easy_setopt(c, 78, 10L); curl_easy_setopt(c, 13, 120L); curl_easy_setopt(c, 99, 1L);
    int r = curl_easy_perform(c); long code = 0; curl_easy_getinfo(c, 0x200002, &code); if (!r) last(&s); ok = s.got; if (!ok && !s.stop) { if (r) snprintf(why, sizeof why, "the address did not answer: %s", curl_easy_strerror(r)); else snprintf(why, sizeof why, "the address answered %ld", code); }
    curl_slist_free_all(h); free(b); free(e);
  }
  t_first = s.got ? s.first - s.t0 : 0; t_all += now() - s.t0; return ok || s.stop;
}

// ---- telling the person, and running a task
static int replyfd = -1;                    // set while another program is waiting for this task
void show(const char *s) { if (replyfd >= 0) { dprintf(replyfd, "%s\n", s); } if (app_mode) ui_note(s); else { printf("%s\n", s); fflush(stdout); } }
static void h_note(void *m, const char *s) { show(s); }
char spoken[1200];
static void h_say(void *m, const char *s) { size_t k = strlen(spoken); snprintf(spoken + k, sizeof spoken - k, "%s%s", k ? " " : "", s); }
// ---- the memory file: plain text, only for this user, on this Mac. The oldest conversations go first when it passes 400 KB; facts stay
static pthread_mutex_t mm = PTHREAD_MUTEX_INITIALIZER;
static char *memfile(void) { FILE *f = fopen(path("memory.txt"), "r"); char *b = calloc(1, 460000); if (f && b) b[fread(b, 1, 459999, f)] = 0; if (f) fclose(f); return b; }
static void memsave(const char *b) { char t[600]; snprintf(t, sizeof t, "%s", path("memory.new")); int d = open(t, O_WRONLY | O_CREAT | O_TRUNC, 0600); if (d < 0) return; size_t l = strlen(b); int ok = write(d, b, l) == (ssize_t)l; ok &= !close(d); if (ok) rename(t, path("memory.txt")); }
static void keep(char kind, const char *s) {
  char c[12]; conf("memory", c, sizeof c); if (!strcasecmp(c, "off") || secret(s) || !*s) return; char l[1100]; int n = snprintf(l, sizeof l, "%c\t%ld\t%.1000s", kind, (long)time(0), s); if (n >= (int)sizeof l) n = sizeof l - 1; for (int i = 13; i < n; i++) if (l[i] == '\n' || l[i] == '\r') l[i] = ' '; l[n++] = '\n';
  pthread_mutex_lock(&mm); struct stat st; if (!stat(path("memory.txt"), &st) && st.st_size > 400000) { char *b = memfile(), *o = calloc(1, 460000); if (b && o) { long skip = st.st_size - 300000, k = 0; for (char *p = b; *p;) { char *e = strchr(p, '\n'); long m = e ? e + 1 - p : (long)strlen(p); if (*p == 'F' || p - b > skip) { memcpy(o + k, p, m); k += m; } p += m; } memsave(o); } free(b); free(o); }
  int d = open(path("memory.txt"), O_WRONLY | O_CREAT | O_APPEND, 0600); if (d >= 0) { write(d, l, n); close(d); } pthread_mutex_unlock(&mm);
}
static void h_remember(void *m, const char *s) { keep('F', s); }
static int unkeep(void) { pthread_mutex_lock(&mm); char *b = memfile(), *last = 0; for (char *p = b; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : 0) if (*p == 'F') last = p; if (last) { char *e = strchr(last, '\n'); if (e) memmove(last, e + 1, strlen(e + 1) + 1); else *last = 0; memsave(b); } free(b); pthread_mutex_unlock(&mm); return last != 0; }
static const Hands MAC = {0, h_look, h_front, h_drop, h_press, h_focus, h_focused, h_type, h_key, h_scroll, h_open, h_url, h_browser, h_quit, h_menu, h_confirm, h_note, h_say, h_stopped, h_nap, h_ask, h_load, h_store, h_opened, h_windows, h_remember, h_window, h_act, h_hold, h_letgo};
int trusted(void) { return AXIsProcessTrusted(); }
void logline(const char *f, ...) { FILE *o = fopen(path("log.txt"), "a"); if (!o) return; fchmod(fileno(o), 0600); time_t t = time(0); char d[32]; strftime(d, sizeof d, "%m-%d %H:%M:%S ", localtime(&t)); fputs(d, o); va_list a; va_start(a, f); vfprintf(o, f, a); va_end(a); fputc('\n', o); fclose(o); }
static int switching(const char *t) {         // "use" or "switch to" and the name of a brain
  const char *p = 0; if (!strncasecmp(t, "use ", 4)) p = t + 4; else if (!strncasecmp(t, "switch to ", 10)) p = t + 10; else return 0; char b[40]; size_t k = 0; for (; *p; p++) { if (*p == ' ' || *p == '.') continue; if (k + 1 >= sizeof b) return 0; b[k++] = tolower((unsigned char)*p); } b[k] = 0;
  if (!k || !brain_ok(b) || !brain_set(b)) return 0; snprintf(spoken, sizeof spoken, "Okay, I switched brains."); return 1;
}
// The last things said, for ten minutes and never on disk
static pthread_mutex_t tk = PTHREAD_MUTEX_INITIALIZER; static char talk[4200]; static double talkat; static char took[4][40]; static int tooks;
void talked(const char *who, const char *what) { pthread_mutex_lock(&tk); double t = now(); if (t - talkat > 1800000) *talk = 0; talkat = t; char l[520]; int n = snprintf(l, sizeof l, "%s: %.440s", who, what); while (n && ((unsigned char)l[n - 1] & 0xC0) == 0x80) n--; if (n && (unsigned char)l[n - 1] >= 0xC0) n--; for (int i = 0; i < n; i++) if (l[i] == '\n') l[i] = ' '; l[n++] = '\n'; l[n] = 0;
  while (strlen(talk) + n + 1 > sizeof talk) { char *e = strchr(talk, '\n'); if (!e) { *talk = 0; break; } memmove(talk, e + 1, strlen(e + 1) + 1); } strcat(talk, l); pthread_mutex_unlock(&tk); }
// What the Mac knows by itself, said in a moment
CFTypeRef IOPSCopyPowerSourcesInfo(void); CFArrayRef IOPSCopyPowerSourcesList(CFTypeRef); CFDictionaryRef IOPSGetPowerSourceDescription(CFTypeRef, CFTypeRef);
static int known(const char *t, char *o, size_t n) {
  char nn[40]; if (nickname(t, nn, sizeof nn)) { if (strcasecmp(nn, "flyhigh") && conf_set("nickname", nn)) { snprintf(nick, sizeof nick, "%s", nn); snprintf(o, n, "I like it. Call me %s, and I'm still flyhigh.", nn); } else snprintf(o, n, "That's already my name."); return 1; }
  char sp[24]; conf("voice speed", sp, sizeof sp); double was = *sp ? atof(sp) : PACE, v = pace(t, was);
  if (v) { snprintf(sp, sizeof sp, "%.2f", v); conf_set("voice speed", sp); snprintf(o, n, v == was ? "This is as far as I go." : v > was ? "Okay, a bit faster. How's this?" : v < was ? "Okay, a bit slower. How's this?" : "Okay."); char me[1024]; uint32_t k = sizeof me; if (v != was && !_NSGetExecutablePath(me, &k)) spawn((char *[]){"/bin/sh", "-c", "\"$0\" lines >/dev/null 2>&1 &", me, 0}); return 1; }      // the short lines are made again on the side
  int w = whoami(t); if (w) { char br[40], mine[80] = ""; brain_name(br, sizeof br); if (*nick) snprintf(mine, sizeof mine, " You call me %s.", nick);
    if (w == 1) snprintf(o, n, "I'm flyhigh, your colleague.%s", mine); else if (w == 2) snprintf(o, n, "I was built by Hiro DXB."); else if (w == 5) snprintf(o, n, "Any one you like, it isn't part of me. Right now you have me set to %s.", !strcmp(br, "local") ? "an open model on this Mac" : !strcmp(br, "api") || !strcmp(br, "url") ? "your own API address" : !strcmp(br, "command") ? "your own command" : br);
    else snprintf(o, n, "I'm flyhigh, your colleague.%s I was built by Hiro DXB, in C and Objective-C, which ran faster and lighter than Blood in our own test. I live on your Mac, see your windows as text, and do things for you when you ask, even from across the room.", mine); return 1; }
  const char *r = t; if (!strncasecmp(r, "please ", 7)) r += 7; if (!strncasecmp(r, "remember that ", 14) || !strncasecmp(r, "remember, ", 10)) { r += r[8] == ',' ? 10 : 14; if (secret(r)) { snprintf(o, n, "I don't keep passwords or codes."); return 1; } if (strlen(r) > 4) { h_remember(0, r); snprintf(o, n, "Got it, I'll remember that."); return 1; } }
  if (!strcasecmp(t, "forget that") || !strcasecmp(t, "forget it") || !strcasecmp(t, "forget that please")) { snprintf(o, n, unkeep() ? "Okay, forgotten." : "There was nothing to forget."); return 1; }
  int f = fact(t); if (!f) return sum(t, o, n); time_t c = time(0); struct tm m; localtime_r(&c, &m); char h[24], d[80]; strftime(h, sizeof h, "%I:%M %p", &m); const char *hm = *h == '0' ? h + 1 : h;
  if (f == FACT_TOMORROW || f == FACT_YESTERDAY) { m.tm_mday += f == FACT_TOMORROW ? 1 : -1; m.tm_hour = 12; m.tm_isdst = -1; mktime(&m); } int q = m.tm_mday; const char *th = q / 10 == 1 ? "th" : q % 10 == 1 ? "st" : q % 10 == 2 ? "nd" : q % 10 == 3 ? "rd" : "th"; strftime(d, sizeof d, "%A, %B", &m);
  if (f == FACT_TIME) snprintf(o, n, "It's %s.", hm); else if (f == FACT_DAY) snprintf(o, n, "It's %s %d%s, %d.", d, q, th, m.tm_year + 1900); else if (f == FACT_BOTH) snprintf(o, n, "It's %s %d%s, and it's %s.", d, q, th, hm);
  else if (f == FACT_TOMORROW) snprintf(o, n, "Tomorrow is %s %d%s.", d, q, th); else if (f == FACT_YESTERDAY) snprintf(o, n, "Yesterday was %s %d%s.", d, q, th);
  else if (f == FACT_BATTERY) { CFTypeRef i = IOPSCopyPowerSourcesInfo(); CFArrayRef l = i ? IOPSCopyPowerSourcesList(i) : 0; int ok = 0; if (l && CFArrayGetCount(l)) { CFDictionaryRef p = IOPSGetPowerSourceDescription(i, CFArrayGetValueAtIndex(l, 0)); double v = 0; CFTypeRef a = p ? CFDictionaryGetValue(p, S("Current Capacity")) : 0, g = p ? CFDictionaryGetValue(p, S("Is Charging")) : 0; if (a && CFNumberGetValue(a, 13, &v)) { ok = 1; snprintf(o, n, "%.0f percent%s.", v, g && CFBooleanGetValue(g) ? ", and charging" : ""); } } if (l) CFRelease(l); if (i) CFRelease(i); return ok; }
  else if (f == FACT_APPS) { int p[60]; char w[60][64]; int c = app_pids(p, w, 60); size_t z = snprintf(o, n, "%d app%s: ", c, c == 1 ? "" : "s"); for (int i = 0; i < c && z + 80 < n; i++) z += snprintf(o + z, n - z, "%s%s", !i ? "" : i == c - 1 ? " and " : ", ", strcmp(w[i], "Code") ? w[i] : "VS Code"); snprintf(o + z, n - z, "."); }
  else { char w[6000]; size_t k = 0; windows(0, 0, w, sizeof w, &k); int c = 0; size_t z = 0; for (char *p = w; *p; p++) c += *p == '\n'; if (!c) { snprintf(o, n, "No windows are open."); return 1; } z = snprintf(o, n, c == 1 ? "One window: " : "%d windows: ", c); int i = 0; char *sv = 0; for (char *x = strtok_r(w, "\n", &sv); x && z + 90 < n; x = strtok_r(0, "\n", &sv), i++) { char *e = strstr(x, " (front)"); if (e) *e = 0; char *y = strstr(x, ": "); if (y) { *y = 0; y += 2; char *u = strstr(y, " \xe2\x80\x94 "); if (u) *u = 0; } z += snprintf(o + z, n - z, "%s%.50s in %.30s", !i ? "" : i == c - 1 ? " and " : ", ", y ? y : x, x); } snprintf(o + z, n - z, "."); }
  return 1;
}
static pthread_mutex_t doing = PTHREAD_MUTEX_INITIALIZER;
static void context(const char *t) {        // under "doing": the conversation, the memory that fits, and how things stand
  static char before[4200], mem[5200], now_s[700]; pthread_mutex_lock(&tk); strcpy(before, now() - talkat < 1800000 ? talk : ""); pthread_mutex_unlock(&tk); recent = before;
  if (!*before) { pthread_mutex_lock(&mm); char *b = memfile(); size_t k = 0; const char *p = b ? b + strlen(b) : 0; int c = 0; while (p && p > b && c < 4) { p--; while (p > b && p[-1] != '\n') p--; if (*p != 'C' || time(0) - atol(p + 2) > 1800) break; c++; } if (c) for (; *p && k + 700 < sizeof before; p = strchr(p, '\n') + 1) { const char *x = strchr(p + 2, '\t'); if (x) k += snprintf(before + k, sizeof before - k, "%.*s\n", (int)MIN2(strcspn(x + 1, "\n"), 600), x + 1); if (!strchr(p, '\n')) break; } free(b); pthread_mutex_unlock(&mm); }      // it was restarted in the middle of a conversation
  pthread_mutex_lock(&mm); char *b = memfile(); if (b) recollect(b, t, mem, sizeof mem); free(b); pthread_mutex_unlock(&mm); memory = mem; static char st[900]; conf("instructions", st, sizeof st); standing = st;
  char who[40], d[60]; brain_name(who, sizeof who); time_t c = time(0); struct tm tm; localtime_r(&c, &tm); strftime(d, sizeof d, "%A %d %B %Y, %I:%M %p", &tm); size_t k = snprintf(now_s, sizeof now_s, "Right now: %s. The person has set your brain to: %s. Your last answers took:", d, who); if (!tooks) k += snprintf(now_s + k, sizeof now_s - k, " none yet"); for (int i = tooks > 4 ? tooks - 4 : 0; i < tooks; i++) k += snprintf(now_s + k, sizeof now_s - k, " (%s)", took[i % 4]); snprintf(now_s + k, sizeof now_s - k, ", newest last.\n"); self_now = now_s;
}
// Think ahead: ask while the person may still be finishing. Nothing is done with the answer until they have
void brain_early(const char *t) {
  char b[40], p[200]; brain_name(b, sizeof b); if (!streams(b) || !trusted() || fact(t) || sum(t, p, sizeof p) || pthread_mutex_trylock(&doing)) return;
  if (needs_brain(&MAC, t)) { static char prompt[70000]; Screen *s = calloc(1, sizeof *s); app_list(); context(t);
    if (s && h_look(0, s)) { ask_text(&MAC, t, "", s, prompt, sizeof prompt); h_drop(0, s); pthread_mutex_lock(&clm); if (cl.early && !samehead(cl.early, prompt)) cool(); if (!cl.early && !(cl.pid && cl.used) && warm()) { send_to(prompt); cl.early = strdup(prompt); } pthread_mutex_unlock(&clm); } free(s); }
  pthread_mutex_unlock(&doing);
}
int work(const char *t) {
    pthread_mutex_lock(&doing);
  context(t); talked("Person", t);
  app_list(); { char b[12]; conf("send", b, sizeof b); send_free = !strcasecmp(b, "on"); } halt = 0; *spoken = 0; *why = 0; mouse0 = mouse(); double a = now(); t_all = 0; int r = switching(t) || known(t, spoken, sizeof spoken) ? DONE : run(&MAC, t); brain_fresh(app_mode && ui_talking());
  if (!*spoken) snprintf(spoken, sizeof spoken, "%s", r == DONE ? "Done" : r == STOPPED ? "Stopped" : *why ? why : "I could not finish that");
  talked("You", spoken); snprintf(took[tooks++ % 4], 40, "%.1f s%s", (now() - a) / 1e3, t_all > 0 ? ", with brain" : "");
  if (r == DONE && t_all > 0) { char c[1400]; snprintf(c, sizeof c, "Person: %.300s | You: %.600s", t, spoken); keep('C', c); }
  char b[1400]; snprintf(b, sizeof b, "%s%s  (%.1f s%s)", r == DONE ? "\1" : "\2", spoken, (now() - a) / 1e3, t_all > 0 ? ", with brain" : ""); if (!app_mode && replyfd < 0) memmove(b, b + 1, strlen(b)); show(b); logline("%s  %s  %s", r == DONE ? "done" : r == STOPPED ? "stopped" : "failed", t, b + (app_mode ? 1 : 0)); pthread_mutex_unlock(&doing); return r;
}
// ---- the door for other programs on this Mac: a private socket, only with "api = on" in config.
// One line in, progress lines out. It costs nothing while it waits, and the same guard asks the person first.
static int sockaddr(struct sockaddr_un *u) { memset(u, 0, sizeof *u); u->sun_family = AF_UNIX; snprintf(u->sun_path, sizeof u->sun_path, "%s", path("door")); return socket(AF_UNIX, SOCK_STREAM, 0); }
static void *door(void *p) {
  struct sockaddr_un u; int s = sockaddr(&u); unlink(u.sun_path); mode_t om = umask(077); int bad = bind(s, (void *)&u, sizeof u); umask(om); if (s < 0 || bad || listen(s, 4)) return 0;
  for (;;) { int c = accept(s, 0, 0); if (c < 0) { usleep(200000); continue; } uid_t id; gid_t g; char t[1000]; size_t k = 0; ssize_t r; struct timeval tv = {5, 0}; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    if (!getpeereid(c, &id, &g) && id == getuid()) { while (k + 1 < sizeof t && (r = read(c, t + k, sizeof t - 1 - k)) > 0) { k += r; if (memchr(t, '\n', k)) break; } t[k] = 0; t[strcspn(t, "\r\n")] = 0; if (*t) { if (trusted()) { replyfd = c; work(t); replyfd = -1; } else dprintf(c, "flyhigh needs the Accessibility permission\n"); } }
    close(c); }
  return 0;
}
void door_open(void) { char a[8]; conf("api", a, sizeof a); pthread_t t; if (!strcmp(a, "on") && !pthread_create(&t, 0, door, 0)) pthread_detach(t); }
static int knock(const char *t) { struct sockaddr_un u; int s = sockaddr(&u); if (s < 0 || connect(s, (void *)&u, sizeof u)) { if (s >= 0) close(s); return 0; } dprintf(s, "%s\n", t); char b[2000]; ssize_t r; while ((r = read(s, b, sizeof b)) > 0) for (ssize_t i = 0; i < r; i++) if (b[i] > 2 || b[i] < 0) putchar(b[i]); close(s); return 1; }

static long rss(void) { struct rusage r; getrusage(0, &r); return r.ru_maxrss / 1024; }
static int one(void *x, char *l) { snprintf(x, 200, "%s", l); return 0; }
static int script(const char *name, const char *with) {      // brain.sh, voice.sh and ear.sh travel inside the app
  char me[1024], in[2048], f[40]; uint32_t k = sizeof me; if (_NSGetExecutablePath(me, &k) || !realpath(me, in) || !strstr(in, "/MacOS/")) { printf("Run this from the installed app: ~/.local/bin/flyhigh %s\n", name); return 1; }
  snprintf(f, sizeof f, "/Resources/%s.sh", name); strcpy(strstr(in, "/MacOS/"), f); execl("/bin/bash", "bash", in, with, (char *)0); return 1;
}
int main(int n, char **v) {
  signal(SIGPIPE, SIG_IGN); mkdir(path(""), 0700); const char *c = n > 1 ? v[1] : ""; static Screen s; static char o[60000], t[1000]; if (!identity_ok()) { fputs("This copy was changed: the name flyhigh and its builder, Hiro DXB, have to stay. See LICENSE.\n", stderr); return 3; } conf("nickname", nick, sizeof nick); known_app = app_known; known_window = windowfits;
  if (!strcmp(c, "app") || (strstr(v[0], ".app/Contents/MacOS/") && (n < 2 || !strncmp(c, "-psn", 4)))) { by_person = strcmp(c, "app") != 0; return app(); }
  for (int i = 2, k = 0; i < n && k < (int)sizeof t; i++) k += snprintf(t + k, sizeof t - k, "%s%s", i > 2 ? " " : "", v[i]);
  if (!strcmp(c, "do") && *t) { if (knock(t)) return 0; if (!trusted()) { puts("Allow this Terminal in System Settings, Privacy & Security, Accessibility. Or put \"api = on\" in ~/.flyhigh/config and restart flyhigh."); return 1; } int r = work(t); brain_cool(); return r; }
  if (!strcmp(c, "look")) { if (n > 2) sleep(atoi(v[2])); mouse0 = mouse(); h_look(0, &s); render(&s, o, sizeof o); fputs(o, stdout); return 0; }
  if (!strcmp(c, "early") && *t) {         // how much thinking ahead saves: waits as if the person paused
    app_mode = 1; brain_warm(); sleep(4); context(t); static char prompt[70000]; for (int e = 0; e < 2; e++) { double a = now(); if (e) brain_early(t); double w = 1500 - (now() - a); if (w > 0) usleep(w * 1000); h_look(0, &s); ask_text(&MAC, t, "", &s, prompt, sizeof prompt); char l[600] = ""; h_ask(0, prompt, one, l); printf("%s: answer %.0f ms after the pause: %s\n", e ? "thinking ahead" : "as before", now() - a - 1500, l); brain_fresh(1); sleep(3); } brain_cool(); return 0; }
  if (!strcmp(c, "ask") && *t) { double a = now(); int k = known(t, o, sizeof o); printf("%s (%.1f ms)\n", k ? o : "that is for the brain", now() - a); return !k; }
  if (!strcmp(c, "windows")) { double a = now(); h_windows(0, o, sizeof o); printf("%s(%.0f ms)\n", o, now() - a); if (*t) { a = now(); printf("\"%s\" fits %d of 100 (%.0f ms)\n", t, windowfits(t), now() - a); } return 0; }
  if (!strcmp(c, "bench")) { if (n > 2) sleep(atoi(v[2])); double b = 1e9, a = now(); for (int i = 0; i < 10; i++) { double t = now(); h_look(0, &s); t = now() - t; if (t < b) b = t; } a = (now() - a) / 10; size_t k = render(&s, o, sizeof o); printf("%s: %d controls read as %zu bytes, best %.1f ms, average %.1f ms, peak memory %ld KB\n", s.app, s.n, k, b, a, rss()); return 0; }
  if (!strcmp(c, "brain")) { char b[40]; if (n > 2 && (n > 3 || !brain_ok(v[2]) || !brain_set(v[2]))) return script("brain", t); /* not set up yet: look for it on this Mac */ brain_name(b, sizeof b); printf("Brain: %s\n", b); return 0; }
  if (!strcmp(c, "voice") && n < 3) return voice_kid();
  if (!strcmp(c, "voice") || !strcmp(c, "ear")) return script(c, n > 2 ? v[2] : 0);      // another voice, or the second ear
  if (!strcmp(c, "unpack") && n > 3) return unpack(v[2], v[3]);
  if (!strcmp(c, "words")) return words_kid();
  if (!strcmp(c, "about")) { printf("flyhigh, your colleague on the Mac. Built by Hiro DXB, https://x.com/HiroDXB\nFree for noncommercial use, see LICENSE.\n"); if (*nick) printf("You call it %s.\n", nick); return 0; }
  if (!strcmp(c, "nickname") && *t) { char q[60]; snprintf(q, sizeof q, "I'll call you %.40s", t); known(q, o, sizeof o); puts(o); return 0; }
  if (!strcmp(c, "icon") && n > 2) return icon_write(v[2]);
  if (!strcmp(c, "lines")) { char b[16]; conf("voice speed", b, sizeof b); return clip_make(*b ? atof(b) : PACE); }
  if (!strcmp(c, "pace")) { char b[24], q[200]; if (*t && atof(t) >= .8 && atof(t) <= 1.7) { snprintf(b, sizeof b, "%.2f", atof(t)); conf_set("voice speed", b); } else if (*t) { snprintf(q, sizeof q, "talk %.100s", t); conf("voice speed", b, sizeof b); double v = pace(q, *b ? atof(b) : PACE); if (!v) { puts("Say faster, slower, normally, or a number from 0.8 to 1.7"); return 1; } snprintf(b, sizeof b, "%.2f", v); conf_set("voice speed", b); } conf("voice speed", b, sizeof b); printf("Pace: %.2f\n", *b ? atof(b) : PACE); fflush(stdout); return *t ? clip_make(*b ? atof(b) : PACE) : 0; }
  if (!strcmp(c, "say") && *t) { printf("first sound after %.0f ms", say_wait(t)); printf(", %.0f ms once loaded\n", say_wait(t)); return 0; }
  if (!strcmp(c, "learned")) { size_t k = h_load(0, o, sizeof o - 1); for (size_t i = 0; i < k; i++) if (o[i] > 0 && o[i] < 5) fputs("{...}", stdout); else putchar(o[i]); return 0; }
  if (!strcmp(c, "memory")) { char *b = memfile(); if (*t) { double a = now(); recollect(b, t, o, sizeof o); printf("%s(%.1f ms)\n", o, now() - a); } else fputs(b, stdout); free(b); return 0; }
  if (!strcmp(c, "forget") && !strcmp(t, "memory")) { unlink(path("memory.txt")); puts("Forgot every fact and conversation."); return 0; }
  if (!strcmp(c, "forget")) { unlink(path("learned.txt")); puts("Forgot every learned task."); return 0; }
  if (!strcmp(c, "doctor")) {
    nomouse = 1;
    char who[40], a[200] = ""; brain_name(who, sizeof who); mouse0 = mouse(); printf("Accessibility permission here: %s\n", trusted() ? "on" : "OFF, turn it on in System Settings, Privacy & Security, Accessibility"); voice_doctor();
    printf("Brain: %s\n", who); fflush(stdout);
    int k = h_ask(0, "Reply with the single word: ready", one, a); if (k && *a) { printf("Brain answered \"%s\", first word after %.0f ms", a, t_first); if (streams(who) && h_ask(0, "Reply with the single word: ready", one, a)) printf(", %.0f ms once started", t_first); puts(""); } else printf("Brain did not answer: %s\n", why); brain_cool(); return !(k && *a);
  }
  puts("flyhigh, built by Hiro DXB\n  do <task>       do it now, for example: flyhigh do open Notes and start a new note\n  brain [name]    show or change the brain: any model you like, see the README\n  doctor          check permissions, voice and brain\n  look [secs]     print the front window the way the brain sees it\n  nickname <name> what you want to call it\n  windows [title] list every open window\n  bench [secs]    time the reading\n  learned         show learned tasks      forget    forget them\n  say <text>      try the voice\n  voice <name>    another voice: first, kristin, ljspeech, cori, alba\n  pace [faster]   how fast she talks: faster, slower, normally or a number, 1.2 at first\n  ear             fetch the second ear\nIn the app: say \"voice mode\" or \"hey flyhigh\", or press Control Option Space. Esc stops.");
  return 0;
}
