// The Pinstant window: the stage framebuffer (pin_screen). Takes the place of
// upstream's headless window so upstream's backend table needs no changes.
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <se_export.hpp>
#include <window.hpp>

class SE_EXPORT WindowHeadless : public WindowSE {
  public:
    WindowHeadless(int width, int height, const std::string &title);
    void cleanup() override;

    bool shouldClose() override;
    void pollEvents() override;
    void swapBuffers() override;
    void resize(int width, int height) override;

    int getWidth() const override;
    int getHeight() const override;
    float getPixelDensity() const override;
    void *getHandle() override;
};
