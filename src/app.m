// flyhigh for macOS: the flyhigh window, the ear, the voice, and which apps are there.
// Asleep by design: the window is built the first time it is needed, its timer runs only while it is on screen,
// and the speech recogniser runs only while there is sound.
#import <Cocoa/Cocoa.h>
#import <AVFoundation/AVFoundation.h>
#import <Speech/Speech.h>
#import <Carbon/Carbon.h>
#import <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <mach/mach.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#include "app.h"
#include "core.h"
#define RGB(r, g, b, a) [NSColor colorWithSRGBRed:r / 255. green:g / 255. blue:b / 255. alpha:a]
#define MAIN(...) dispatch_async(dispatch_get_main_queue(), ^{ __VA_ARGS__; });
// Speech and sound are loaded when first used, so the command line and a closed ear never pay for them.
static Class lazy(NSString *n) { static dispatch_once_t o; dispatch_once(&o, ^{ dlopen("/System/Library/Frameworks/Speech.framework/Speech", RTLD_LAZY); dlopen("/System/Library/Frameworks/AVFoundation.framework/AVFoundation", RTLD_LAZY); }); return NSClassFromString(n); }
static BOOL confis(const char *k, const char *v) { char b[80]; conf(k, b, sizeof b); return !strcasecmp(b, v); }

// ---- apps
// Names worth hearing right: what is installed, the most used first.
static const char *const usual[] = {"Visual Studio Code", "Telegram", "Notes", "TextEdit", "Brave Browser", "WhatsApp", 0};      // until the habits say more
char *path(const char *);
static char *habits(void) { static char b[8192]; *b = 0; FILE *f = fopen(path("habits.txt"), "r"); if (f) { b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); } return b; }
void app_used(const char *p) { const char *s = strrchr(p, '/'); char n[120]; snprintf(n, sizeof n, "%s", s ? s + 1 : p); char *e = strstr(n, ".app"); if (e) *e = 0; char *b = habits(); habit_add(b, 8192, n, time(0)); int d = open(path("habits.txt"), O_WRONLY | O_CREAT | O_TRUNC, 0600); if (d >= 0) { write(d, b, strlen(b)); close(d); } }
static const char **heardnames(void) { static const char *n[130]; static dispatch_once_t o; dispatch_once(&o, ^{ @autoreleasepool {
  static struct { const char *s; double h; } a[120]; int k = 0, m = 0; long t = time(0); char *hb = habits(); NSMutableString *all = [NSMutableString new]; for (NSString *d in @[@"/Applications", [@"~/Applications" stringByExpandingTildeInPath], @"/System/Applications"]) for (NSString *f in [NSFileManager.defaultManager contentsOfDirectoryAtPath:d error:nil]) if ([f hasSuffix:@".app"] && m < 120) { const char *b = strdup(f.stringByDeletingPathExtension.UTF8String); double h = habit(hb, b, t); for (int i = 0; usual[i]; i++) if (!strcmp(b, usual[i])) h += .5; int j = m++; for (; j && a[j - 1].h < h; j--) a[j] = a[j - 1]; a[j].s = b; a[j].h = h; }
  for (int i = 0; i < m; i++) { n[k++] = a[i].s; [all appendFormat:@"%@%s", all.length ? @", " : @"", a[i].s]; if (!strcmp(a[i].s, "Visual Studio Code")) n[k++] = "Visual Studio"; }
  app_names = strdup(all.UTF8String); } }); return n; }
int app_find(const char *name, char *path, size_t n) { @autoreleasepool {
  static const char *alias[][2] = {{"vs code", "Visual Studio Code"}, {"vscode", "Visual Studio Code"}, {"code", "Visual Studio Code"}, {"vs court", "Visual Studio Code"}, {"vs cold", "Visual Studio Code"}, {"bs code", "Visual Studio Code"}, {"be s code", "Visual Studio Code"}, {"we s code", "Visual Studio Code"}, {"reach s code", "Visual Studio Code"}, {"v s code", "Visual Studio Code"}, {"s code", "Visual Studio Code"}, {"escort", "Visual Studio Code"}, {"visual studio", "Visual Studio Code"},
    {"text it", "TextEdit"}, {"text edit", "TextEdit"}, {"text added", "TextEdit"}, {"text editor", "TextEdit"}, {"nodes", "Notes"}, {"note", "Notes"}, {"grave browser", "Brave Browser"}, {"rave browser", "Brave Browser"}, {"brief browser", "Brave Browser"}, {"grave", "Brave Browser"}, {"what's app", "WhatsApp"}, {"what's up", "WhatsApp"}, {"whats up", "WhatsApp"}, {"whats app", "WhatsApp"}, {"what sap", "WhatsApp"}, {"tele graham", "Telegram"},
     {"settings", "System Settings"}, {"system preferences", "System Settings"}, {0, 0}};
  if (!strncasecmp(name, "the ", 4)) name += 4; else if (!strncasecmp(name, "my ", 3)) name += 3;
  for (int i = 0; alias[i][0]; i++) if (!strcasecmp(name, alias[i][0])) { name = alias[i][1]; break; }
  int best = 0; NSString *hit = nil;
  for (NSString *d in @[@"/Applications", @"/System/Applications", @"/System/Applications/Utilities", @"/Applications/Utilities", [@"~/Applications" stringByExpandingTildeInPath], @"/System/Library/CoreServices"])
    for (NSString *f in [NSFileManager.defaultManager contentsOfDirectoryAtPath:d error:nil]) { if (![f hasSuffix:@".app"]) continue; if ([d hasSuffix:@"CoreServices"] && ![f isEqual:@"Finder.app"]) continue; int s = appscore(f.stringByDeletingPathExtension.UTF8String, name); if (s > best) { best = s; hit = [d stringByAppendingPathComponent:f]; } }
  if (!best) for (const char **h = heardnames(); *h; h++) if (soundslike(name, *h) && strcasecmp(name, *h)) return app_find(*h, path, n);     // said, not spelled
  int pid = 0, rb = best;
  for (NSRunningApplication *a in NSWorkspace.sharedWorkspace.runningApplications) {
    if (a.activationPolicy != NSApplicationActivationPolicyRegular || a.processIdentifier == getpid()) continue;
    if (hit && [a.bundleURL.path isEqual:hit]) { pid = a.processIdentifier; break; }
    if (!hit && a.localizedName) { int s = appscore(a.localizedName.UTF8String, name); if (s > rb) { rb = s; pid = a.processIdentifier; } }
  }
  if (path) snprintf(path, n, "%s", hit ? hit.fileSystemRepresentation : ""); return pid;
} }
void app_list(void) { heardnames(); }
int app_known(const char *name) { char p[1024]; return app_find(name, p, sizeof p) || *p; }
int app_pid(const char *bundle) { @autoreleasepool { return *bundle ? [NSRunningApplication runningApplicationsWithBundleIdentifier:@(bundle)].firstObject.processIdentifier : 0; } }
int app_pids(int *p, char (*n)[64], int max) { @autoreleasepool { int k = 0; for (NSRunningApplication *a in NSWorkspace.sharedWorkspace.runningApplications) if (k < max && a.activationPolicy == NSApplicationActivationPolicyRegular && a.processIdentifier != getpid()) { p[k] = a.processIdentifier; snprintf(n[k++], 64, "%s", a.localizedName.UTF8String ?: ""); } return k; } }
int app_quit(int pid) { @autoreleasepool { return pid != getpid() && [[NSRunningApplication runningApplicationWithProcessIdentifier:pid] terminate]; } }

