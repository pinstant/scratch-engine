// Host (Linux PC) stand-in for the parts of the Pinstant SDK the engine uses, so
// the engine can be built natively and run against a test project with no
// console: frames are written as PPM images, audio is measured, input comes from
// a script. Test tool only; not part of the package.
//
// Run from a directory holding "romfs/" (the engine files), "game:<project>.sb3"
// and "save:/". Environment:
//   HOST_CONTENT  project file name (default test.sb3)
//   HOST_FRAMES   presents before quitting (default 300)
//   HOST_DUMP     comma-separated present numbers to save as frame-N.ppm
//   HOST_INPUT    ';'-separated events "from-to:key:HID", "from-to:pad:BUTTON",
//                 "from-to:mouse:X,Y" (1920x1080 space, button held)
// SPDX-License-Identifier: LGPL-3.0-or-later
#include <pinstant/pin.h>
#include <pinstant/pin_engine.h>
#include <pinstant/pin_pointer.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>

extern "C" int ramfs_add(const char *, void *, size_t) { return 0; } // romfs/ is on disk here

static long presents;
static long maxPresents = 300;
static std::set<long> dumps;
struct Ev { long from, to; std::string kind; int a, b; };
static std::vector<Ev> events;
static long audioFrames, audioLoud;
static double audioPeak;

static void (*hostLog)(int, const char *, size_t);
static void logImpl(int, const char *m, size_t n) { fwrite(m, 1, n, stderr); }

static bool active(const char *kind, int a, int *x = nullptr, int *y = nullptr) {
    for (const Ev &e : events)
        if (presents >= e.from && presents <= e.to && e.kind == kind && (a < 0 || e.a == a)) {
            if (x) *x = e.a;
            if (y) *y = e.b;
            return true;
        }
    return false;
}

// ---------------------------------------------------------------- ABI table
static union {
    struct pin_abi s;
    char raw[16 + 8 * 256];
} abiTable;
const struct pin_abi *__pin_abi = &abiTable.s;
const struct pin_boot *pin_boot_info(void) { return nullptr; } // no native UI on the host

static std::vector<std::pair<uint32_t, uint32_t *>> bos; // handle -> pixels

static void dumpFrame(const uint32_t *px, int w, int h, int pitchBytes) {
    char name[64];
    snprintf(name, sizeof name, "frame-%ld.ppm", presents);
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) {
        const uint32_t *row = (const uint32_t *)((const char *)px + (size_t)y * pitchBytes);
        for (int x = 0; x < w; x++) {
            unsigned char c[3] = {(unsigned char)(row[x] >> 16), (unsigned char)(row[x] >> 8), (unsigned char)row[x]};
            fwrite(c, 1, 3, f);
        }
    }
    fclose(f);
    fprintf(stderr, "host: wrote %s\n", name);
}

static int displayCommit(const struct pin_plane *pl, uint32_t n, uint32_t) {
    presents++;
    if (n && dumps.count(presents))
        for (auto &b : bos)
            if (b.first == pl->bo_handle) dumpFrame(b.second, pl->src_w, pl->src_h, pl->pitch);
    usleep(16000);
    return 0;
}

static int audioOpen(struct pin_audio_config *) { return 0; }
static long long audioClipped;
static int audioWrite(const void *frames, uint32_t count) {
    const int16_t *s = (const int16_t *)frames;
    for (uint32_t i = 0; i < count * 2; i++) {
        int v = std::abs((int)s[i]);
        if (v > 256) audioLoud++;
        if (v >= 32767) audioClipped++;
        if (v > audioPeak) audioPeak = v;
    }
    audioFrames += count;
    return (int)count;
}
static int audioQueued(void) { return 0; }
static int audioClose(void) { return 0; }

static int ptrShow(uint32_t) { return 0; }
static int ptrSetPos(int32_t, int32_t) { return 0; }
static int ptrGet(struct pin_pointer_state *ps) {
    memset(ps, 0, sizeof *ps);
    int x = 960, y = 540;
    if (active("mouse", -1, &x, &y)) ps->buttons = 1;
    ps->x = x;
    ps->y = y;
    ps->visible = 1;
    return 0;
}

// ---------------------------------------------------------------- libpin
extern "C" {
void (*pin_input_event_hook)(const struct pin_event *ev);

void pin_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}
void pin_panic(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("PANIC: ", stderr);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(2);
}
uint64_t pin_time_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + ts.tv_nsec / 1000;
}
void pin_sleep_us(uint64_t us) { usleep((useconds_t)us); }
void pin_cache_clean(const void *, size_t) {}
void pin_screen_size(int *w, int *h) { *w = 1920; *h = 1080; }

