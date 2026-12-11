// Text for the Pinstant renderer: upstream's stb_truetype glyph atlas, drawn with
// pin_canvas. Takes the place of upstream's headless text class.
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <se_export.hpp>
#include <text.hpp>

class SE_EXPORT TextObjectHeadless : public TextObjectBase {
  protected:
    void uploadAtlas(FontGeneration &gen) override;

  public:
    TextObjectHeadless(std::string txt, double posX, double posY, std::string fontPath = "");
    ~TextObjectHeadless() override;
    void render(int xPos, int yPos) override;
};