// ---- the voice: our own (voice.c) when its files are there, else the best Apple one. Nothing is loaded until voice mode opens
@interface Voice : NSObject <AVSpeechSynthesizerDelegate> @end
static AVSpeechSynthesizer *syn; static AVSpeechSynthesisVoice *who; static Voice *vox; static volatile BOOL talking; static volatile double said0, saidfirst, pausedAt; static NSMutableString *saying; static BOOL overlap, own; static NSString *last;
@implementation Voice
- (void)speechSynthesizer:(AVSpeechSynthesizer *)s didStartSpeechUtterance:(AVSpeechUtterance *)u { if (!saidfirst) saidfirst = now(); }
- (void)over { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 250 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ if (!syn.speaking) talking = NO; }); }
- (void)speechSynthesizer:(AVSpeechSynthesizer *)s didFinishSpeechUtterance:(AVSpeechUtterance *)u { [self over]; }
- (void)speechSynthesizer:(AVSpeechSynthesizer *)s didCancelSpeechUtterance:(AVSpeechUtterance *)u { [self over]; }
@end
static AVSpeechSynthesisVoice *bestvoice(const char *want) {      // the one asked for, else premium, else enhanced, else Samantha
  AVSpeechSynthesisVoice *b = nil; int bs = -1; static NSString *const like[] = {@"Ava", @"Zoe", @"Serena", @"Jamie", @"Samantha"};
  for (AVSpeechSynthesisVoice *v in [lazy(@"AVSpeechSynthesisVoice") speechVoices]) { int s = 0; if (*want) { if (strncasecmp(v.name.UTF8String, want, strlen(want))) continue; } else if (![v.language hasPrefix:@"en"] || [v.identifier containsString:@"eloquence"] || [v.identifier containsString:@"speech.synthesis"]) continue; s = (int)v.quality * 100; for (int i = 0; i < 5; i++) if ([v.name hasPrefix:like[i]]) s += 20 - i; if (s > bs) { bs = s; b = v; } }
  return b;
}
// The person speaks first. The voice stops in the middle of a word and goes on from there when they have finished.
static void hush(void) { if (!talking || pausedAt) return; if (own ? deck_pause() : [syn pauseSpeakingAtBoundary:AVSpeechBoundaryImmediate]) { pausedAt = now(); talking = NO; } }
static void goon(void) { if (!pausedAt) return; pausedAt = 0; if (own) { BOOL more = deck_busy(); talking = more; if (more) overlap = YES; deck_resume(); } else if (syn.paused) { talking = YES; overlap = YES; [syn continueSpeaking]; } }
static void quiet(void) { pausedAt = 0; talking = NO; deck_clear(); [syn stopSpeakingAtBoundary:AVSpeechBoundaryImmediate]; }
static float setting(const char *k, float d) { char b[24]; conf(k, b, sizeof b); return *b ? atof(b) : d; }
static void speak(const char *s);
static NSString *aloud(NSString *t) {      // 10:05 is said "10 oh 5"
  if ([t rangeOfString:@":"].location == NSNotFound) return t; for (NSArray *r in @[@[@"\\b(\\d{1,2}):00\\b", @"$1"], @[@"\\b(\\d{1,2}):0(\\d)\\b", @"$1 oh $2"], @[@"\\b(\\d{1,2}):(\\d\\d)\\b", @"$1 $2"]]) t = [t stringByReplacingOccurrencesOfString:r[0] withString:r[1] options:NSRegularExpressionSearch range:NSMakeRange(0, t.length)]; return t;
}
static void spokeout(void);
static void deckheard(int what) { MAIN(
  if (what == DECK_SOUND) { if (!saidfirst) saidfirst = now(); }
  else if (what == DECK_LOST) { if (last) { own = NO; talking = NO; pausedAt = 0; speak(last.UTF8String); } }
  else if (!deck_busy()) { deck_still(); dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 250 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ if (own && !deck_busy() && talking) { talking = NO; spokeout(); } }); }) }
static void speak(const char *s) {          // main thread. An empty line only gets the voice ready
  char v[80]; conf("voice", v, sizeof v); if (!strcasecmp(v, "off")) return; BOOL more = own ? deck_busy() : syn.speaking;
  if ((!*v || !strcasecmp(v, "own")) && deck_open(deckheard)) {
    own = YES; if (!*s) return; NSString *t = @(s); if (!t.length) return; t = aloud(t); if (t.length > 300) t = [[t substringToIndex:300] stringByAppendingString:@". The rest is on the screen."];
    if (deck_say(t.UTF8String, setting("voice speed", 1.12), setting("voice volume", .8))) { last = t; if (!saying || !more) { saying = [NSMutableString new]; said0 = now(); saidfirst = 0; } [saying appendFormat:@" %@", t]; if (!pausedAt) talking = YES; overlap = YES; return; }
  }
  own = NO; if (!strcasecmp(v, "own")) *v = 0;
  if (!syn) { syn = [lazy(@"AVSpeechSynthesizer") new]; vox = [Voice new]; syn.delegate = vox; } if (!who || !*s) who = bestvoice(v) ?: bestvoice("");
  NSString *t = @(s); if (!t.length) t = @" "; if (t.length > 300) t = [[t substringToIndex:300] stringByAppendingString:@". The rest is on the screen."];
  AVSpeechUtterance *u = [[lazy(@"AVSpeechUtterance") alloc] initWithString:t]; u.voice = who; u.rate = .42 * setting("voice speed", 1.12); u.pitchMultiplier = setting("voice pitch", .96); u.volume = *s ? setting("voice volume", .8) : 0; u.preUtteranceDelay = u.postUtteranceDelay = 0;
  if (*s) { if (!saying || !syn.speaking) saying = [NSMutableString new]; [saying appendFormat:@" %@", t]; said0 = now(); saidfirst = 0; if (!pausedAt) talking = YES; overlap = YES; } [syn speakUtterance:u];      // more to say waits its turn
}
// A short line at once, while there is nothing else to say. Off with "small talk = off"
static BOOL chat(int kind) {
  char v[80]; conf("voice", v, sizeof v); if ((*v && strcasecmp(v, "own")) || confis("small talk", "off") || talking || pausedAt) return NO;
  const char *w = deck_clip(kind, setting("voice speed", 1.12), setting("voice volume", .8), deckheard); if (!w) return NO;
  own = YES; saying = [NSMutableString stringWithFormat:@" %s", w]; said0 = now(); saidfirst = said0; talking = overlap = YES; return YES;
}
double say_wait(const char *s) { @autoreleasepool { speak(s); double end = now() + 20000; while (talking && now() < end) [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.02]]; return saidfirst ? saidfirst - said0 : -1; } }

