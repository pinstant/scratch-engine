// pin_canvas - software rasteriser for the Pinstant renderer (see pin_canvas.hpp).
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "pin_canvas.hpp"
#include <algorithm>
#include <cmath>

namespace PinCanvas {

static inline uint32_t pack(int r, int g, int b, int a) {
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

// Blend colour (r,g,b) with coverage a (0..255) over pixel *d.
static inline void blend(Target &t, uint32_t *d, int r, int g, int b, int a) {
    if (a <= 0) return;
    uint32_t v = *d;
    int dr = (v >> 16) & 255, dg = (v >> 8) & 255, db = v & 255;
    if (!t.hasAlpha) {
        if (a >= 255) { *d = pack(r, g, b, 255); return; }
        int ia = 255 - a;
        *d = pack((r * a + dr * ia + 127) / 255, (g * a + dg * ia + 127) / 255, (b * a + db * ia + 127) / 255, 255);
        return;
    }
    int da = v >> 24;
    if (a >= 255 || da == 0) { *d = pack(r, g, b, a >= 255 ? 255 : a); return; }
    // straight-alpha "over"
    int outA = a + da * (255 - a) / 255;
    if (outA <= 0) { *d = 0; return; }
    int k = da * (255 - a) / 255;
    *d = pack((r * a + dr * k) / outA, (g * a + dg * k) / outA, (b * a + db * k) / outA, outA);
}

void fillRect(Target &t, int x, int y, int w, int h, Color c) {
    int x0 = std::max(x, t.cx0), y0 = std::max(y, t.cy0);
    int x1 = std::min(x + w, t.cx1), y1 = std::min(y + h, t.cy1);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = t.px + (size_t)yy * t.pitch;
        for (int xx = x0; xx < x1; xx++) blend(t, row + xx, c.r, c.g, c.b, c.a);
    }
}

void fillPolygon(Target &t, const float *xs, const float *ys, int n, Color c) {
    if (n < 3) return;
    float minY = ys[0], maxY = ys[0];
    for (int i = 1; i < n; i++) { minY = std::min(minY, ys[i]); maxY = std::max(maxY, ys[i]); }
    int y0 = std::max((int)std::floor(minY), t.cy0), y1 = std::min((int)std::ceil(maxY), t.cy1);
    std::vector<float> hits;
    for (int y = y0; y < y1; y++) {
        float sy = y + 0.5f;
        hits.clear();
        for (int i = 0, j = n - 1; i < n; j = i++) {
            float ya = ys[j], yb = ys[i];
            if ((ya <= sy && yb > sy) || (yb <= sy && ya > sy)) {
                float xa = xs[j], xb = xs[i];
                hits.push_back(xa + (sy - ya) * (xb - xa) / (yb - ya));
            }
        }
        std::sort(hits.begin(), hits.end());
        uint32_t *row = t.px + (size_t)y * t.pitch;
        for (size_t k = 0; k + 1 < hits.size(); k += 2) {
            int xa = std::max((int)std::lround(hits[k]), t.cx0), xb = std::min((int)std::lround(hits[k + 1]), t.cx1);
            for (int x = xa; x < xb; x++) blend(t, row + x, c.r, c.g, c.b, c.a);
        }
    }
}

void fillCircle(Target &t, float cx, float cy, float r, Color c) {
    if (r <= 0) return;
    int y0 = std::max((int)std::floor(cy - r), t.cy0), y1 = std::min((int)std::ceil(cy + r) + 1, t.cy1);
    int x0 = std::max((int)std::floor(cx - r), t.cx0), x1 = std::min((int)std::ceil(cx + r) + 1, t.cx1);
    for (int y = y0; y < y1; y++) {
        uint32_t *row = t.px + (size_t)y * t.pitch;
        float dy = y + 0.5f - cy;
        for (int x = x0; x < x1; x++) {
            float dx = x + 0.5f - cx;
            float d = std::sqrt(dx * dx + dy * dy);
            float cov = std::clamp(r - d + 0.5f, 0.0f, 1.0f); // one pixel of edge smoothing
            if (cov > 0) blend(t, row + x, c.r, c.g, c.b, (int)(c.a * cov + 0.5f));
        }
    }
}

void line(Target &t, float x0, float y0, float x1, float y1, float width, Color c) {
    float r = std::max(width * 0.5f, 0.5f);
    float dx = x1 - x0, dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    int bx0 = std::max((int)std::floor(std::min(x0, x1) - r), t.cx0);
    int bx1 = std::min((int)std::ceil(std::max(x0, x1) + r) + 1, t.cx1);
    int by0 = std::max((int)std::floor(std::min(y0, y1) - r), t.cy0);
    int by1 = std::min((int)std::ceil(std::max(y0, y1) + r) + 1, t.cy1);
    for (int y = by0; y < by1; y++) {
        uint32_t *row = t.px + (size_t)y * t.pitch;
        float py = y + 0.5f;
        for (int x = bx0; x < bx1; x++) {
            float px = x + 0.5f;
            float u = len2 > 0 ? ((px - x0) * dx + (py - y0) * dy) / len2 : 0.0f;
            u = std::clamp(u, 0.0f, 1.0f);
            float qx = x0 + u * dx - px, qy = y0 + u * dy - py;
            float d = std::sqrt(qx * qx + qy * qy);
            float cov = std::clamp(r - d + 0.5f, 0.0f, 1.0f);
            if (cov > 0) blend(t, row + x, c.r, c.g, c.b, (int)(c.a * cov + 0.5f));
        }
    }
}

// Scratch's "color" effect: rotate the hue.
static inline void hueShift(int &r, int &g, int &b, float turns) {
    float rf = r / 255.f, gf = g / 255.f, bf = b / 255.f;
    float mx = std::max(rf, std::max(gf, bf)), mn = std::min(rf, std::min(gf, bf));
    float d = mx - mn;
    if (d <= 0) return;
    float h;
    if (mx == rf) h = (gf - bf) / d / 6.f;
    else if (mx == gf) h = ((bf - rf) / d + 2.f) / 6.f;
    else h = ((rf - gf) / d + 4.f) / 6.f;
    h += turns;
    h -= std::floor(h);
    float s = d / mx, v = mx;
    float h6 = h * 6.f;
    int i = (int)h6;
    float f = h6 - i, p = v * (1 - s), q = v * (1 - s * f), tt = v * (1 - s * (1 - f));
    float R, G, B;
    switch (i % 6) {
    case 0: R = v; G = tt; B = p; break;
    case 1: R = q; G = v; B = p; break;
    case 2: R = p; G = v; B = tt; break;
    case 3: R = p; G = q; B = v; break;
    case 4: R = tt; G = p; B = v; break;
    default: R = v; G = p; B = q; break;
    }
    r = (int)(R * 255.f + .5f); g = (int)(G * 255.f + .5f); b = (int)(B * 255.f + .5f);
}

void blit(Target &t, const Source &s, const Xform &x) {
    if (!s.px || s.sw <= 0 || s.sh <= 0 || x.sxScale <= 0 || x.syScale <= 0) return;
    const float hw = s.sw * x.sxScale * 0.5f, hh = s.sh * x.syScale * 0.5f;
    const float c = std::cos(x.rotation), sn = std::sin(x.rotation);
    // destination bounding box of the rotated rectangle
    const float ex = std::fabs(hw * c) + std::fabs(hh * sn), ey = std::fabs(hw * sn) + std::fabs(hh * c);
    int x0 = std::max((int)std::floor(x.cx - ex), t.cx0), x1 = std::min((int)std::ceil(x.cx + ex) + 1, t.cx1);
    int y0 = std::max((int)std::floor(x.cy - ey), t.cy0), y1 = std::min((int)std::ceil(x.cy + ey) + 1, t.cy1);
    if (x0 >= x1 || y0 >= y1) return;
    const int opacity = (int)(std::clamp(x.opacity, 0.0f, 1.0f) * 256.0f);
    if (opacity <= 0) return;
    const int bright = (int)std::lround(std::clamp(x.brightness, -100, 100) * 2.55f);
    const float turns = x.colorShift / 200.0f;
    // inverse map: source = R(-rot) * (d - centre) / scale
    const float ux = c / x.sxScale * (x.flip ? -1.f : 1.f), uy = sn / x.sxScale * (x.flip ? -1.f : 1.f);
    const float vx = -sn / x.syScale, vy = c / x.syScale;
    const float halfW = s.sw * 0.5f, halfH = s.sh * 0.5f;
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = t.px + (size_t)yy * t.pitch;
        const float dy = yy + 0.5f - x.cy;
        for (int xx = x0; xx < x1; xx++) {
            const float dx = xx + 0.5f - x.cx;
            float u = dx * ux + dy * uy + halfW;
            float v = dx * vx + dy * vy + halfH;
            if (u < 0 || v < 0 || u >= s.sw || v >= s.sh) continue;
            int r, g, b, a;
            if (x.smooth) {
                float fu = u - 0.5f, fv = v - 0.5f;
                int iu = (int)std::floor(fu), iv = (int)std::floor(fv);
                float au = fu - iu, av = fv - iv;
                int u0 = std::clamp(iu, 0, s.sw - 1), u1 = std::clamp(iu + 1, 0, s.sw - 1);
                int v0 = std::clamp(iv, 0, s.sh - 1), v1 = std::clamp(iv + 1, 0, s.sh - 1);
                const uint8_t *p00 = s.px + (size_t)(s.sy + v0) * s.pitch + (size_t)(s.sx + u0) * 4;
                const uint8_t *p10 = s.px + (size_t)(s.sy + v0) * s.pitch + (size_t)(s.sx + u1) * 4;
                const uint8_t *p01 = s.px + (size_t)(s.sy + v1) * s.pitch + (size_t)(s.sx + u0) * 4;
                const uint8_t *p11 = s.px + (size_t)(s.sy + v1) * s.pitch + (size_t)(s.sx + u1) * 4;
                float w00 = (1 - au) * (1 - av) * p00[3], w10 = au * (1 - av) * p10[3];
                float w01 = (1 - au) * av * p01[3], w11 = au * av * p11[3];
                float wa = w00 + w10 + w01 + w11;
                if (wa <= 0.5f) continue;
                r = (int)((p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11) / wa);
                g = (int)((p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11) / wa);
                b = (int)((p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11) / wa);
                a = (int)(wa + 0.5f);
            } else {
                const uint8_t *p = s.px + (size_t)(s.sy + (int)v) * s.pitch + (size_t)(s.sx + (int)u) * 4;
                a = p[3];
                if (!a) continue;
                r = p[0]; g = p[1]; b = p[2];
            }
            if (turns != 0) hueShift(r, g, b, turns);
            if (bright) {
                r = std::clamp(r + bright, 0, 255); g = std::clamp(g + bright, 0, 255); b = std::clamp(b + bright, 0, 255);
            }
            blend(t, row + xx, r, g, b, (a * opacity) >> 8);
        }
    }
}

