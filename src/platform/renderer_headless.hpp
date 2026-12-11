// The Pinstant renderer. It takes the place of upstream's headless renderer
// (same class name, so upstream's backend tables need no changes): a software
// rasteriser drawing into the stage framebuffer (pin_screen, pin_canvas).
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "nonstd/expected.hpp"
#include "pin_canvas.hpp"
#include <renderer.hpp>
#include <se_export.hpp>
#include <vector>

class SE_EXPORT Renderer_Headless : public Renderer {
  public:
    Renderer_Headless();
    ~Renderer_Headless() override;

    bool initPen() override;
    void setRenderTarget(void *renderTarget, int width, int height) override;
    void clearRenderTarget() override;
    bool createSpeechManager() override;
    SpeechManager *getSpeechManager() override;
    void destroySpeechManager() override;
    void beginFrame(int screen, int colorR, int colorG, int colorB) override;
    void endFrame(bool shouldFlush = true) override;
    int getWidth() override;
    int getHeight() override;
    float getPixelDensity() override;
    void renderSprites() override;
    void renderPenLayer() override;
    void drawBox(int w, int h, int x, int y, uint8_t colorR = 0, uint8_t colorG = 0, uint8_t colorB = 0, uint8_t colorA = 255) override;
    void drawRoundedBox(int w, int h, int x, int y, const CornerRadii &radii, uint8_t colorR = 0, uint8_t colorG = 0, uint8_t colorB = 0, uint8_t colorA = 255) override;
    void drawRotatedBox(int w, int h, int x, int y, float angleDeg, uint8_t colorR = 0, uint8_t colorG = 0, uint8_t colorB = 0, uint8_t colorA = 255) override;
    void setClip(int x, int y, int w, int h) override;
    void clearClip() override;
    bool appShouldRun() override;
    void penMoveFast(double x1, double y1, double x2, double y2, Sprite *sprite) override;
    void penMoveAccurate(double x1, double y1, double x2, double y2, Sprite *sprite) override;
    void penDotFast(Sprite *sprite) override;
    void penDotAccurate(Sprite *sprite) override;
    void penStamp(Sprite *sprite) override;
    void penClear() override;
    void cleanupPen() override;
    bool samplePenColor(float x, float y, uint8_t &r, uint8_t &g, uint8_t &b, uint8_t &a) override;

    // the target images and text draw into (the screen, or the pen layer while stamping)
    static PinCanvas::Target &current();

  private:
    std::vector<uint32_t> penPixels;
    PinCanvas::Target pen;
    bool penDirty = false;
    void penPoint(double sx, double sy, double &px, double &py) const;
};