// ---- the window
static void permit(void);
@interface Panel : NSPanel @end
@implementation Panel - (BOOL)canBecomeKeyWindow { return YES; } @end
@interface Dot : NSButton @end
@implementation Dot - (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; } @end
static CGImageRef logo(int size);
@interface Card : NSView @property NSTextField *t; @property int kind; @end
@implementation Card - (BOOL)isFlipped { return YES; } @end
enum { STEP, GOOD, BAD, TALK, YOU };
enum { ASLEEP, WAKE, BOX };
@interface Fly : NSObject <NSTextFieldDelegate, NSApplicationDelegate> @end
static CFStringRef ownmicrophone(void); static Fly *me; static int state; static volatile int answer; static volatile BOOL asking;
enum { RATE = 16000 };                      // the last second is kept, so the first word is not lost
@implementation Fly {
  Panel *win, *dot; BOOL open; NSTextField *field, *stats; NSButton *eye, *brainb; NSMutableArray<Card *> *cards; NSTimer *tick; double hideAt, statAt; uint32_t cpu[2]; BOOL statOn;
  AudioQueueRef eng; AudioUnit can; dispatch_queue_t cq, q2; BOOL bare; volatile double cleanAt; float part[1600]; int pn_; SFSpeechRecognizer *rec; SFSpeechAudioBufferRecognitionRequest *req; SFSpeechRecognitionTask *job; float ring[RATE]; int rn, rp; pthread_mutex_t mu;
  float said[RATE * 28]; int sn; double checkedAt; BOOL two, checking; NSString *raw;      // the sentence so far, for the second ear
  double questionAt, earlyAt; BOOL filled; int job_no, mused; NSString *asked; double patience, loudAt, heardAt, typedAt; float hum, peak, echo; int over; BOOL trace, mixed; int loud, gen; BOOL waking; NSString *heard; volatile int queued; volatile int epoch; dispatch_queue_t q; BOOL gate, used; double busyAt, bornAt, openedAt; volatile double alive, soundful; double again_in; BOOL ownmic, ownbad; NSTimer *care;
}
static const double W = 360, GAP = 16, PAD = 8, DOT = 56;      // only the icon shows, at the bottom left. A click on it opens and closes the rest
- (instancetype)init { self = [super init]; cards = [NSMutableArray new]; pthread_mutex_init(&mu, 0); q = dispatch_queue_create("work", DISPATCH_QUEUE_SERIAL); cq = dispatch_queue_create("echo", DISPATCH_QUEUE_SERIAL); q2 = dispatch_queue_create("clean", DISPATCH_QUEUE_SERIAL); statOn = !confis("stats", "off"); gate = !confis("gate", "off"); trace = confis("trace", "on"); hum = .002; questionAt = -1e9; heard = @""; return self; }
- (NSTextField *)label:(NSRect)r size:(double)s { NSTextField *t = [[NSTextField alloc] initWithFrame:r]; t.bezeled = t.editable = t.selectable = t.drawsBackground = NO; t.font = [NSFont systemFontOfSize:s]; return t; }
- (NSButton *)button:(NSString *)s at:(NSRect)r act:(SEL)a { NSButton *b = [[NSButton alloc] initWithFrame:r]; b.bordered = NO; b.target = self; b.action = a; [self name:b as:s]; return b; }
- (void)name:(NSButton *)b as:(NSString *)s { b.attributedTitle = [[NSAttributedString alloc] initWithString:s attributes:@{NSForegroundColorAttributeName: RGB(150, 154, 162, 1), NSFontAttributeName: [NSFont systemFontOfSize:10]}]; }
- (void)build {
  if (win) return; NSRect s = NSScreen.screens.firstObject.frame; double H = round(s.size.height * .4);
  win = [[Panel alloc] initWithContentRect:NSMakeRect(s.origin.x + GAP, s.origin.y + GAP + DOT + 4, W, H) styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:YES];
  win.level = NSStatusWindowLevel; win.releasedWhenClosed = win.hidesOnDeactivate = NO; win.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary; win.opaque = NO; win.backgroundColor = NSColor.clearColor; win.hasShadow = YES; win.appearance = [NSAppearance appearanceNamed:NSAppearanceNameVibrantDark];
  NSVisualEffectView *g = [[NSVisualEffectView alloc] initWithFrame:NSMakeRect(0, 0, W, H)]; g.material = NSVisualEffectMaterialHUDWindow; g.blendingMode = NSVisualEffectBlendingModeBehindWindow; g.state = NSVisualEffectStateActive; g.wantsLayer = YES; g.layer.cornerRadius = 5; g.layer.masksToBounds = YES; win.contentView = g;
  NSView *shade = [[NSView alloc] initWithFrame:g.bounds]; shade.wantsLayer = YES; shade.layer.backgroundColor = RGB(16, 17, 20, .55).CGColor; [g addSubview:shade];
  stats = [self label:NSMakeRect(PAD, H - 22, W - 142, 14) size:10]; stats.font = [NSFont monospacedDigitSystemFontOfSize:10 weight:NSFontWeightRegular]; stats.textColor = RGB(165, 169, 178, 1); stats.lineBreakMode = NSLineBreakByTruncatingTail; [g addSubview:stats];
  brainb = [self button:@"" at:NSMakeRect(W - 134, H - 25, 62, 20) act:@selector(brain)]; brainb.toolTip = @"Which brain is used. Click to switch."; [g addSubview:brainb];
  eye = [self button:statOn ? @"hide" : @"stats" at:NSMakeRect(W - 70, H - 25, 36, 20) act:@selector(eye)]; [g addSubview:eye]; [g addSubview:[self button:@"✕" at:NSMakeRect(W - 30, H - 25, 24, 20) act:@selector(shut)]];
  NSView *box = [[NSView alloc] initWithFrame:NSMakeRect(PAD, PAD, W - 2 * PAD, 32)]; box.wantsLayer = YES; box.layer.cornerRadius = 5; box.layer.backgroundColor = RGB(8, 9, 11, .6).CGColor; [g addSubview:box];
  field = [self label:NSMakeRect(8, 6, W - 2 * PAD - 16, 19) size:13]; field.editable = field.selectable = YES; field.focusRingType = NSFocusRingTypeNone; field.textColor = RGB(226, 228, 233, 1); field.placeholderString = @"Say or type what to do"; field.target = self; field.action = @selector(enter); field.cell.sendsActionOnEndEditing = NO; field.cell.scrollable = YES; field.delegate = self; [box addSubview:field];
  dot = [[Panel alloc] initWithContentRect:NSMakeRect(s.origin.x + GAP - 6, s.origin.y + GAP - 6, DOT, DOT) styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:YES]; dot.level = win.level; dot.collectionBehavior = win.collectionBehavior; dot.releasedWhenClosed = dot.hidesOnDeactivate = NO; dot.opaque = NO; dot.backgroundColor = NSColor.clearColor;
  Dot *b = [[Dot alloc] initWithFrame:NSMakeRect(0, 0, DOT, DOT)]; b.bordered = NO; b.target = self; b.action = @selector(flip); b.toolTip = @"flyhigh. Click to show or hide what is going on."; b.accessibilityLabel = @"flyhigh"; CGImageRef im = logo(DOT * 2); if (im) { b.image = [[NSImage alloc] initWithCGImage:im size:NSMakeSize(DOT, DOT)]; CGImageRelease(im); } dot.contentView = b;
}
- (void)flip { open = !open; hideAt = 0; if (open) [self front:YES]; else { [self release_keys]; [win orderOut:nil]; } }
- (void)reveal { open = YES; [self front:NO]; }      // something the person has to read
- (void)front:(BOOL)keys { [self build]; if (!dot.visible) { dot.alphaValue = 1; [dot orderFrontRegardless]; } if (open && !win.visible) { [self name:brainb as:@"brain"]; statAt = 0; win.alphaValue = 0; [win orderFrontRegardless]; [NSAnimationContext runAnimationGroup:^(NSAnimationContext *c) { c.duration = .16; win.animator.alphaValue = 1; }]; } if (keys && open) { [win makeKeyWindow]; [win makeFirstResponder:field]; } hideAt = 0;
  if (!tick) { tick = [NSTimer scheduledTimerWithTimeInterval:.15 target:self selector:@selector(beat) userInfo:nil repeats:YES]; tick.tolerance = .05; } }
