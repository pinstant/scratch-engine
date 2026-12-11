// Pinstant input: keyboard, controllers and the pointer (mouse / air mouse, or a
// stick-driven cursor) mapped to Scratch keys and the Scratch mouse.
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <input.hpp>
#include <se_export.hpp>

class SE_EXPORT InputDevice_Headless : public InputDevice {
  public:
    InputDevice_Headless();
    ~InputDevice_Headless() override;

    std::array<int, 2> getTouchPosition() override;
    bool hasConnectedGamepad() override;
    void getInput() override;

    void startTextInput(const std::string &hintText = "", bool numberKeyboard = false) override;
    bool isTextInputActive() override;
    void endTextInput() override {}
    std::string openSoftwareKeyboard(const char *hintText) override;
};

namespace PinInput {
// engine settings
extern bool dpadArrows;  // d-pad also presses the arrow keys
extern bool stickCursor; // right stick moves the pointer, RB / R3 click
} // namespace PinInput
