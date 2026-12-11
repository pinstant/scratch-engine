// Images and text for the Pinstant renderer (classes Image_Headless and
// TextObjectHeadless, see image_headless.hpp and text_headless.hpp).
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "image_headless.hpp"
#include "pin_canvas.hpp"
#include "renderer_headless.hpp"
#include "text_headless.hpp"
#include <cmath>

// ------------------------------------------------------------ images
Image_Headless::Image_Headless(std::string filePath, bool fromScratchProject, bool bitmapHalfQuality, float scale)
    : Image(filePath, fromScratchProject, bitmapHalfQuality, scale) {}

Image_Headless::Image_Headless(std::string filePath, ZipArchive *zip, bool bitmapHalfQuality, float scale)
    : Image(filePath, zip, bitmapHalfQuality, scale) {}

Image_Headless::~Image_Headless() {}

void *Image_Headless::getNativeTexture() { return imgData.pixels; }

nonstd::expected<void, std::string> Image_Headless::refreshTexture() { return {}; }

void Image_Headless::render(ImageRenderParams &params) {
    freeTimer = maxFreeTimer;
    if (!imgData.pixels && !ensureColorData()) return;
    if (!imgData.pixels || imgData.width <= 0 || imgData.height <= 0) return;

    PinCanvas::Source s;
    s.px = static_cast<const uint8_t *>(imgData.pixels);
    s.w = imgData.width;
    s.h = imgData.height;
    s.pitch = imgData.pitch > 0 ? imgData.pitch : imgData.width * 4;
    if (params.subrect) {
        s.sx = std::max(0, params.subrect->x);
        s.sy = std::max(0, params.subrect->y);
        s.sw = std::min(params.subrect->w, s.w - s.sx);
        s.sh = std::min(params.subrect->h, s.h - s.sy);
    } else {
        s.sw = s.w;
        s.sh = s.h;
    }

    const float imgScale = imgData.scale > 0 ? imgData.scale : 1.0f;
    PinCanvas::Xform x;
    x.sxScale = params.scale * params.stretchX / imgScale;
    x.syScale = params.scale * params.stretchY / imgScale;
    const float w = s.sw * x.sxScale, h = s.sh * x.syScale;
    x.cx = params.centered ? params.x : params.x + w / 2.0f;
    x.cy = params.centered ? params.y : params.y + h / 2.0f;
    x.rotation = params.rotation;
    x.flip = params.flip;
    x.opacity = params.opacity;
    x.brightness = params.brightness;
    x.colorShift = params.colorEffect;
    x.smooth = smoothScaling;
    PinCanvas::blit(Renderer_Headless::current(), s, x);
}

// Corners at source size, edges and centre stretched (as upstream's SDL2 backend).
void Image_Headless::renderNineslice(double xPos, double yPos, double width, double height, double padding, bool centered) {
    if (!imgData.pixels && !ensureColorData()) return;
    if (!imgData.pixels || imgData.width <= 0 || imgData.height <= 0) return;
    const int W = imgData.width, H = imgData.height;
    const int dx = (int)(xPos - (centered ? width / 2 : 0)), dy = (int)(yPos - (centered ? height / 2 : 0));
    const int dw = (int)width, dh = (int)height;
    const int p = std::max(1, (int)std::min(std::min(padding, W / 2.0), H / 2.0));
    const int scw = std::max(0, W - 2 * p), sch = std::max(0, H - 2 * p);
    const int dcw = std::max(0, dw - 2 * p), dch = std::max(0, dh - 2 * p);
    const int sx[3] = {0, p, W - p}, sw[3] = {p, scw, p};
    const int sy[3] = {0, p, H - p}, sh[3] = {p, sch, p};
    const int ox[3] = {dx, dx + p, dx + p + dcw}, ow[3] = {p, dcw, p};
    const int oy[3] = {dy, dy + p, dy + p + dch}, oh[3] = {p, dch, p};
    PinCanvas::Source s;
    s.px = static_cast<const uint8_t *>(imgData.pixels);
    s.w = W;
    s.h = H;
    s.pitch = imgData.pitch > 0 ? imgData.pitch : W * 4;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            if (sw[c] <= 0 || sh[r] <= 0 || ow[c] <= 0 || oh[r] <= 0) continue;
            s.sx = sx[c]; s.sy = sy[r]; s.sw = sw[c]; s.sh = sh[r];
            PinCanvas::Xform x;
            x.sxScale = (float)ow[c] / sw[c];
            x.syScale = (float)oh[r] / sh[r];
            x.cx = ox[c] + ow[c] / 2.0f;
            x.cy = oy[r] + oh[r] / 2.0f;
            PinCanvas::blit(Renderer_Headless::current(), s, x);
        }
}

// ------------------------------------------------------------ text
TextObjectHeadless::TextObjectHeadless(std::string txt, double posX, double posY, std::string fontPath)
    : TextObjectBase(txt, posX, posY, fontPath, 30.0f) {}

TextObjectHeadless::~TextObjectHeadless() = default;

void TextObjectHeadless::uploadAtlas(FontGeneration &gen) {
    // The atlas coverage bytes are drawn straight from gen.pixels.
    gen.backendHandle = gen.pixels.data();
    gen.destroyBackendHandle = [](void *) {};
    gen.dirty = false;
}

void TextObjectHeadless::render(int xPos, int yPos) {
    if (!fontAtlas || !fontAtlas->isValid() || layoutLines.empty()) return;
    FontGeneration &gen = touchGeneration();
    if (gen.dirty) uploadAtlas(gen);
    if (gen.pixels.empty() || gen.atlasWidth <= 0) return;

    const PinCanvas::Color col = {(uint8_t)((color >> 24) & 0xFF), (uint8_t)((color >> 16) & 0xFF),
                                  (uint8_t)((color >> 8) & 0xFF), (uint8_t)(color & 0xFF)};
    float drawX = (float)xPos, drawY = (float)yPos;
    if (centerAligned) {
        drawX -= layoutWidth / 2.0f;
        drawY -= layoutHeight / 2.0f;
    }
    const float lineHeight = (gen.ascent - gen.descent + gen.lineGap) * glyphScale;
    PinCanvas::Target &t = Renderer_Headless::current();
    for (size_t li = 0; li < layoutLines.size(); ++li) {
        const float lineY = drawY + (float)li * lineHeight + gen.ascent * glyphScale;
        for (const GlyphQuad &q : layoutLines[li]) {
            if (!q.valid) continue;
            const int sx = (int)std::lround(q.s0 * gen.atlasWidth), sy = (int)std::lround(q.t0 * gen.atlasHeight);
            const int sw = (int)std::lround((q.s1 - q.s0) * gen.atlasWidth), sh = (int)std::lround((q.t1 - q.t0) * gen.atlasHeight);
            PinCanvas::blitCoverage(t, gen.pixels.data(), gen.atlasWidth, sx, sy, sw, sh,
                                    drawX + q.x0 * glyphScale, lineY + q.y0 * glyphScale,
                                    drawX + q.x1 * glyphScale, lineY + q.y1 * glyphScale, col);
        }
    }
}
