// pin_screen - the stage framebuffer and its presentation (see pin_screen.hpp).
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "pin_screen.hpp"
#include <cstdlib>
#include <cstring>
#include <pinstant/pin.h>

namespace PinScreen {
static struct pin_fb fb;
static bool ready;
static bool presented;
static int screenW = 1920, screenH = 1080;
static int dstX, dstY, dstW, dstH;
static PinCanvas::Target tgt;

// The stage is drawn in ordinary (cached) memory and copied to the scanout
// buffer once a frame. The scanout buffers may be uncached, and blending
// reads every pixel back: on the Pi that made drawing 40 times slower.
static uint32_t *back;

// frame timing, logged every 30 seconds: drawing, the commit, and everything else
static uint64_t profStart, profDraw, profCommit, profWindow;
static unsigned profFrames;
static bool noWait;      // the kernel takes PIN_COMMIT_NOWAIT: hand the frame over and go on
static bool pending;     // a NOWAIT frame may not be on screen yet: the other buffer is still shown

// Before drawing into the back buffer: it is the one on screen until the
// last NOWAIT frame has reached the screen.
static void waitShown() {
    if (!pending) return;
    while (pin_abi()->display_commit(nullptr, 0, PIN_COMMIT_POLL) == PIN_E_AGAIN) pin_sleep_us(500);
    pending = false;
}

void frameStart() {
    if (!back) waitShown();
    profStart = pin_time_us();
}


static void bindTarget() {
    tgt.px = back ? back : fb.pixels;
    tgt.w = fb.width;
    tgt.h = fb.height;
    tgt.pitch = back ? fb.width : fb.pitch;
    tgt.hasAlpha = false;
    tgt.resetClip();
}

bool init(int w, int h) {
    if (ready) return true;
    if (pin_fb_init(&fb, w, h) < 0) return false;
    pin_screen_size(&screenW, &screenH);
    if (screenW <= 0 || screenH <= 0) { screenW = 1920; screenH = 1080; }
    // fill the height, keep the stage's aspect ratio, centre horizontally
    dstH = screenH;
    dstW = (int)((long long)screenH * w / h);
    if (dstW > screenW) { dstW = screenW; dstH = (int)((long long)screenW * h / w); }
    dstX = (screenW - dstW) / 2;
    dstY = (screenH - dstH) / 2;
    struct pin_display_info di = {};
    if (pin_abi()->display_info && pin_abi()->display_info(&di) == 0)
        noWait = (di.commit_flags & (PIN_COMMIT_NOWAIT | PIN_COMMIT_POLL)) == (PIN_COMMIT_NOWAIT | PIN_COMMIT_POLL);
    pin_log("scratch: stage %dx%d, %s buffers, commit %s", w, h, (fb.bo[0].flags & PIN_BO_CACHED) ? "cached" : "uncached",
            noWait ? "without waiting" : "waits for the vblank");
    back = (uint32_t *)std::malloc((size_t)w * h * 4);
    ready = true;
    bindTarget();
    return true;
}

void shutdown() {
    if (ready) pin_fb_free(&fb);
    std::free(back);
    back = nullptr;
    ready = false;
}

PinCanvas::Target &target() { return tgt; }
int width() { return fb.width; }
int height() { return fb.height; }

void present() {
    if (!ready) return;
    const uint64_t t0 = pin_time_us();
    if (profStart) profDraw += t0 - profStart;
    profStart = 0;
    struct pin_bo *b = &fb.bo[fb.cur];
    waitShown(); // the buffer we copy into may still be on screen
    if (back)
        for (int y = 0; y < fb.height; y++)
            std::memcpy(fb.pixels + (size_t)y * fb.pitch, back + (size_t)y * fb.width, (size_t)fb.width * 4);
    if (b->flags & PIN_BO_CACHED) pin_cache_clean(b->map, (size_t)b->size);
    struct pin_plane pl = {};
    pl.bo_handle = b->handle;
    pl.format = PIN_FMT_XRGB8888;
    pl.pitch = fb.pitch * 4;
    pl.src_w = fb.width;
    pl.src_h = fb.height;
    pl.dst_x = dstX; pl.dst_y = dstY; pl.dst_w = dstW; pl.dst_h = dstH;
    pl.alpha = 255;
    pl.filter = PIN_FILTER_SMOOTH;
    waitShown();
    if (noWait) {
        // the kernel shows it at the next vblank; the buffer it replaces stays
        // on screen until then, so the next frame's drawing waits (waitShown)
        pin_abi()->display_commit(&pl, 1, PIN_COMMIT_NOWAIT);
        pending = true;
    } else {
        pin_abi()->display_commit(&pl, 1, PIN_COMMIT_WAIT);
    }
    fb.cur ^= 1;
    fb.pixels = (uint32_t *)fb.bo[fb.cur].map;
    bindTarget();
    presented = true;
    const uint64_t t1 = pin_time_us();
    profCommit += t1 - t0;
    profFrames++;
    if (!profWindow) profWindow = t1;
    if (t1 - profWindow >= 30000000) {
        const double n = profFrames ? profFrames : 1;
        pin_log("scratch: %.1f fps, draw %.2f ms, commit %.2f ms, rest %.2f ms (%dx%d)",
                profFrames * 1e6 / (double)(t1 - profWindow), profDraw / n / 1000.0, profCommit / n / 1000.0,
                ((t1 - profWindow) - profDraw - profCommit) / n / 1000.0, fb.width, fb.height);
        profFrames = 0; profDraw = profCommit = 0; profWindow = t1;
    }
}

bool presentedSinceLastCheck() {
    bool p = presented;
    presented = false;
    return p;
}

bool screenToStage(int sx, int sy, int &x, int &y) {
    if (!ready || dstW <= 0 || dstH <= 0) return false;
    x = (int)((long long)(sx - dstX) * fb.width / dstW);
    y = (int)((long long)(sy - dstY) * fb.height / dstH);
    return x >= 0 && y >= 0 && x < fb.width && y < fb.height;
}
} // namespace PinScreen
