// pin_canvas - the software rasteriser behind the Pinstant renderer: an XRGB8888
// target (the screen, or the pen layer with straight alpha), a clip rectangle,
// solid shapes and transformed image blits.
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <cstdint>
#include <vector>

namespace PinCanvas {

struct Target {
    uint32_t *px = nullptr; // 0xAARRGGBB; the screen ignores alpha
    int w = 0, h = 0, pitch = 0;
    bool hasAlpha = false; // pen layer: keep coverage in the alpha byte
    int cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0; // clip, half-open
    void resetClip() { cx0 = 0; cy0 = 0; cx1 = w; cy1 = h; }
};

struct Color {
    uint8_t r, g, b, a;
};

// Source image: RGBA bytes (r, g, b, a in memory order), `pitch` in bytes.
struct Source {
    const uint8_t *px = nullptr;
    int w = 0, h = 0, pitch = 0;
    int sx = 0, sy = 0, sw = 0, sh = 0; // sub-rectangle
};

struct Xform {
    float cx = 0, cy = 0;     // destination of the sub-rectangle's centre
    float sxScale = 1, syScale = 1; // destination pixels per source pixel
    float rotation = 0;       // radians, clockwise on screen
    bool flip = false;        // mirror horizontally (before rotation)
    float opacity = 1;        // 0..1
    int brightness = 0;       // -100..100 (Scratch brightness effect)
    float colorShift = 0;     // Scratch "color" effect, 0..200 = one turn of hue
    bool smooth = false;      // bilinear sampling
};

void fillRect(Target &t, int x, int y, int w, int h, Color c);
// Convex or concave polygon, even-odd, with alpha (vertex coordinates in pixels).
void fillPolygon(Target &t, const float *xs, const float *ys, int n, Color c);
void fillCircle(Target &t, float cx, float cy, float r, Color c);
// A line with round caps, `width` pixels wide.
void line(Target &t, float x0, float y0, float x1, float y1, float width, Color c);
void blit(Target &t, const Source &s, const Xform &x);
// Alpha-only glyph coverage (8-bit) scaled into a destination rectangle.
void blitCoverage(Target &t, const uint8_t *cov, int covPitch, int sx, int sy, int sw, int sh,
                  float dx0, float dy0, float dx1, float dy1, Color c);
// Composite a straight-alpha layer of another size over the target, scaled to dst.
void compositeLayer(Target &t, const Target &layer, int dx, int dy, int dw, int dh);

} // namespace PinCanvas
