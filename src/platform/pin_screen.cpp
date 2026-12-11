// pin_screen - the stage framebuffer and its presentation (see pin_screen.hpp).
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "pin_screen.hpp"
#include <pinstant/pin.h>

namespace PinScreen {
static struct pin_fb fb;
static bool ready;
static bool presented;
static int screenW = 1920, screenH = 1080;
static int dstX, dstY, dstW, dstH;
static PinCanvas::Target tgt;

static void bindTarget() {
    tgt.px = fb.pixels;
    tgt.w = fb.width;
    tgt.h = fb.height;
    tgt.pitch = fb.pitch;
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
    ready = true;
    bindTarget();
    return true;
}

void shutdown() {
    if (ready) pin_fb_free(&fb);
    ready = false;
}

PinCanvas::Target &target() { return tgt; }
int width() { return fb.width; }
int height() { return fb.height; }

void present() {
    if (!ready) return;
    struct pin_bo *b = &fb.bo[fb.cur];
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
    pin_abi()->display_commit(&pl, 1, PIN_COMMIT_WAIT);
    fb.cur ^= 1;
    fb.pixels = (uint32_t *)fb.bo[fb.cur].map;
    bindTarget();
    presented = true;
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
