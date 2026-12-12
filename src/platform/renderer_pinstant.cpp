// The Pinstant renderer (class Renderer_Headless, see renderer_headless.hpp).
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "renderer_headless.hpp"
#include "pin_screen.hpp"
#include "speech_manager_headless.hpp"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <image.hpp>
#include <input.hpp>
#include <log.hpp>
#include <math.hpp>
#include <menuManager.hpp>
#include <os.hpp>
#include <runtime.hpp>
#include <window.hpp>

using PColor = PinCanvas::Color;

static PinCanvas::Target *s_current;

PinCanvas::Target &Renderer_Headless::current() {
    return s_current ? *s_current : PinScreen::target();
}

Renderer_Headless::Renderer_Headless() {
    window = createWindow(PinScreen::width(), PinScreen::height(), "Scratch Everywhere!", WindowingBackends::Headless);
    if (!window || window->error.has_value()) {
        error = "Failed to init window";
        return;
    }
}

Renderer_Headless::~Renderer_Headless() {
    destroySpeechManager();
    TextObject::cleanupText();
    if (window) {
        window->cleanup();
        delete window;
        window = nullptr;
    }
}

int Renderer_Headless::getWidth() { return PinScreen::width(); }
int Renderer_Headless::getHeight() { return PinScreen::height(); }
float Renderer_Headless::getPixelDensity() { return 1.0f; }
void Renderer_Headless::setRenderTarget(void *, int, int) {}
void Renderer_Headless::clearRenderTarget() {}

bool Renderer_Headless::createSpeechManager() {
    if (!speechManager) speechManager = new SpeechManagerPinstant();
    return true;
}
SpeechManager *Renderer_Headless::getSpeechManager() { return speechManager; }
void Renderer_Headless::destroySpeechManager() {
    delete speechManager;
    speechManager = nullptr;
}

// ------------------------------------------------------------ frames and shapes
void Renderer_Headless::beginFrame(int, int colorR, int colorG, int colorB) {
    if (hasFrameBegan) return;
    PinScreen::frameStart();
    PinCanvas::Target &t = PinScreen::target();
    t.resetClip();
    PinCanvas::fillRect(t, 0, 0, t.w, t.h, {(uint8_t)colorR, (uint8_t)colorG, (uint8_t)colorB, 255});
    hasFrameBegan = true;
}

void Renderer_Headless::endFrame(bool) {
    if (hasFrameBegan) PinScreen::present();
    hasFrameBegan = false;
}

void Renderer_Headless::drawBox(int w, int h, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
#ifdef PIN_HOST_DEBUG
    fprintf(stderr, "box %d %d %d %d rgba %d %d %d %d\n", w, h, x, y, r, g, b, a);
#endif
    PinCanvas::fillRect(current(), x - w / 2, y - h / 2, w, h, {r, g, b, a});
}

void Renderer_Headless::drawRotatedBox(int w, int h, int x, int y, float angleDeg, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (w <= 0 || h <= 0) return;
    const float rad = angleDeg * 3.14159265358979f / 180.0f, c = std::cos(rad), s = std::sin(rad);
    const float hw = w / 2.0f, hh = h / 2.0f;
    const float cx[4] = {-hw, hw, hw, -hw}, cy[4] = {-hh, -hh, hh, hh};
    float xs[4], ys[4];
    for (int i = 0; i < 4; i++) {
        xs[i] = x + cx[i] * c - cy[i] * s;
        ys[i] = y + cx[i] * s + cy[i] * c;
    }
    PinCanvas::fillPolygon(current(), xs, ys, 4, {r, g, b, a});
}

void Renderer_Headless::drawRoundedBox(int w, int h, int x, int y, const CornerRadii &radii, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
#ifdef PIN_HOST_DEBUG
    fprintf(stderr, "rbox %d %d %d %d rgba %d %d %d %d clip %d %d %d %d\n", w, h, x, y, r, g, b, a, current().cx0, current().cy0, current().cx1, current().cy1);
#endif
    if (w <= 0 || h <= 0) return;
    if (radii.isZero()) {
        drawBox(w, h, x, y, r, g, b, a);
        return;
    }
    const auto outline = Render::roundedBoxOutline(w, h, x, y, radii);
    if (outline.size() < 3) return;
    std::vector<float> xs, ys;
    for (const auto &p : outline) {
        xs.push_back(p.x);
        ys.push_back(p.y);
    }
    PinCanvas::fillPolygon(current(), xs.data(), ys.data(), (int)xs.size(), {r, g, b, a});
}

void Renderer_Headless::setClip(int x, int y, int w, int h) {
    PinCanvas::Target &t = current();
    t.cx0 = std::clamp(x, 0, t.w);
    t.cy0 = std::clamp(y, 0, t.h);
    t.cx1 = std::clamp(x + std::max(0, w), 0, t.w);
    t.cy1 = std::clamp(y + std::max(0, h), 0, t.h);
}

void Renderer_Headless::clearClip() { current().resetClip(); }

bool Renderer_Headless::appShouldRun() { return !OS::toExit; }

// ------------------------------------------------------------ pen
bool Renderer_Headless::initPen() {
    if (!penPixels.empty()) return true;
    pen.w = getWidth();
    pen.h = getHeight();
    pen.pitch = pen.w;
    penPixels.assign((size_t)pen.w * pen.h, 0);
    pen.px = penPixels.data();
    pen.hasAlpha = true;
    pen.resetClip();
    return true;
}

void Renderer_Headless::cleanupPen() {
    penPixels.clear();
    penPixels.shrink_to_fit();
    pen.px = nullptr;
}

void Renderer_Headless::penClear() {
    if (!penPixels.empty()) std::fill(penPixels.begin(), penPixels.end(), 0u);
}

