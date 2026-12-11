// Images for the Pinstant renderer: keeps the decoded RGBA pixels and draws them
// with pin_canvas. Takes the place of upstream's headless image class.
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "nonstd/expected.hpp"
#include <image.hpp>
#include <se_export.hpp>

class SE_EXPORT Image_Headless : public Image {
  public:
    Image_Headless(std::string filePath, bool fromScratchProject = true, bool bitmapHalfQuality = false, float scale = 1);
    Image_Headless(std::string filePath, ZipArchive *zip, bool bitmapHalfQuality = false, float scale = 1);
    ~Image_Headless() override;

    void render(ImageRenderParams &params) override;
    void renderNineslice(double xPos, double yPos, double width, double height, double padding, bool centered = false) override;
    void *getNativeTexture() override;
    bool setSmooth(bool on) override { smoothScaling = on; return true; }
    nonstd::expected<void, std::string> refreshTexture() override;
};