- (void)hide { [tick invalidate]; tick = nil; [win orderOut:nil]; [dot orderOut:nil]; open = NO; used = YES; busyAt = now(); if (!talking && state != BOX) deck_close(); for (Card *c in cards) [c removeFromSuperview]; [cards removeAllObjects]; }
- (void)release_keys { if (win.isKeyWindow) { [win orderOut:nil]; [win orderFrontRegardless]; } }     // hand the keyboard back, so typing lands in the app and not in our own box
- (void)eye { statOn = !statOn; [self name:eye as:statOn ? @"hide" : @"stats"]; stats.hidden = !statOn; statAt = 0; }
- (void)brain { char b[40]; if (!brain_next(b, sizeof b)) { [self card:@"To switch here, list your brains in ~/.flyhigh/config, for example: brains = local, api" kind:STEP]; return; } NSString *n = @(b); dispatch_async(dispatch_get_global_queue(0, 0), ^{ int ok = brain_set(n.UTF8String); MAIN([self card:[(ok ? @"Brain: " : @"Not set up yet: ") stringByAppendingString:n] kind:ok ? GOOD : BAD]; if (state == BOX) dispatch_async(dispatch_get_global_queue(0, 0), ^{ brain_warm(); });) }); }
- (void)shut { if (queued) { epoch++; halt = 1; } [self leave]; [self hide]; }
- (void)layout:(BOOL)move { double y = PAD + 32 + PAD, top = win.contentView.bounds.size.height - 32; for (NSInteger i = cards.count - 1; i >= 0; i--) { Card *c = cards[i]; NSRect r = c.frame; r.origin.y = y; if (y + r.size.height > top) { while (i >= 0) { [cards[0] removeFromSuperview]; [cards removeObjectAtIndex:0]; i--; } break; } if (move) c.animator.frame = r; else c.frame = r; y += r.size.height + 6; } }
- (void)paint:(Card *)c { static const int k[][6] = {{40, 42, 47, 176, 180, 188}, {52, 56, 62, 214, 217, 222}, {74, 26, 26, 240, 190, 186}, {78, 45, 18, 246, 206, 168}, {24, 25, 29, 214, 150, 96}}; const int *v = k[c.kind]; c.layer.backgroundColor = RGB(v[0], v[1], v[2], .8).CGColor; c.t.textColor = RGB(v[3], v[4], v[5], 1); }
- (void)card:(NSString *)s kind:(int)k {
  if (!s.length) return; [self front:NO]; if (cards.count && [cards.lastObject.t.stringValue isEqual:s]) return;
  double w = W - 2 * PAD; NSTextField *t = [self label:NSZeroRect size:12]; t.stringValue = s; t.lineBreakMode = NSLineBreakByWordWrapping; t.maximumNumberOfLines = 7; t.cell.truncatesLastVisibleLine = YES; double h = MIN(ceil([t.cell cellSizeForBounds:NSMakeRect(0, 0, w - 38, 400)].height), 108);
  Card *c = [[Card alloc] initWithFrame:NSMakeRect(PAD, PAD + 40, w, h + 14)]; c.wantsLayer = YES; c.layer.cornerRadius = 5; c.t = t; c.kind = k; t.frame = NSMakeRect(8, 7, w - 38, h); [c addSubview:t]; NSButton *x = [self button:@"✕" at:NSMakeRect(w - 26, 4, 20, 20) act:@selector(drop:)]; [c addSubview:x]; [self paint:c];
  [cards addObject:c]; [win.contentView addSubview:c]; c.alphaValue = 0; [NSAnimationContext runAnimationGroup:^(NSAnimationContext *n) { n.duration = .18; c.animator.alphaValue = 1; [self layout:YES]; }];
}
- (void)drop:(NSButton *)b { Card *c = (Card *)b.superview; [c removeFromSuperview]; [cards removeObject:c]; [self layout:YES]; }
- (void)note:(NSString *)s { int k = STEP; if (s.length && [s characterAtIndex:0] < 3) { k = [s characterAtIndex:0] == 1 ? GOOD : BAD; s = [s substringFromIndex:1]; } else if ([s hasPrefix:@"FAILED"]) k = BAD; if ((k == GOOD || (k == BAD && ![s hasPrefix:@"FAILED"])) && confis("voice", "off")) [self reveal]; [self card:s kind:k]; }
- (void)readstats {
  host_cpu_load_info_data_t c; mach_msg_type_number_t n = HOST_CPU_LOAD_INFO_COUNT; mach_port_t h = mach_host_self(); double p = 0; if (!host_statistics(h, HOST_CPU_LOAD_INFO, (host_info_t)&c, &n)) { uint32_t idle = c.cpu_ticks[CPU_STATE_IDLE], all = idle + c.cpu_ticks[0] + c.cpu_ticks[1] + c.cpu_ticks[3], d = all - cpu[0]; if (cpu[0] && d) p = 100. * (1 - (double)(idle - cpu[1]) / d); cpu[0] = all; cpu[1] = idle; }
  vm_statistics64_data_t v; n = HOST_VM_INFO64_COUNT; double mem = 0; if (!host_statistics64(h, HOST_VM_INFO64, (host_info64_t)&v, &n)) mem = ((double)v.active_count + v.wire_count + v.compressor_page_count) * vm_kernel_page_size / 1073741824.; mach_port_deallocate(mach_task_self(), h);
  struct statfs f; double disk = statfs("/", &f) ? 0 : (double)f.f_bavail * f.f_bsize / 1073741824.; int apps = 0; for (NSRunningApplication *a in NSWorkspace.sharedWorkspace.runningApplications) apps += a.activationPolicy == NSApplicationActivationPolicyRegular;
  stats.stringValue = [NSString stringWithFormat:@"CPU %.0f%%  RAM %.0f/%.0fG  DISK %.0fG  APPS %d", p, mem, NSProcessInfo.processInfo.physicalMemory / 1073741824., disk, apps];
}
- (void)beat {                              // only while the window is on screen
  double t = now(); dot.alphaValue = queued ? .7 + .3 * sin(t / 180) : state == BOX ? 1 : .8; if (open && statOn && t > statAt) { statAt = t + 2000; [self readstats]; }
  if (CGEventSourceKeyState(1, 53)) { if (queued) { halt = 1; epoch++; } quiet(); if (state == BOX) { [self leave]; [self card:@"Voice mode closed" kind:STEP]; } hideAt = t + 1500; }
  if (pausedAt && !heard.length && !typedAt && t - pausedAt > 1500) goon();      // it was only a noise
  if (state == BOX) {
    if (two && heard.length && !talking && !typedAt && !asking && heardAt != checkedAt && patience > 500 && t - heardAt > 250) [self check];
    if (heard.length && !talking && !pausedAt && !queued && !typedAt && !asking && heardAt != earlyAt && patience > 700 && t - heardAt > (two && (checking || heardAt != checkedAt) ? 800 : 400)) { earlyAt = heardAt; char b[1000]; if (spoken_kind(heard.UTF8String, b, sizeof b) == SAID_TASK && !confis("early", "off")) { NSString *e = @(b + wake(b)); if (e.length > 5) dispatch_async(dispatch_get_global_queue(0, 0), ^{ brain_early(e.UTF8String); }); } }
    if (heard.length && !talking && t - heardAt > patience) [self finish]; else if (!heard.length && typedAt && t - typedAt > 5000) [self finish];
    return;
  }
  if (queued || talking || asking) hideAt = 0; else if (!hideAt) hideAt = t + 3000; else if (t > hideAt && !NSPointInRect(NSEvent.mouseLocation, dot.frame) && !(open && NSPointInRect(NSEvent.mouseLocation, win.frame))) [self hide];
}
- (void)controlTextDidChange:(NSNotification *)n { typedAt = now(); heard = @""; if (state != BOX) hideAt = now() + 60000; }
- (void)enter { [self finish]; }

// ---- what was said or typed, once it ends
- (void)finish { [self take]; if (!pausedAt) return; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 350 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ if (!self->heard.length) goon(); }); }
- (void)take {
  NSString *s = field.stringValue; heard = raw = @""; checking = NO; typedAt = 0; field.stringValue = @""; [self cut]; if (!s.length) return;
  char t[1000]; int k = spoken_kind(s.UTF8String, t, sizeof t);
  if (k == SAID_OFF) { [self off]; return; }
  if (asking) { if (k == SAID_YES || k == SAID_GO) answer = 1; else if (k == SAID_NO || k == SAID_STOP) answer = 2; return; }
  if (k == SAID_STOP || ((pausedAt || talking) && stops(s.UTF8String, 1))) {      // short, and what next
    BOOL read = pausedAt || talking; quiet(); if (queued) { epoch++; halt = 1; } talked("Person", s.UTF8String); if (read) talked("You", "(stopped speaking in the middle, as asked)");
    if (state == BOX) [self stopped:read ? (last.length > 140 ? 2 : 1) : queued ? 3 : 0]; return; }
  if (pausedAt) talked("You", "(was interrupted while speaking)");
  if (k == SAID_CHAT) { if (strcasestr(t, "thank")) chat(CLIP_THANKS); else if (!strcasecmp(t, "hello") || !strcasecmp(t, "hi")) chat(CLIP_WAKE); return; }
  if (k == SAID_YES || k == SAID_NO) { BOOL mine = now() - questionAt < 60000; questionAt = -1e9; if (!mine) return; if (k == SAID_NO) { speak("Okay, no problem."); talked("Person", "no"); return; } }      // the answer to what she asked last
  if (k == SAID_END || k == SAID_GO) [self leave]; if (k == SAID_END) { [self card:@"Voice mode closed" kind:STEP]; return; }
  int w = wake(t); if (w && !t[w]) return; if (t[w]) [self launch:@(t + w)];
}
- (void)launch:(NSString *)t {
  if (!t) return; [self card:t kind:YOU]; if (!trusted()) { permit(); [self reveal]; [self card:@"I need the Accessibility permission: System Settings, Privacy & Security, Accessibility, flyhigh" kind:BAD]; return; }
  [self release_keys]; queued++; int e = epoch;
  dispatch_async(q, ^{ if (e == epoch) { dispatch_sync(dispatch_get_main_queue(), ^{ self->filled = NO; self->job_no++; self->asked = t; }); work(t.UTF8String); char *s = strdup(spoken); MAIN(if (e == self->epoch) [self tell:@(s) ?: @"Done"]; free(s);) } MAIN(queued--;) });
}

