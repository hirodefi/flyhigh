// Only the pieces of macOS we use, declared by hand. This is why it builds anywhere, with no Apple toolkit installed.
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef const void *CFTypeRef, *CFStringRef, *CFArrayRef, *CFDictionaryRef, *AXUIElementRef, *AXValueRef, *CFBooleanRef; typedef void *CGEventRef, *CGEventSourceRef;
typedef long CFIndex; typedef unsigned long CFTypeID; typedef int32_t AXError; typedef struct { double x, y; } CGPoint; typedef struct { double w, h; } CGSize; typedef struct { CGPoint o; CGSize s; } CGRect;
extern CFBooleanRef kCFBooleanTrue, kCFBooleanFalse; extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[], kCFTypeArrayCallBacks[];
CFTypeRef CFRetain(CFTypeRef); void CFRelease(CFTypeRef); CFTypeID CFGetTypeID(CFTypeRef);
CFStringRef CFStringCreateWithCString(CFTypeRef, const char *, uint32_t); unsigned char CFStringGetCString(CFStringRef, char *, CFIndex, uint32_t); CFIndex CFStringGetLength(CFStringRef);
CFTypeID CFStringGetTypeID(void), CFArrayGetTypeID(void), CFBooleanGetTypeID(void), CFNumberGetTypeID(void); unsigned char CFBooleanGetValue(CFBooleanRef);
CFIndex CFArrayGetCount(CFArrayRef); const void *CFArrayGetValueAtIndex(CFArrayRef, CFIndex); CFArrayRef CFArrayCreate(CFTypeRef, const void **, CFIndex, const void *);
const void *CFDictionaryGetValue(CFDictionaryRef, const void *); CFDictionaryRef CFDictionaryCreate(CFTypeRef, const void **, const void **, CFIndex, const void *, const void *);
unsigned char CFNumberGetValue(CFTypeRef, CFIndex, void *); CFTypeRef CFNumberCreate(CFTypeRef, CFIndex, const void *);
int32_t CFUserNotificationDisplayAlert(double, unsigned long, CFTypeRef, CFTypeRef, CFTypeRef, CFStringRef, CFStringRef, CFStringRef, CFStringRef, CFStringRef, unsigned long *);
// Accessibility
AXUIElementRef AXUIElementCreateSystemWide(void), AXUIElementCreateApplication(int); int32_t AXUIElementCopyElementAtPosition(AXUIElementRef, float, float, AXUIElementRef *); AXError AXUIElementCopyAttributeValue(AXUIElementRef, CFStringRef, CFTypeRef *);
AXError AXUIElementCopyMultipleAttributeValues(AXUIElementRef, CFArrayRef, uint32_t, CFArrayRef *); AXError AXUIElementSetAttributeValue(AXUIElementRef, CFStringRef, CFTypeRef);
AXError AXUIElementPerformAction(AXUIElementRef, CFStringRef); AXError AXUIElementCopyActionNames(AXUIElementRef, CFArrayRef *); AXError AXUIElementGetPid(AXUIElementRef, int *); AXError AXUIElementSetMessagingTimeout(AXUIElementRef, float);
CFTypeID AXUIElementGetTypeID(void), AXValueGetTypeID(void); unsigned char AXValueGetValue(AXValueRef, uint32_t, void *); unsigned char AXIsProcessTrustedWithOptions(CFDictionaryRef); unsigned char AXIsProcessTrusted(void);
// Input
CGEventRef CGEventCreate(CGEventSourceRef), CGEventCreateKeyboardEvent(CGEventSourceRef, uint16_t, bool), CGEventCreateMouseEvent(CGEventSourceRef, uint32_t, CGPoint, uint32_t), CGEventCreateScrollWheelEvent(CGEventSourceRef, uint32_t, uint32_t, int32_t, ...);
void CGEventKeyboardSetUnicodeString(CGEventRef, unsigned long, const uint16_t *), CGEventSetFlags(CGEventRef, uint64_t), CGEventPost(uint32_t, CGEventRef); CGPoint CGEventGetLocation(CGEventRef); bool CGEventSourceKeyState(int32_t, uint16_t);
CFArrayRef CGWindowListCopyWindowInfo(uint32_t, uint32_t); extern const CFStringRef kCGWindowLayer, kCGWindowOwnerPID;
unsigned int CGMainDisplayID(void); CGRect CGDisplayBounds(unsigned int);
CFStringRef LSCopyDefaultHandlerForURLScheme(CFStringRef); int CFStringCompare(CFStringRef, CFStringRef, unsigned long);
CFTypeRef AXValueCreate(uint32_t, const void *); void CGEventSetIntegerValueField(CGEventRef, uint32_t, int64_t), CGEventSetLocation(CGEventRef, CGPoint);
// Voice: the Mac's own on-device speech. Only the names we send are declared.
typedef void *dispatch_semaphore_t; typedef uint64_t dispatch_time_t; dispatch_semaphore_t dispatch_semaphore_create(long); dispatch_time_t dispatch_time(dispatch_time_t, int64_t); long dispatch_semaphore_wait(dispatch_semaphore_t, dispatch_time_t); long dispatch_semaphore_signal(dispatch_semaphore_t);
// Hot key
typedef struct { uint32_t sig, id; } HotID; typedef struct { uint32_t cls, kind; } EvType; typedef int32_t (*EvFn)(void *, void *, void *);
void *GetApplicationEventTarget(void); int32_t InstallEventHandler(void *, EvFn, unsigned long, const EvType *, void *, void **); int32_t RegisterEventHotKey(uint32_t, uint32_t, HotID, void *, uint32_t, void **);
// Cocoa
typedef struct objc *id, *Class, *SEL; id objc_getClass(const char *); SEL sel_registerName(const char *); Class objc_allocateClassPair(Class, const char *, size_t); void objc_registerClassPair(Class); signed char class_addMethod(Class, SEL, void *, const char *);
void *objc_autoreleasePoolPush(void); void objc_autoreleasePoolPop(void *); signed char NSApplicationLoad(void);
typedef struct { int x; } dq; extern dq _dispatch_main_q; void dispatch_async_f(void *, void *, void (*)(void *));
// Curl, already on every Mac
void *curl_easy_init(void); int curl_easy_setopt(void *, int, ...), curl_easy_perform(void *), curl_easy_getinfo(void *, int, ...); void curl_easy_reset(void *); void *curl_slist_append(void *, const char *); void curl_slist_free_all(void *); const char *curl_easy_strerror(int);