void blitCoverage(Target &t, const uint8_t *cov, int covPitch, int sx, int sy, int sw, int sh,
                  float dx0, float dy0, float dx1, float dy1, Color c) {
    if (sw <= 0 || sh <= 0 || dx1 <= dx0 || dy1 <= dy0) return;
    const float ku = sw / (dx1 - dx0), kv = sh / (dy1 - dy0);
    if (std::fabs(ku - 1.0f) < 0.02f && std::fabs(kv - 1.0f) < 0.02f) {
        // same size: copy the glyph pixel for pixel at a whole-pixel origin
        const int ox = (int)std::lround(dx0), oy = (int)std::lround(dy0);
        const int x0 = std::max(ox, t.cx0), x1 = std::min(ox + sw, t.cx1);
        const int y0 = std::max(oy, t.cy0), y1 = std::min(oy + sh, t.cy1);
        for (int y = y0; y < y1; y++) {
            uint32_t *row = t.px + (size_t)y * t.pitch;
            const uint8_t *src = cov + (size_t)(sy + y - oy) * covPitch + sx - ox;
            for (int x = x0; x < x1; x++)
                if (int a = src[x]) blend(t, row + x, c.r, c.g, c.b, a * c.a / 255);
        }
        return;
    }
    // scaled: each screen pixel takes the average coverage of the atlas area
    // it covers (nearest sampling drops or doubles strokes of small text)
    const int x0 = std::max((int)std::floor(dx0), t.cx0), x1 = std::min((int)std::ceil(dx1), t.cx1);
    const int y0 = std::max((int)std::floor(dy0), t.cy0), y1 = std::min((int)std::ceil(dy1), t.cy1);
    for (int y = y0; y < y1; y++) {
        const float v0 = std::max(0.0f, (y - dy0) * kv), v1 = std::min((float)sh, (y + 1 - dy0) * kv);
        if (v1 <= v0) continue;
        uint32_t *row = t.px + (size_t)y * t.pitch;
        for (int x = x0; x < x1; x++) {
            const float u0 = std::max(0.0f, (x - dx0) * ku), u1 = std::min((float)sw, (x + 1 - dx0) * ku);
            if (u1 <= u0) continue;
            float sum = 0;
            for (int v = (int)v0; v < (int)std::ceil(v1); v++) {
                const float wy = std::min(v1, v + 1.0f) - std::max(v0, (float)v);
                const uint8_t *src = cov + (size_t)(sy + v) * covPitch + sx;
                for (int u = (int)u0; u < (int)std::ceil(u1); u++) {
                    const float wx = std::min(u1, u + 1.0f) - std::max(u0, (float)u);
                    sum += src[u] * wx * wy;
                }
            }
            const int a = (int)(sum / (ku * kv) + 0.5f);
            if (a > 0) blend(t, row + x, c.r, c.g, c.b, std::min(a, 255) * c.a / 255);
        }
    }
}

void compositeLayer(Target &t, const Target &layer, int dx, int dy, int dw, int dh) {
    if (dw <= 0 || dh <= 0 || !layer.px) return;
    int x0 = std::max(dx, t.cx0), x1 = std::min(dx + dw, t.cx1);
    int y0 = std::max(dy, t.cy0), y1 = std::min(dy + dh, t.cy1);
    for (int y = y0; y < y1; y++) {
        int ly = (int)((int64_t)(y - dy) * layer.h / dh);
        const uint32_t *src = layer.px + (size_t)ly * layer.pitch;
        uint32_t *row = t.px + (size_t)y * t.pitch;
        for (int x = x0; x < x1; x++) {
            uint32_t v = src[(int64_t)(x - dx) * layer.w / dw];
            int a = v >> 24;
            if (a) blend(t, row + x, (v >> 16) & 255, (v >> 8) & 255, v & 255, a);
        }
    }
}

} // namespace PinCanvas