// ---- the ear
- (void)cut { gen++; pthread_mutex_lock(&mu); SFSpeechAudioBufferRecognitionRequest *r = req; req = nil; rn = sn = 0; loud = 0; pthread_mutex_unlock(&mu); [r endAudio]; [job cancel]; job = nil; }
- (void)afresh { if (!heard.length && req) [self cut]; }      // it has finished speaking: an answer in its own words must not be taken for its echo
- (void)deaf { [self cut]; if (eng) { AudioQueueRef e = eng; eng = 0; AudioQueueDispose(e, true); } }
static AVAudioPCMBuffer *pcm(const float *p, int n) { static AVAudioFormat *f; if (!f) f = [[lazy(@"AVAudioFormat") alloc] initWithCommonFormat:AVAudioPCMFormatFloat32 sampleRate:RATE channels:1 interleaved:NO]; AVAudioPCMBuffer *b = [[lazy(@"AVAudioPCMBuffer") alloc] initWithPCMFormat:f frameCapacity:n]; b.frameLength = n; memcpy(b.floatChannelData[0], p, n * sizeof *p); return b; }
// Her own voice is taken out of the sound by macOS, the way a phone call does it. Only while a conversation is open: the light way below keeps running and
// takes over again by itself, so no word is lost in the change. Earphones make no echo, and there this would turn them into a telephone, so it is left out.
static UInt32 speaker(void) { AudioObjectPropertyAddress a = {kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0}; AudioDeviceID d = 0; UInt32 n = sizeof d, k = 0; if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &n, &d)) return 0; a.mSelector = kAudioDevicePropertyTransportType; n = sizeof k; AudioObjectGetPropertyData(d, &a, 0, 0, &n, &k); return k; }
static OSStatus cleaned(void *u, AudioUnitRenderActionFlags *f, const AudioTimeStamp *t, UInt32 bus, UInt32 n, AudioBufferList *x) {
  Fly *me_ = (__bridge Fly *)u; static float b[4096]; if (n > 4096) return 0; AudioBufferList l = {1, {{1, n * sizeof(float), b}}}; if (!me_->can || AudioUnitRender(me_->can, f, t, 1, n, &l)) return 0;
  for (UInt32 i = 0; i < n; i++) { me_->part[me_->pn_++] = b[i]; if (me_->pn_ == 1600) { me_->pn_ = 0; float *c = malloc(sizeof me_->part); if (!c) continue; memcpy(c, me_->part, sizeof me_->part); dispatch_async(me_->q2, ^{ me_->cleanAt = now(); [me_ sound:c count:1600]; free(c); }); } } return 0;
}
static OSStatus silent(void *u, AudioUnitRenderActionFlags *f, const AudioTimeStamp *t, UInt32 bus, UInt32 n, AudioBufferList *x) { for (UInt32 i = 0; i < x->mNumberBuffers; i++) memset(x->mBuffers[i].mData, 0, x->mBuffers[i].mDataByteSize); *f |= kAudioUnitRenderAction_OutputIsSilence; return 0; }
- (void)cancel:(BOOL)on { UInt32 out = speaker(); BOOL phones = out == kAudioDeviceTransportTypeBluetooth || out == kAudioDeviceTransportTypeBluetoothLE; bare = !phones; if (on && (out != kAudioDeviceTransportTypeBuiltIn || confis("echo", "off"))) on = NO;
  dispatch_async(cq, ^{
    if (!on) { AudioUnit u = self->can; if (!u) return; AudioOutputUnitStop(u); self->can = 0; self->cleanAt = 0; self->pn_ = 0; AudioUnitUninitialize(u); AudioComponentInstanceDispose(u); return; }
    if (self->can || state != BOX) return; AudioComponentDescription d = {kAudioUnitType_Output, kAudioUnitSubType_VoiceProcessingIO, kAudioUnitManufacturer_Apple, 0, 0}; AudioComponent c = AudioComponentFindNext(0, &d); AudioUnit u = 0; if (!c || AudioComponentInstanceNew(c, &u)) return;
    AudioStreamBasicDescription f = {RATE, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 4, 1, 4, 1, 32, 0}; UInt32 yes = 1, no = 0; AURenderCallbackStruct in = {cleaned, (__bridge void *)self}, none = {silent, 0};
    CFStringRef uid = ownmicrophone(); if (uid) { AudioDeviceID mic = 0; UInt32 k = sizeof mic; AudioObjectPropertyAddress a = {kAudioHardwarePropertyTranslateUIDToDevice, kAudioObjectPropertyScopeGlobal, 0}; if (!AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, sizeof uid, &uid, &k, &mic) && mic) AudioUnitSetProperty(u, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 1, &mic, sizeof mic); CFRelease(uid); }
    OSStatus e = AudioUnitSetProperty(u, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 1, &yes, sizeof yes); if (!e) e = AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &f, sizeof f); if (!e) e = AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f);
    if (!e) e = AudioUnitSetProperty(u, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 0, &in, sizeof in); if (!e) e = AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &none, sizeof none); AudioUnitSetProperty(u, kAUVoiceIOProperty_VoiceProcessingEnableAGC, kAudioUnitScope_Global, 0, &no, sizeof no);
    if (@available(macOS 14.0, *)) { AUVoiceIOOtherAudioDuckingConfiguration z = {0, kAUVoiceIOOtherAudioDuckingLevelMin}; AudioUnitSetProperty(u, kAUVoiceIOProperty_OtherAudioDuckingConfiguration, kAudioUnitScope_Global, 0, &z, sizeof z); }      // music keeps playing
    self->pn_ = 0; if (!e) e = AudioUnitInitialize(u); if (!e) { self->can = u; e = AudioOutputUnitStart(u); } if (e) { logline("voice: no echo cancelling (%d)", (int)e); self->can = 0; AudioUnitUninitialize(u); AudioComponentInstanceDispose(u); }
  }); }
