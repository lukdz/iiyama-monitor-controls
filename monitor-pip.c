// Set PiP/PbP on an iiyama HB2701UHSNP-B1 (PL2701U) from an Apple Silicon Mac.
// Build and usage: see README.md next to this file.
//
// Only sends the two DDC/CI codes tested on this model, with menu values:
//   E2  mode: 0 off, 1 PiP, 2 PbP
//   80  low byte size: 0 small, 1 middle, 2 large
//       high byte position: 0 top-right, 1 bottom-right, 2 top-left, 3 bottom-left
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Private IOKit functions, also used by m1ddc.
typedef CFTypeRef IOAVServiceRef;
extern IOAVServiceRef IOAVServiceCreateWithService(CFAllocatorRef, io_service_t);
extern IOReturn IOAVServiceCopyEDID(IOAVServiceRef, CFDataRef *);
extern IOReturn IOAVServiceReadI2C(IOAVServiceRef, uint32_t, uint32_t, void *, uint32_t);
extern IOReturn IOAVServiceWriteI2C(IOAVServiceRef, uint32_t, uint32_t, void *, uint32_t);

enum { CHIP = 0x37, HOST = 0x51, MODE = 0xE2, LAYOUT = 0x80 };
enum { VENDOR = 0x26CD, PRODUCT = 0x66BE }; // IVM PL2701U

static const char *MODES[] = {"off", "pip", "pbp"};
static const char *SIZES[] = {"small", "middle", "large"};
static const char *POSITIONS[] = {"top-right", "bottom-right", "top-left", "bottom-left"};

static int lookup(const char *s, const char **names, int n) {
  for (int i = 0; i < n; i++) if (!strcmp(s, names[i])) return i;
  return -1;
}

// Match only the external PL2701U model, using the EDID vendor and product.
static IOAVServiceRef CF_RETURNS_RETAINED open_monitor(io_service_t sv) {
  CFTypeRef loc = IORegistryEntryCreateCFProperty(sv, CFSTR("Location"), NULL, 0);
  int external = loc && CFEqual(loc, CFSTR("External"));
  if (loc) CFRelease(loc);
  if (!external) return NULL;

  IOAVServiceRef s = IOAVServiceCreateWithService(NULL, sv);
  if (!s) return NULL;
  CFDataRef edid = NULL;
  int match = 0;
  if (!IOAVServiceCopyEDID(s, &edid) && edid && CFDataGetLength(edid) >= 128) {
    const uint8_t *b = CFDataGetBytePtr(edid);
    match = (b[8] << 8 | b[9]) == VENDOR && (b[10] | b[11] << 8) == PRODUCT;
  }
  if (edid) CFRelease(edid);
  if (!match) { CFRelease(s); return NULL; }
  return s;
}

// Returns the 16-bit current value, or -1. Rejects replies for another code.
static int get_vcp(IOAVServiceRef s, uint8_t code) {
  for (int attempt = 0; attempt < 8; attempt++, usleep(80000)) {
    uint8_t q[4] = {0x82, 0x01, code, 0}, r[12] = {0}, sum = 0x50;
    q[3] = 0x6E ^ HOST ^ q[0] ^ q[1] ^ q[2];
    if (IOAVServiceWriteI2C(s, CHIP, HOST, q, sizeof q)) continue;
    usleep(70000);
    if (IOAVServiceReadI2C(s, CHIP, HOST, r, sizeof r)) continue;
    for (int i = 0; i < 10; i++) sum ^= r[i];
    if (r[0] == 0x6E && r[1] == 0x88 && r[2] == 0x02 && r[3] == 0 && r[4] == code && r[10] == sum)
      return r[8] << 8 | r[9];
  }
  return -1;
}

static int set_vcp(IOAVServiceRef s, uint8_t code, int value) {
  uint8_t p[6] = {0x84, 0x03, code, value >> 8, value & 0xFF, 0};
  p[5] = 0x6E ^ HOST ^ p[0] ^ p[1] ^ p[2] ^ p[3] ^ p[4];
  return IOAVServiceWriteI2C(s, CHIP, HOST, p, sizeof p) ? -1 : 0;
}

static int valid_layout(int layout) {
  return layout >= 0 && (layout & 0xFF) <= 2 && (layout >> 8) <= 3;
}

static int status(IOAVServiceRef s) {
  int mode = get_vcp(s, MODE), layout = get_vcp(s, LAYOUT);
  if (mode < 0 || mode > 2 || !valid_layout(layout)) {
    puts("cannot read mode or layout");
    return 1;
  }
  printf("mode %s, size %s, position %s\n",
         MODES[mode], SIZES[layout & 0xFF], POSITIONS[layout >> 8]);
  return 0;
}