int pin_fb_init(struct pin_fb *fb, int w, int h) {
    memset(fb, 0, sizeof *fb);
    fb->width = w;
    fb->height = h;
    fb->pitch = w;
    for (int i = 0; i < 2; i++) {
        fb->bo[i].handle = (uint32_t)(bos.size() + 1);
        fb->bo[i].size = (uint64_t)w * h * 4;
        fb->bo[i].map = calloc((size_t)w * h, 4);
        bos.push_back({fb->bo[i].handle, (uint32_t *)fb->bo[i].map});
    }
    fb->pixels = (uint32_t *)fb->bo[0].map;
    return 0;
}
void pin_fb_free(struct pin_fb *) {}
void pin_fb_present(struct pin_fb *fb) {
    struct pin_plane pl = {};
    pl.bo_handle = fb->bo[fb->cur].handle;
    pl.src_w = fb->width;
    pl.src_h = fb->height;
    pl.pitch = fb->pitch * 4;
    displayCommit(&pl, 1, 0);
    fb->cur ^= 1;
    fb->pixels = (uint32_t *)fb->bo[fb->cur].map;
}
void pin_fb_clear(struct pin_fb *fb, uint32_t c) {
    for (int i = 0; i < fb->pitch * fb->height; i++) fb->pixels[i] = c;
}
int pin_fb_text(struct pin_fb *, int, int, int, uint32_t, const char *t) {
    fprintf(stderr, "host: text '%s'\n", t);
    return 0;
}

int pin_quit_requested(void) { return presents >= maxPresents; }
int pin_paused(void) { return 0; }
void pin_input_update(void) {}
int pin_key_down(int hid) { return active("key", hid); }
int pin_key_pressed(int) { return 0; }
int pin_pad_connected(int slot) { return slot == 0; }
int pin_pad_down(int slot, int b) { return slot == 0 && active("pad", b); }
int pin_pad_pressed(int, int) { return 0; }
int pin_pad_axis(int, int) { return 0; }

static std::string content;
const char *pin_engine_content(int i) { return i == 0 ? content.c_str() : nullptr; }
void *pin_engine_data_load(const char *path, size_t *len) {
    std::string p = std::string("romfs/") + path;
    FILE *f = fopen(p.c_str(), "rb");
    if (!f) return nullptr;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *d = malloc(n + 1);
    if (fread(d, 1, n, f) != (size_t)n) n = 0;
    fclose(f);
    if (len) *len = n;
    return d;
}
int pin_engine_setting_get(const char *k, char *o, size_t n) {
    const char *q = getenv("HOST_QUALITY");
    if (q && !strcmp(k, "quality")) { snprintf(o, n, "%s", q); return (int)strlen(o); }
    return 0;
}
int pin_engine_setting_int(const char *, int def) { return def; }
int pin_engine_setting_bool(const char *k, int def) { return !strcmp(k, "stick_cursor") && getenv("HOST_STICK") ? 1 : def; }
int pin_engine_settings_changed(void) { return 0; }

int pin_main(int argc, char **argv);
}

int main(int argc, char **argv) {
    abiTable.s.size = sizeof abiTable.raw;
    abiTable.s.sys_log = logImpl;
    abiTable.s.display_commit = displayCommit;
    abiTable.s.audio_open = audioOpen;
    abiTable.s.audio_write = audioWrite;
    abiTable.s.audio_queued = audioQueued;
    abiTable.s.audio_close = audioClose;
    void **entries = (void **)(abiTable.raw + 16);
    entries[PIN_POINTER_IX_SHOW] = (void *)ptrShow;
    entries[PIN_POINTER_IX_SET_POS] = (void *)ptrSetPos;
    entries[PIN_POINTER_IX_GET] = (void *)ptrGet;

    content = getenv("HOST_CONTENT") ? getenv("HOST_CONTENT") : "test.sb3";
    if (getenv("HOST_FRAMES")) maxPresents = atol(getenv("HOST_FRAMES"));
    if (const char *d = getenv("HOST_DUMP")) {
        std::string s = d;
        size_t p = 0;
        while (p < s.size()) {
            dumps.insert(atol(s.c_str() + p));
            p = s.find(',', p);
            if (p == std::string::npos) break;
            p++;
        }
    }
    if (const char *in = getenv("HOST_INPUT")) {
        std::string s = in;
        size_t p = 0;
        while (p < s.size()) {
            size_t e = s.find(';', p);
            std::string item = s.substr(p, e == std::string::npos ? std::string::npos : e - p);
            Ev ev{};
            char kind[16] = {};
            int a = 0, b = 0;
            if (sscanf(item.c_str(), "%ld-%ld:%15[a-z]:%i,%i", &ev.from, &ev.to, kind, &a, &b) >= 4) {
                ev.kind = kind;
                ev.a = a;
                ev.b = b;
                events.push_back(ev);
            }
            if (e == std::string::npos) break;
            p = e + 1;
        }
    }
    int r = pin_main(argc, argv);
    fprintf(stderr, "host: exit %d after %ld presents; audio %ld frames, %ld loud samples, %lld clipped, peak %.0f\n", r, presents,
            audioFrames, audioLoud, audioClipped, audioPeak);
    return r;
}