- (void)sound:(const float *)p count:(int)n {      // on the audio thread, ten times a second: is anybody there?
  alive = now(); if (n < 16) return; float e = 0; for (int i = 0; i < n; i += 2) e += p[i] * p[i]; e = sqrtf(e / (n / 2)); if (e > 0) soundful = alive;
  pthread_mutex_lock(&mu); if (talking && state != BOX) { rn = 0; loud = 0; pthread_mutex_unlock(&mu); return; }
  BOOL on = !gate || e > fmaxf(.0015f, hum * 1.8f); hum += (e < hum ? .2f : .004f) * (e - hum); double t = now(); if (on) { loudAt = t; loud++; } else loud = 0; peak = fmaxf(peak, e);
  if (!talking) { echo = 0; over = 0; } else { over = echo > 0 && saidfirst && t - saidfirst > 700 && e > fmaxf(.01f, now() - cleanAt < 500 ? hum * 5 : echo * 2.2f) ? over + 1 : 0; if (!over) echo = fmaxf(e, echo * .99f); if (over == 2) MAIN(hush();) }      // much louder than its own voice: somebody is talking
  static float hush0[RATE]; BOOL deafnow = talking && bare && now() - cleanAt > 500 && over < 2 && n <= RATE;      // speakers and no cancelling: her own words are kept from the recogniser, until somebody is clearly louder
  if (req) { [req appendAudioPCMBuffer:pcm(deafnow ? hush0 : p, n)]; [self keep:deafnow ? hush0 : p count:n]; if (state == WAKE && t - loudAt > 1200 && !waking) { waking = YES; int g = gen; MAIN(waking = NO; if (g == gen && state == WAKE) [self rest];) } }
  else { for (int i = 0; i < n; i++) { ring[rp] = p[i]; rp = (rp + 1) % RATE; } rn = MIN(rn + n, RATE); if (loud >= 2 && !waking) { waking = YES; MAIN(waking = NO; [self begin];) } }
  pthread_mutex_unlock(&mu);
}
static void heardsome(void *u, AudioQueueRef q, AudioQueueBufferRef b, const AudioTimeStamp *t, UInt32 k, const AudioStreamPacketDescription *d) { @autoreleasepool { Fly *f = (__bridge Fly *)u; if (now() - f->cleanAt < 500) f->alive = f->soundful = now(); else [f sound:b->mAudioData count:b->mAudioDataByteSize / sizeof(float)]; AudioQueueEnqueueBuffer(q, b, 0, 0); } }
static BOOL twoears(void) { return !confis("second ear", "off") && !confis("ear", "off") && [NSLocale.currentLocale.localeIdentifier hasPrefix:@"en"] && words_there(); }
- (void)keep:(const float *)p count:(int)n { if (!two) return; if (sn + n > RATE * 28) sn = RATE * 28; else { memcpy(said + sn, p, n * sizeof *p); sn += n; } }      // under the lock. Full: too long for it, the first ear has it all
- (void)rest { pthread_mutex_lock(&mu); SFSpeechAudioBufferRecognitionRequest *r = req; req = nil; pthread_mutex_unlock(&mu); [r endAudio]; }     // quiet again: let it finish the last words, then nothing runs
- (void)begin {
  if (!eng || req || state == ASLEEP) return; [job cancel]; job = nil; int g = ++gen; mixed = overlap = talking;
  SFSpeechAudioBufferRecognitionRequest *r = [lazy(@"SFSpeechAudioBufferRecognitionRequest") new]; r.shouldReportPartialResults = YES; if (rec.supportsOnDeviceRecognition) r.requiresOnDeviceRecognition = YES; r.contextualStrings = @[*nick ? [NSString stringWithFormat:@"hey %s", nick] : @"hey flyhigh", @"voice mode", @"flyhigh", @"hey flyhigh", @"end voice mode", @"bye flyhigh", @"VS Code"]; { static NSArray *more; if (!more) { NSMutableArray *m = [NSMutableArray new]; for (const char **h = heardnames(); *h && m.count < 90; h++) [m addObject:@(*h)]; more = m; } r.contextualStrings = [r.contextualStrings arrayByAddingObjectsFromArray:more]; }
  job = [rec recognitionTaskWithRequest:r resultHandler:^(SFSpeechRecognitionResult *res, NSError *err) { NSString *s = res.bestTranscription.formattedString; if (self->trace) logline("trace: %s \"%s\" %s", res.isFinal ? "final" : "heard", s.UTF8String ?: "", err.localizedDescription.UTF8String ?: ""); BOOL end = res.isFinal || err; MAIN(if (g == self->gen) [self got:s end:end];) }];
  pthread_mutex_lock(&mu); sn = 0; if (rn) { int st = (rp - rn + RATE) % RATE, one = MIN(rn, RATE - st); [r appendAudioPCMBuffer:pcm(ring + st, one)]; [self keep:ring + st count:one]; if (rn > one) { [r appendAudioPCMBuffer:pcm(ring, rn - one)]; [self keep:ring count:rn - one]; } } rn = 0; req = r; if (trace) logline("trace: sound, level %.4f over %.4f, listening", peak, hum); peak = 0; pthread_mutex_unlock(&mu);
}
// What was heard becomes the sentence, and sets how long to wait for more: a whole command runs soon, an unfinished sentence gets time
- (BOOL)take_in:(NSString *)s {
  const char *u = s.UTF8String; char fx[1000], pl[2000]; snprintf(fx, sizeof fx, "%s", shutoff(u) ? "shut down" : u + wake(u)); hearfix(fx, sizeof fx, heardnames()); NSString *r = @(fx) ?: @""; if (!r.length || [r isEqual:heard]) return NO;
  heard = r; patience = instant(fx, pl, sizeof pl) || spoken_kind(fx, pl, sizeof pl) ? 1000 : lookup(fx) ? 1500 : 2200; if (fact(fx) || sum(fx, pl, sizeof pl)) patience = 600; if (stops(fx, talking || pausedAt)) patience = 450; field.stringValue = r; return YES;
}
// A short pause: the second ear hears the sentence again. It answers within the pause, and more words in the meantime make its answer old
- (void)check {
  checkedAt = heardAt; if (mixed || !raw.length) return; pthread_mutex_lock(&mu); int n = sn; float *p = n >= RATE / 2 && n < RATE * 28 ? calloc(MAX(n, RATE), sizeof *p) : 0; if (p) memcpy(p, said, n * sizeof *p); pthread_mutex_unlock(&mu); if (!p) return;
  static NSString *names; if (!names) { NSMutableString *m = [NSMutableString stringWithString:@"fly high :3.0/hey fly high :3.0"]; int k = 0; for (const char **h = heardnames(); *h && k < 40; h++) { const char *c = *h; while (isalpha((unsigned char)*c) || *c == ' ') c++; if (!*c && strlen(*h) > 3) { [m appendFormat:@"/%@", @(*h).lowercaseString]; k++; } } names = m; }
  checking = YES; double at = heardAt, a = now(); NSString *first = raw; words_ask(p, MAX(n, RATE), names.UTF8String, ^(const char *t) { char b[1000]; int ok = second(first.UTF8String, t, b, sizeof b); double ms = now() - a; NSString *s = ok ? @(b) : nil;
    MAIN(self->checking = NO; if (self->trace) logline("trace: second ear, %.0f ms: %s", ms, s.UTF8String ?: "(the first is kept)"); if (s && state == BOX && at == self->heardAt && self->heard.length && !self->typedAt) [self take_in:s];) }); free(p);
}
- (void)got:(NSString *)s end:(BOOL)end {
  if (overlap) mixed = YES;
  if (mixed && state == BOX && s.length) { int b = barge(saying.UTF8String ?: "", s.UTF8String); if (b < 0) s = @""; else { s = @(s.UTF8String + b); hush(); } }
  if (talking) { if (end) { gen++; job = nil; [self rest]; } return; }
  if (state == WAKE && s.length) { int w = wake(s.UTF8String); if (w || wake_end(s.UTF8String)) { logline("voice: woke"); if (!w) { [self cut]; [self listen]; return; } [self listen]; [self greet]; } }
  if (state == BOX && s.length && !(typedAt && now() - typedAt < 5000) && ![s isEqual:raw]) { raw = s; if ([self take_in:s]) heardAt = now(); }
  if (end) { gen++; job = nil; [self rest]; if (state == WAKE && s.length > 0) return; }
}
// The Mac's own microphone, also with earphones in: those would drop to telephone sound. 0 when there is none.
static CFStringRef ownmicrophone(void) {
  AudioObjectPropertyAddress a = {kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, 0}; AudioDeviceID d[32]; UInt32 n = sizeof d; if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &n, d)) return 0;
  for (UInt32 i = 0; i < n / sizeof *d; i++) { UInt32 kind = 0, k = sizeof kind, in = 0; a.mScope = kAudioObjectPropertyScopeGlobal; a.mSelector = kAudioDevicePropertyTransportType; if (AudioObjectGetPropertyData(d[i], &a, 0, 0, &k, &kind) || kind != kAudioDeviceTransportTypeBuiltIn) continue;
    a.mScope = kAudioObjectPropertyScopeInput; a.mSelector = kAudioDevicePropertyStreams; if (AudioObjectGetPropertyDataSize(d[i], &a, 0, 0, &in) || !in) continue; a.mScope = kAudioObjectPropertyScopeGlobal; a.mSelector = kAudioDevicePropertyDeviceUID; CFStringRef u = 0; k = sizeof u; if (!AudioObjectGetPropertyData(d[i], &a, 0, 0, &k, &u) && u) return u; }
  return 0;
}
// Every ten seconds: a microphone that gives nothing at all is opened afresh, and after use the program starts itself anew to give memory back.
- (void)look_after { double t = now();
  if (eng && !talking && (t - alive > 5000 || t - soundful > (again_in ?: 10000))) { logline("voice: the microphone gave nothing, opening it again"); again_in = MIN((again_in ?: 10000) * 2, 300000); if (ownmic) ownbad = YES; else ownbad = NO; [self deaf]; if (![self hear]) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ if (state != ASLEEP) [self hear]; }); }
  else if (eng && again_in && t - openedAt > 60000 && t - soundful < 1000) again_in = 0;
  if (state == BOX || dot.visible || queued || talking || asking) { busyAt = t; return; } if (req || t - busyAt < 60000) return;
  task_vm_info_data_t v; mach_msg_type_number_t n = TASK_VM_INFO_COUNT; if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&v, &n)) return; double mb = v.phys_footprint / 1048576.;
  if (!(used && mb > 8) && !(mb > 20 && t - bornAt > 600000)) return;
  char p[1024]; uint32_t k = sizeof p; if (_NSGetExecutablePath(p, &k)) return; logline("rest: %.1f MB, starting anew", mb); [self deaf]; deck_close(); for (int f = 3; f < 256; f++) fcntl(f, F_SETFD, FD_CLOEXEC); execv(p, (char *[]){p, "app", 0}); [self ear];
}
- (BOOL)hear {
  if (eng) return YES; Class R = lazy(@"SFSpeechRecognizer"); if (!R) return NO;
  if (!rec) rec = [[R alloc] initWithLocale:NSLocale.currentLocale] ?: [[R alloc] initWithLocale:[NSLocale localeWithLocaleIdentifier:@"en-US"]]; if (!rec) return NO;
  AudioStreamBasicDescription f = {RATE, kAudioFormatLinearPCM, kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 4, 1, 4, 1, 32, 0}; OSStatus e = AudioQueueNewInput(&f, heardsome, (__bridge void *)self, 0, 0, 0, &eng);
  char mc[20]; conf("mic", mc, sizeof mc); CFStringRef u = strcasecmp(mc, "system") && !ownbad ? ownmicrophone() : 0; ownmic = NO; if (u) { if (!e) ownmic = !AudioQueueSetProperty(eng, kAudioQueueProperty_CurrentDevice, &u, sizeof u); CFRelease(u); }
  for (int i = 0; !e && i < 3; i++) { AudioQueueBufferRef b; if (!(e = AudioQueueAllocateBuffer(eng, RATE / 10 * sizeof(float), &b))) AudioQueueEnqueueBuffer(eng, b, 0, 0); }
  if (!e) e = AudioQueueStart(eng, 0); if (e) { logline("voice: the microphone did not start (%d)", (int)e); if (eng) AudioQueueDispose(eng, true); eng = 0; return NO; } openedAt = alive = soundful = now(); two = twoears(); return YES;
}
- (void)allowed:(void (^)(void))then no:(void (^)(void))no {
  Class R = lazy(@"SFSpeechRecognizer"); SFSpeechRecognizerAuthorizationStatus s = (SFSpeechRecognizerAuthorizationStatus)[(id)R authorizationStatus]; if (s == SFSpeechRecognizerAuthorizationStatusAuthorized) { then(); return; } if (s != SFSpeechRecognizerAuthorizationStatusNotDetermined) { no(); return; }
  [R requestAuthorization:^(SFSpeechRecognizerAuthorizationStatus a) { MAIN(if (a == SFSpeechRecognizerAuthorizationStatusAuthorized) then(); else no();) }];
}
- (void)leave { if (state != BOX) return; [self cancel:NO]; words_close(); goon(); heard = raw = @""; typedAt = 0; field.stringValue = @""; [self release_keys]; if (confis("ear", "off")) { state = ASLEEP; [self deaf]; } else { state = WAKE; [self cut]; } if (!queued) dispatch_async(dispatch_get_global_queue(0, 0), ^{ brain_fresh(0); }); }
- (void)listen { if (state == BOX) return; state = BOX; if (confis("voice", "off")) open = YES; /* she answers in text, so it has to be seen */ [self front:YES]; MAIN(speak("")); field.stringValue = @""; heard = raw = @""; checking = NO; typedAt = 0; dispatch_async(dispatch_get_global_queue(0, 0), ^{ brain_warm(); }); if ((two = twoears())) words_open();
  if (confis("ear", "off") && confis("voice", "off")) return;      // and the microphone is left alone
  [self allowed:^{ if (state == BOX && [self hear]) [self cancel:YES]; else if (state == BOX) { [self reveal]; [self card:@"I cannot reach the microphone. You can type instead." kind:BAD]; } } no:^{ [self reveal]; [self card:@"Voice needs Speech Recognition: System Settings, Privacy & Security. You can type instead." kind:BAD]; }]; }