// Scratch stage coordinates -> pen layer pixels
void Renderer_Headless::penPoint(double sx, double sy, double &px, double &py) const {
    const double scale = pen.h / static_cast<double>(Scratch::projectHeight);
    px = sx * scale + pen.w / 2.0;
    py = -sy * scale + pen.h / 2.0;
}

static PColor penColor(Sprite *sprite) {
    const ColorRGBA c = CSBT2RGBA(sprite->penData.color);
    const double alpha = (100.0 - sprite->penData.color.transparency) / 100.0 * 255.0;
    return {(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b, (uint8_t)std::clamp(alpha, 0.0, 255.0)};
}

void Renderer_Headless::penMoveAccurate(double x1, double y1, double x2, double y2, Sprite *sprite) {
    if (!initPen()) return;
    double ax, ay, bx, by;
    penPoint(x1, y1, ax, ay);
    penPoint(x2, y2, bx, by);
    const double scale = pen.h / static_cast<double>(Scratch::projectHeight);
    PinCanvas::line(pen, (float)ax, (float)ay, (float)bx, (float)by, (float)(sprite->penData.size * scale), penColor(sprite));
}

void Renderer_Headless::penMoveFast(double x1, double y1, double x2, double y2, Sprite *sprite) {
    penMoveAccurate(x1, y1, x2, y2, sprite);
}

void Renderer_Headless::penDotAccurate(Sprite *sprite) {
    if (!initPen()) return;
    double px, py;
    penPoint(sprite->xPosition, sprite->yPosition, px, py);
    const double scale = pen.h / static_cast<double>(Scratch::projectHeight);
    PinCanvas::fillCircle(pen, (float)px, (float)py, (float)(sprite->penData.size * scale / 2.0), penColor(sprite));
}

void Renderer_Headless::penDotFast(Sprite *sprite) { penDotAccurate(sprite); }

void Renderer_Headless::penStamp(Sprite *sprite) {
    if (!initPen()) return;
    auto imgFind = Scratch::costumeImages.find(sprite->costumes[sprite->currentCostume].fullName);
    if (imgFind == Scratch::costumeImages.end()) return;
    const Costume &costume = sprite->costumes[sprite->currentCostume];
    Render::calculateRenderPosition(sprite, costume.isSVG);

    ImageRenderParams params;
    params.centered = true;
    // the pen layer is the stage size, so screen positions carry over
    params.x = sprite->renderInfo.renderX;
    params.y = sprite->renderInfo.renderY;
    params.rotation = sprite->renderInfo.renderRotation;
    params.scale = sprite->renderInfo.renderScaleY;
    params.stretchX = std::abs(sprite->stretchX) * 0.01f;
    params.stretchY = std::abs(sprite->stretchY) * 0.01f;
    params.flip = (sprite->rotationStyle == sprite->LEFT_RIGHT && sprite->rotation < 0);
    params.opacity = 1.0f - (std::clamp(sprite->ghostEffect, 0.0f, 100.0f) * 0.01f);
    params.brightness = sprite->brightnessEffect;
    params.colorEffect = sprite->colorEffect;

    s_current = &pen;
    imgFind->second->render(params);
    s_current = nullptr;
}

bool Renderer_Headless::samplePenColor(float x, float y, uint8_t &r, uint8_t &g, uint8_t &b, uint8_t &a) {
    if (penPixels.empty()) return false;
    double px, py;
    penPoint(x, y, px, py);
    const int ix = (int)std::floor(px), iy = (int)std::floor(py);
    if (ix < 0 || iy < 0 || ix >= pen.w || iy >= pen.h) return false;
    const uint32_t v = penPixels[(size_t)iy * pen.w + ix];
    r = (v >> 16) & 255;
    g = (v >> 8) & 255;
    b = v & 255;
    a = v >> 24;
    return a != 0;
}

void Renderer_Headless::renderPenLayer() {
    if (penPixels.empty()) return;
    PinCanvas::compositeLayer(PinScreen::target(), pen, 0, 0, getWidth(), getHeight());
}

// ------------------------------------------------------------ the stage
void Renderer_Headless::renderSprites() {
    PinScreen::frameStart();
    PinCanvas::Target &t = PinScreen::target();
    t.resetClip();
    PinCanvas::fillRect(t, 0, 0, t.w, t.h, {255, 255, 255, 255});

    for (auto it = Scratch::sprites.rbegin(); it != Scratch::sprites.rend(); ++it) {
        Sprite *sprite = *it;
        auto imgFind = Scratch::costumeImages.find(sprite->costumes[sprite->currentCostume].fullName);
        if (imgFind != Scratch::costumeImages.end()) {
            const bool isSVG = sprite->costumes[sprite->currentCostume].isSVG;
            Render::calculateRenderPosition(sprite, isSVG);
            if (sprite->visible) {
                ImageRenderParams params;
                params.centered = true;
                params.x = sprite->renderInfo.renderX;
                params.y = sprite->renderInfo.renderY;
                params.rotation = sprite->renderInfo.renderRotation;
                params.scale = sprite->renderInfo.renderScaleY;
                params.stretchX = std::abs(sprite->stretchX) * 0.01f;
                params.stretchY = std::abs(sprite->stretchY) * 0.01f;
                params.flip = (sprite->rotationStyle == sprite->LEFT_RIGHT && sprite->rotation < 0);
                params.opacity = 1.0f - (std::clamp(sprite->ghostEffect, 0.0f, 100.0f) * 0.01f);
                params.brightness = sprite->brightnessEffect;
                params.colorEffect = sprite->colorEffect;
                imgFind->second->render(params);
            }
        }
        if (sprite->isStage) renderPenLayer();
    }

    if (speechManager) speechManager->render();
    MenuManager::render();
    Render::renderTouchControls();
    PinScreen::present();
}