// PbP can reconnect the display with a different EDID. Follow the same
// I/O Registry path for readback, even if the enumeration order changes.
static IOAVServiceRef CF_RETURNS_RETAINED reopen_monitor(const char *path) {
  io_service_t sv = IORegistryEntryFromPath(kIOMainPortDefault, path);
  if (!sv) return NULL;
  IOAVServiceRef s = open_monitor(sv);
  IOObjectRelease(sv);
  return s;
}

// A NULL output pointer lists all matches. Number zero requires a unique match.
static int scan(int number, IOAVServiceRef *out, io_string_t path) {
  io_iterator_t it;
  if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("DCPAVServiceProxy"), &it)) {
    fputs("cannot enumerate displays\n", stderr);
    return 1;
  }

  int count = 0, failed = 0;
  IOAVServiceRef selected = NULL;
  for (io_service_t sv; (sv = IOIteratorNext(it)); IOObjectRelease(sv)) {
    IOAVServiceRef s = open_monitor(sv);
    if (!s) continue;
    count++;
    if (!out) {
      printf("%d  PL2701U  ", count);
      failed |= status(s);
    } else if (count == (number ? number : 1)) {
      if (!IORegistryEntryGetPath(sv, kIOServicePlane, path)) {
        selected = s;
        continue;
      }
    }
    CFRelease(s);
  }
  IOObjectRelease(it);
  if (!count || number > count) {
    fputs("no matching PL2701U found\n", stderr);
    return 1;
  }
  if (!out) return failed;
  if (!number && count > 1) {
    if (selected) CFRelease(selected);
    fputs("multiple monitors found, use list and --display N\n", stderr);
    return 1;
  }
  if (!selected) {
    fputs("cannot determine display path\n", stderr);
    return 1;
  }
  *out = selected;
  return 0;
}

static int usage(FILE *out) {
  fputs("usage: monitor-pip list\n"
        "       monitor-pip [--display N] status | off | pip | pbp\n"
        "       monitor-pip [--display N] size small|middle|large\n"
        "       monitor-pip [--display N] position top-right|bottom-right|top-left|bottom-left\n"
        "Use --display N when more than one PL2701U is connected.\n", out);
  return out == stdout ? 0 : 2;
}

int main(int argc, char **argv) {
  io_string_t path = {0};
  if (argc == 2 && !strcmp(argv[1], "--help")) return usage(stdout);
  if (argc == 2 && !strcmp(argv[1], "list")) return scan(0, NULL, path);
  int number = 0, a = 1;
  if (argc > 2 && !strcmp(argv[1], "--display")) {
    char *end;
    long n = strtol(argv[2], &end, 10);
    if (*end || n <= 0 || n > INT_MAX) return usage(stderr);
    number = (int)n;
    a = 3;
  }
  int left = argc - a, mode = -1, size = -1, position = -1;
  if (left == 1 && strcmp(argv[a], "status")) {
    if ((mode = lookup(argv[a], MODES, 3)) < 0) return usage(stderr);
  } else if (left == 2) {
    if (!strcmp(argv[a], "size")) size = lookup(argv[a + 1], SIZES, 3);
    else if (!strcmp(argv[a], "position")) position = lookup(argv[a + 1], POSITIONS, 4);
    if (size < 0 && position < 0) return usage(stderr);
  } else if (left != 1) return usage(stderr);

  IOAVServiceRef s;
  if (scan(number, &s, path)) return 1;

  int code = MODE, value = mode;
  if (size >= 0 || position >= 0) {
    int now = get_vcp(s, LAYOUT);
    if (!valid_layout(now)) {
      CFRelease(s);
      fputs("cannot read a valid layout\n", stderr);
      return 1;
    }
    code = LAYOUT;
    value = size >= 0 ? (now & 0xFF00) | size : position << 8 | (now & 0xFF);
  }
  if (value >= 0) {
    int failed = set_vcp(s, code, value);
    CFRelease(s);
    if (failed) { fputs("write failed\n", stderr); return 1; }
    s = NULL;
    for (int i = 0; i < 6; i++) {
      sleep(1);
      s = reopen_monitor(path);
      if (!s) continue;
      if (get_vcp(s, code) == value) break;
      CFRelease(s);
      s = NULL;
    }
    if (!s) {
      fputs("change unconfirmed, check the screen and run list again\n", stderr);
      return 1;
    }
  }

  int result = status(s);
  CFRelease(s);
  return result;
}