- (void)ear { if (confis("ear", "off")) return; Class R = lazy(@"SFSpeechRecognizer"); if ((SFSpeechRecognizerAuthorizationStatus)[(id)R authorizationStatus] != SFSpeechRecognizerAuthorizationStatusAuthorized) return; if (state == ASLEEP) state = WAKE; if (![self hear]) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ if (state != ASLEEP && !self->eng) [self ear]; }); }
- (void)again { ownbad = NO; [self cancel:NO]; [self deaf]; if (state != ASLEEP) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{ [self ear]; }); }      // the Mac woke up: open the microphone afresh
- (void)mind { bornAt = busyAt = now(); care = [NSTimer scheduledTimerWithTimeInterval:10 target:self selector:@selector(look_after) userInfo:nil repeats:YES]; care.tolerance = 5; }
// "flyhigh shut down": gone completely, until the Dock button or the next login
- (void)off { quiet(); epoch++; halt = 1; if (asking) answer = 2; [self card:@"Shutting down. The Dock button brings me back." kind:STEP]; speak("Goodbye."); dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 1600 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ logline("shut down"); [self deaf]; deck_close(); exit(0); }); }
- (BOOL)applicationShouldHandleReopen:(NSApplication *)a hasVisibleWindows:(BOOL)v { if (state != BOX) { [self listen]; [self greet]; } return NO; }      // the Dock button
// Called, and nothing more said: answer, so it is clear that she is awake. Never over a task that came in the same breath
- (void)greet { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 650 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ if (state == BOX && !self->heard.length && !self->queued && !self->typedAt) chat(CLIP_WAKE); }); }
// The brain is busy: say so after a moment. Then a pause of two seconds and another line, with longer pauses the longer it takes. Only spoken, never shown
- (void)musing { if (filled || !queued) return; filled = YES; mused = 0; [self hum:.45 kind:lookup(asked.UTF8String ?: "") ? CLIP_LOOK : CLIP_THINK]; }
- (void)hum:(double)wait kind:(int)k { int e = epoch, one = job_no; dispatch_after(dispatch_time(DISPATCH_TIME_NOW, wait * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ if (!self->queued || e != self->epoch || one != self->job_no || self->heard.length || asking || !self->filled) return; if (chat(k)) self->mused++; }); }
- (void)hum_on { if (queued && filled && mused && mused < 8) [self hum:2 + (mused - 1) * 1.5 kind:CLIP_LONG]; }
// The result: "ahh, found it" before an answer that took a while, and not always the same "done"
- (void)tell:(NSString *)t { BOOL waited = filled && mused; filled = NO; questionAt = [t hasSuffix:@"?"] ? now() + t.length * 65 : -1e9; if ([t isEqual:@"Done"]) { if (!talking && !pausedAt && chat(CLIP_DONE)) return; } else if (waited && lookup(asked.UTF8String ?: "") && found(t.UTF8String)) chat(CLIP_FOUND); speak(t.UTF8String); }
// What fits after "stop": 0 nothing was going on, 1 a short answer, 2 a long one, 3 a task. Only a long answer has a shorter version to offer
- (void)stopped:(int)k {
  static const char *const say[4][3] = {{"Okay.", "Okay, I'm here.", "Alright."}, {"Okay.", "Okay, stopped.", "Alright, I'll stop there."}, {"Okay, stopped. Want the short version?", "Alright, I'll stop there. Shall I sum it up instead?", "Okay. Do you want just the main point?"}, {"Okay, I stopped. What should I do instead?", "Stopped. What would you like instead?", "Alright, I've stopped that. What should I change?"}};
  static int n; const char *w = say[k][n++ % 3]; talked("You", w); speak(w); questionAt = k == 2 ? now() + 3000 : -1e9;
}
- (void)hot { if (state == BOX) { [self leave]; if (!queued) [self hide]; } else [self listen]; }
@end

static void spokeout(void) { if (state == BOX) [me afresh]; [me hum_on]; }
void ui_note(const char *s) { NSString *t = @(s); if (t) MAIN([me note:t]; if ([t isEqual:@"thinking"]) [me musing];) }
int ui_talking(void) { return state == BOX; }
int ask_person(const char *q) { @autoreleasepool {     // the alert, or a spoken yes or no while voice mode is open
  answer = 0; asking = YES; if (app_mode) { char *c = strdup(q); MAIN(speak(c); free(c);) }
  SInt32 e = 0; NSDictionary *d = @{(__bridge id)kCFUserNotificationAlertHeaderKey: @"flyhigh", (__bridge id)kCFUserNotificationAlertMessageKey: @(q) ?: @"Go ahead?", (__bridge id)kCFUserNotificationDefaultButtonTitleKey: @"No", (__bridge id)kCFUserNotificationAlternateButtonTitleKey: @"Yes, do it"};
  CFUserNotificationRef n = CFUserNotificationCreate(0, 60, kCFUserNotificationCautionAlertLevel, &e, (__bridge CFDictionaryRef)d); CFOptionFlags r = 0; int yes = 0;
  for (double end = now() + 60000; n && !e && now() < end;) { if (!CFUserNotificationReceiveResponse(n, .15, &r)) { yes = (r & 3) == kCFUserNotificationAlternateResponse; break; } if (answer) { yes = answer == 1; CFUserNotificationCancel(n); break; } }
  if (n) CFRelease(n); asking = NO; return yes;
} }
void voice_doctor(void) { @autoreleasepool { Class R = lazy(@"SFSpeechRecognizer"); SFSpeechRecognizer *r = [[R alloc] initWithLocale:NSLocale.currentLocale]; printf("Speech for %s: %s\n", NSLocale.currentLocale.localeIdentifier.UTF8String, !r ? "not supported" : r.supportsOnDeviceRecognition ? "understood on this Mac" : "sent to Apple to be understood (this Mac has no on-device model for it)"); printf("Second ear: %s\n", words_there() ? "there, hears every sentence again" : "not there, bash ear.sh fetches it"); char v[80]; conf("voice", v, sizeof v); if ((!*v || !strcasecmp(v, "own")) && deck_there()) { puts("Voice: our own, made on this Mac"); return; } AVSpeechSynthesisVoice *b = bestvoice(v) ?: bestvoice(""); printf("Voice: %s (%s)\n", b.name.UTF8String, b.quality == 3 ? "premium" : b.quality == 2 ? "enhanced" : "basic, a better one can be downloaded"); } }
static OSStatus hotkey(EventHandlerCallRef a, EventRef b, void *c) { [me hot]; return 0; }
static void permit(void) { if (!trusted()) AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString *)kAXTrustedCheckOptionPrompt: @YES}); }      // asking is what puts flyhigh in the list in System Settings
int app(void) { @autoreleasepool {
  NSString *id = NSBundle.mainBundle.bundleIdentifier; if (id) for (NSRunningApplication *a in [NSRunningApplication runningApplicationsWithBundleIdentifier:id]) if (a.processIdentifier != getpid()) return 0;       // one is enough
  app_mode = 1; NSApplication *a = NSApplication.sharedApplication; a.activationPolicy = NSApplicationActivationPolicyAccessory; me = [Fly new]; a.delegate = me;
  EventTypeSpec t = {kEventClassKeyboard, kEventHotKeyPressed}; InstallEventHandler(GetApplicationEventTarget(), hotkey, 1, &t, 0, 0); EventHotKeyRef k; if (RegisterEventHotKey(kVK_Space, controlKey | optionKey, (EventHotKeyID){'FLYH', 1}, GetApplicationEventTarget(), 0, &k)) logline("the hot key is taken by another app");
  [NSWorkspace.sharedWorkspace.notificationCenter addObserver:me selector:@selector(again) name:NSWorkspaceDidWakeNotification object:nil];
  door_open(); permit(); MAIN([me ear]; [me mind]; if (by_person) { [me listen]; [me greet]; }) [a run]; } return 0; }

// The icon is drawn, not shipped: a dark rounded square with two arrows, in every size macOS asks for.
static CGImageRef logo(int size) {
  CGColorSpaceRef rgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB); CGContextRef c = CGBitmapContextCreate(0, size, size, 8, 0, rgb, (CGBitmapInfo)kCGImageAlphaPremultipliedLast); CGColorSpaceRelease(rgb); if (!c) return 0;
    CGContextTranslateCTM(c, 0, size); CGContextScaleCTM(c, size / 1024.0, -size / 1024.0);
    CGPathRef box = CGPathCreateWithRoundedRect(CGRectMake(100, 100, 824, 824), 185, 185, 0);
    CGContextSaveGState(c); CGContextAddPath(c, box); CGContextClip(c); CGPathRelease(box);
double row = 1024.0 / size;      // row by row: macOS adds noise to its own gradients, and noise is 20 times the file
    for (int y = 0; y < size; y++) { double t = (y * row - 100) / 824; t = t < 0 ? 0 : t > 1 ? 1 : t; CGContextSetRGBFillColor(c, round(54 - 37 * t) / 255, round(56 - 37 * t) / 255, round(64 - 42 * t) / 255, 1); CGContextFillRect(c, CGRectMake(0, y * row, 1024, row)); }
    CGContextRestoreGState(c);
    for (int k = 0; k < 2; k++) {
      CGFloat y = 324 + 180 * k; CGPoint arrow[] = {{512, y}, {743, y + 249}, {512, y + 130}, {281, y + 249}};
      if (k) CGContextSetRGBFillColor(c, 140 / 255.0, 36 / 255.0, 31 / 255.0, 1); else CGContextSetRGBFillColor(c, 242 / 255.0, 115 / 255.0, 41 / 255.0, 1);
      CGContextAddLines(c, arrow, 4); CGContextFillPath(c);
    }
  CGImageRef image = CGBitmapContextCreateImage(c); CGContextRelease(c); return image;
}
int icon_write(const char *path) { @autoreleasepool {
  static const struct { char type[5]; int size; } kinds[] = {{"ic11", 32}, {"ic12", 64}, {"ic07", 128}, {"ic08", 256}, {"ic09", 512}};
  NSMutableData *all = [NSMutableData dataWithBytes:"icns\0\0\0\0" length:8]; uint32_t n;
  for (int i = 0; i < 5; i++) {
    CGImageRef image = logo(kinds[i].size); if (!image) continue;
    NSData *png = [[[NSBitmapImageRep alloc] initWithCGImage:image] representationUsingType:NSBitmapImageFileTypePNG properties:@{}]; CGImageRelease(image);
    n = htonl((uint32_t)png.length + 8); [all appendBytes:kinds[i].type length:4]; [all appendBytes:&n length:4]; [all appendData:png];
  }
  n = htonl((uint32_t)all.length); [all replaceBytesInRange:NSMakeRange(4, 4) withBytes:&n];
  return [all writeToFile:@(path) atomically:YES] ? 0 : 1;
} }

// ---- what the hands in mac.c need from Cocoa
int screen_room(double x, double y, int next, double *b) { @autoreleasepool {      // measured from the top left, the way windows are
  NSArray<NSScreen *> *all = NSScreen.screens; if (!all.count) return 0; double top = NSMaxY(all[0].frame); NSUInteger at = 0; for (NSUInteger i = 0; i < all.count; i++) if (NSPointInRect(NSMakePoint(x, top - y), all[i].frame)) at = i;
  if (next) { if (all.count < 2) return 0; at = (at + 1) % all.count; } NSRect f = all[at].visibleFrame; b[0] = NSMinX(f); b[1] = top - NSMaxY(f); b[2] = NSWidth(f); b[3] = NSHeight(f); return 1;
} }
int media_key(int key) { @autoreleasepool { for (int up = 0; up < 2; up++) { NSEvent *e = [NSEvent otherEventWithType:NSEventTypeSystemDefined location:NSZeroPoint modifierFlags:(up ? 0xb00 : 0xa00) timestamp:0 windowNumber:0 context:nil subtype:8 data1:(key << 16) | ((up ? 0xb : 0xa) << 8) data2:-1]; if (!e.CGEvent) return 0; CGEventPost(kCGHIDEventTap, e.CGEvent); usleep(20000); } return 1; } }
int sound(const char *what) {
  if (!strcasecmp(what, "up")) return media_key(0); if (!strcasecmp(what, "down")) return media_key(1);
  AudioDeviceID d = 0; UInt32 n = sizeof d, on = !strcasecmp(what, "mute"); AudioObjectPropertyAddress a = {kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0}; if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &n, &d) || !d) return 0;
  if (on || !strcasecmp(what, "unmute")) { a = (AudioObjectPropertyAddress){kAudioDevicePropertyMute, kAudioDevicePropertyScopeOutput, 0}; return !AudioObjectSetPropertyData(d, &a, 0, 0, sizeof on, &on); }
  char *e; Float32 v = strtof(what, &e) / 100; if (e == what || v < 0 || v > 1) return 0; a = (AudioObjectPropertyAddress){kAudioHardwareServiceDeviceProperty_VirtualMainVolume, kAudioDevicePropertyScopeOutput, 0}; return !AudioObjectSetPropertyData(d, &a, 0, 0, sizeof v, &v);
}
long clip_text(char *o, size_t n) { @autoreleasepool { *o = 0; NSPasteboard *p = NSPasteboard.generalPasteboard; if ([p.types containsObject:@"org.nspasteboard.ConcealedType"]) return -1; const char *s = [p stringForType:NSPasteboardTypeString].UTF8String; snprintf(o, n, "%s", s ? s : ""); return (long)strlen(o); } }
int clip_file(const char *path) { @autoreleasepool { NSPasteboard *p = NSPasteboard.generalPasteboard; [p clearContents]; return [p writeObjects:@[[NSURL fileURLWithPath:@(path)]]]; } }
int file_trash(const char *path) { @autoreleasepool { return [NSFileManager.defaultManager trashItemAtURL:[NSURL fileURLWithPath:@(path)] resultingItemURL:nil error:nil]; } }

@interface FHPoint : NSView @property NSRect ring; @property NSString *note; @end
@implementation FHPoint
- (void)drawRect:(NSRect)d {
  NSColor *c = [NSColor colorWithSRGBRed:.95 green:.45 blue:.16 alpha:1]; NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:self.ring xRadius:9 yRadius:9]; p.lineWidth = 4; [c setStroke]; [p stroke]; if (!self.note.length) return;
  NSDictionary *f = @{NSFontAttributeName: [NSFont systemFontOfSize:15 weight:NSFontWeightSemibold], NSForegroundColorAttributeName: NSColor.whiteColor}; NSRect t = [self.note boundingRectWithSize:NSMakeSize(300, 400) options:NSStringDrawingUsesLineFragmentOrigin attributes:f];
  CGFloat w = ceil(NSWidth(t)) + 24, h = ceil(NSHeight(t)) + 16, x = MIN(MAX(NSMinX(self.ring), 8), NSWidth(self.bounds) - w - 8), y = NSMinY(self.ring) - h - 10; if (y < 8) y = NSMaxY(self.ring) + 10; NSRect b = NSMakeRect(x, y, w, h);
  [[NSColor colorWithSRGBRed:.1 green:.11 blue:.13 alpha:.95] setFill]; [[NSBezierPath bezierPathWithRoundedRect:b xRadius:10 yRadius:10] fill]; [self.note drawWithRect:NSInsetRect(b, 12, 8) options:NSStringDrawingUsesLineFragmentOrigin attributes:f];
}
@end
void point_at(double x, double y, double w, double h, const char *note) { @autoreleasepool { NSString *s = @(note) ?: @""; dispatch_async(dispatch_get_main_queue(), ^{
  double top = NSMaxY(NSScreen.screens[0].frame); NSRect r = NSMakeRect(x, top - y - h, w, h); NSScreen *on = NSScreen.screens[0]; for (NSScreen *q in NSScreen.screens) if (NSPointInRect(NSMakePoint(NSMidX(r), NSMidY(r)), q.frame)) on = q;
  static NSWindow *win; static int turn; int mine = ++turn; [win orderOut:nil]; win = [[NSWindow alloc] initWithContentRect:on.frame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO]; win.releasedWhenClosed = NO; win.opaque = NO; win.backgroundColor = NSColor.clearColor; win.ignoresMouseEvents = YES; win.level = NSStatusWindowLevel; win.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
  FHPoint *v = [FHPoint new]; v.ring = NSInsetRect(NSOffsetRect(r, -NSMinX(on.frame), -NSMinY(on.frame)), -6, -6); v.note = s; win.contentView = v; [win orderFrontRegardless];
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 9 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ if (mine == turn) { [win orderOut:nil]; win = nil; } });
}); } }
