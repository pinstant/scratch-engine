// Pinstant window and input (classes WindowHeadless and InputDevice_Headless).
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "input_headless.hpp"
#include "pin_screen.hpp"
#include "window_headless.hpp"
#include <algorithm>
#include <blockExecutor.hpp>
#include <cstring>
#include <input_strings.hpp>
#include <pinstant/pin.h>
#include <pinstant/pin_native_ui.h>
#include <pinstant/pin_pointer.h>
#include <renderer.hpp>
#include <runtime.hpp>

namespace PinInput {
bool dpadArrows = true;
bool stickCursor = false;
} // namespace PinInput

// ------------------------------------------------------------ window
WindowHeadless::WindowHeadless(int, int, const std::string &) {
    Input::setGlobalInputDevice(new InputDevice_Headless);
}
void WindowHeadless::cleanup() {}
bool WindowHeadless::shouldClose() { return pin_quit_requested() != 0; }
void WindowHeadless::pollEvents() {}
void WindowHeadless::swapBuffers() {}
void WindowHeadless::resize(int, int) {}
int WindowHeadless::getWidth() const { return PinScreen::width(); }
int WindowHeadless::getHeight() const { return PinScreen::height(); }
float WindowHeadless::getPixelDensity() const { return 1.0f; }
void *WindowHeadless::getHandle() { return nullptr; }

// ------------------------------------------------------------ input
static int s_textPending; // OS text entry open for an "ask" block
static int s_ptrX = 960, s_ptrY = 540; // pointer in 1920x1080 screen space
static bool s_pointerShown;

InputDevice_Headless::InputDevice_Headless() {}
InputDevice_Headless::~InputDevice_Headless() {
    if (s_pointerShown) pin_pointer_show(0);
    s_pointerShown = false;
}

std::array<int, 2> InputDevice_Headless::getTouchPosition() {
    int x = 0, y = 0;
    PinScreen::screenToStage(s_ptrX, s_ptrY, x, y);
    x = std::clamp(x, 0, PinScreen::width() - 1);
    y = std::clamp(y, 0, PinScreen::height() - 1);
    return {x, y};
}

bool InputDevice_Headless::hasConnectedGamepad() {
    for (int s = 0; s < 4; s++)
        if (pin_pad_connected(s)) return true;
    return false;
}

// "ask and wait": the OS text entry (on-screen keyboard when there is no keyboard)
void InputDevice_Headless::startTextInput(const std::string &hintText, bool) {
    Input::inputText.clear();
    const struct pin_native_ui_api *ui = pin_native_ui_get();
    if (!ui) return;
    struct pin_ui_text_request req = {};
    req.size = sizeof req;
    req.max_len = PIN_UI_TEXT_MAX;
    std::strncpy(req.title, "Answer", sizeof req.title - 1);
    std::strncpy(req.prompt, hintText.c_str(), sizeof req.prompt - 1);
    if (ui->text_open(&req) >= 0) s_textPending = 1;
}

std::string InputDevice_Headless::openSoftwareKeyboard(const char *hintText) {
    startTextInput(hintText ? hintText : "");
    while (s_textPending && !pin_quit_requested()) {
        pin_input_update();
        PinScreen::present();
        const struct pin_native_ui_api *ui = pin_native_ui_get();
        struct pin_ui_text_result res = {};
        res.size = sizeof res;
        int r = ui ? ui->text_take(&res) : -1;
        if (r != 0) {
            s_textPending = 0;
            if (r == 1) Input::inputText = res.text;
        }
    }
    return Input::inputText;
}

static void pollText() {
    if (!s_textPending) return;
    const struct pin_native_ui_api *ui = pin_native_ui_get();
    struct pin_ui_text_result res = {};
    res.size = sizeof res;
    int r = ui ? ui->text_take(&res) : -1;
    if (r == 0) return;
    s_textPending = 0;
    if (r == 1) Input::inputText = res.text;
}

bool InputDevice_Headless::isTextInputActive() {
    pollText();
    return s_textPending != 0;
}

struct KeyName {
    uint8_t hid;
    const char *name;
};
static const KeyName kKeys[] = {
    {0x52, "up arrow"}, {0x51, "down arrow"}, {0x50, "left arrow"}, {0x4F, "right arrow"},
    {0x2C, "space"}, {0x28, "enter"}, {0x58, "enter"}, {0x29, "escape"}, {0x2A, "backspace"},
    {0x2B, "tab"}, {0x4C, "delete"}, {0x49, "insert"}, {0x4A, "home"}, {0x4D, "end"},
    {0x4B, "page up"}, {0x4E, "page down"}, {0x39, "caps lock"},
    {0xE1, "shift"}, {0xE5, "shift"}, {0xE0, "control"}, {0xE4, "control"}, {0xE2, "alt"}, {0xE6, "alt"},
    {0x2D, "-"}, {0x2E, "="}, {0x2F, "["}, {0x30, "]"}, {0x31, "\\"}, {0x33, ";"}, {0x34, "'"},
    {0x35, "`"}, {0x36, ","}, {0x37, "."}, {0x38, "/"},
    {0x54, "/"}, {0x55, "*"}, {0x56, "-"}, {0x57, "+"}, {0x63, "."},
};

static void press(const char *button) { Input::buttonPress(button); }

void InputDevice_Headless::getInput() {
    Input::inputButtons.clear();
    Input::inputKeys.clear();
    pollText();

    // keyboard
    if (!s_textPending) {
        for (const KeyName &k : kKeys)
            if (pin_key_down(k.hid)) Input::inputKeys.push_back(k.name);
        for (int i = 0; i < 26; i++)
            if (pin_key_down(0x04 + i)) Input::inputKeys.push_back(std::string(1, (char)('a' + i)));
        for (int i = 0; i < 9; i++) {
            if (pin_key_down(0x1E + i)) Input::inputKeys.push_back(std::string(1, (char)('1' + i)));
            if (pin_key_down(0x59 + i)) Input::inputKeys.push_back(std::string(1, (char)('1' + i)));
        }
        if (pin_key_down(0x27) || pin_key_down(0x62)) Input::inputKeys.push_back("0");
        for (int i = 0; i < 12; i++)
            if (pin_key_down(0x3A + i)) Input::inputKeys.push_back("f" + std::to_string(i + 1));
    }

    // controllers (all four slots), through upstream's control mapping
    const int dz = 16000;
    float lx = 0, ly = 0, rx = 0, ry = 0;
    bool click = false;
    for (int s = 0; s < 4; s++) {
        if (!pin_pad_connected(s)) continue;
        auto down = [s](int b) { return pin_pad_down(s, b) != 0; };
        auto pressDpad = [](SCRATCH_KEY_INDEX idx, const char *arrow) {
            const char *name = CONTROLLER_STRINGS[static_cast<int>(idx)];
            press(name);
            // Upstream maps the d-pad to letters; most projects want the arrows.
            if (PinInput::dpadArrows && Input::inputControls[name] == SCRATCH_CONTROLS[static_cast<int>(idx)])
                Input::inputKeys.push_back(arrow);
        };
        if (down(PIN_PAD_UP)) pressDpad(SCRATCH_KEY_INDEX::DPAD_UP, "up arrow");
        if (down(PIN_PAD_DOWN)) pressDpad(SCRATCH_KEY_INDEX::DPAD_DOWN, "down arrow");
        if (down(PIN_PAD_LEFT)) pressDpad(SCRATCH_KEY_INDEX::DPAD_LEFT, "left arrow");
        if (down(PIN_PAD_RIGHT)) pressDpad(SCRATCH_KEY_INDEX::DPAD_RIGHT, "right arrow");
        if (down(PIN_PAD_A)) press("A");
        if (down(PIN_PAD_B)) press("B");
        if (down(PIN_PAD_X)) press("X");
        if (down(PIN_PAD_Y)) press("Y");
        if (down(PIN_PAD_LB)) press("shoulderL");
        if (down(PIN_PAD_RB)) {
            if (PinInput::stickCursor) click = true;
            else press("shoulderR");
        }
        if (down(PIN_PAD_START)) press("start");
        if (down(PIN_PAD_BACK)) press("back");
        if (down(PIN_PAD_LS)) press("LeftStickPressed");
        if (down(PIN_PAD_RS)) {
            if (PinInput::stickCursor) click = true;
            else press("RightStickPressed");
        }
        if (down(PIN_PAD_LT)) press("LT");
        if (down(PIN_PAD_RT)) press("RT");
        const int ax = pin_pad_axis(s, PIN_PAD_AXIS_LX), ay = pin_pad_axis(s, PIN_PAD_AXIS_LY);
        const int bx = pin_pad_axis(s, PIN_PAD_AXIS_RX), by = pin_pad_axis(s, PIN_PAD_AXIS_RY);
        if (ax > dz) press("LeftStickRight");
        if (ax < -dz) press("LeftStickLeft");
        if (ay > dz) press("LeftStickDown");
        if (ay < -dz) press("LeftStickUp");
        if (!PinInput::stickCursor) {
            if (bx > dz) press("RightStickRight");
            if (bx < -dz) press("RightStickLeft");
            if (by > dz) press("RightStickDown");
            if (by < -dz) press("RightStickUp");
        }
        if (std::abs(ax) > std::abs((int)(lx * 32767))) lx = ax / 32767.0f;
        if (std::abs(ay) > std::abs((int)(ly * 32767))) ly = ay / 32767.0f;
        if (std::abs(bx) > std::abs((int)(rx * 32767))) rx = bx / 32767.0f;
        if (std::abs(by) > std::abs((int)(ry * 32767))) ry = by / 32767.0f;
    }
    Input::leftJoystick = {lx, ly};
    Input::rightJoystick = {rx, ry};

    if (!Input::inputKeys.empty()) Input::inputKeys.push_back("any");
    BlockExecutor::executeKeyHats();

    // pointer: the OS pointer (mouse or air mouse); the right stick can drive it too
    if (!s_pointerShown) {
        pin_pointer_show(1);
        s_pointerShown = true;
    }
    struct pin_pointer_state ps = {};
    uint32_t buttons = 0;
    if (pin_pointer_get(&ps) == 0) {
        s_ptrX = ps.x;
        s_ptrY = ps.y;
        buttons = ps.buttons;
    }
    if (PinInput::stickCursor) {
        const float m = std::max(std::abs(rx), std::abs(ry));
        if (m > 0.25f) {
            const int speed = 18; // screen pixels per frame at full tilt
            s_ptrX = std::clamp(s_ptrX + (int)(rx * speed), 0, 1919);
            s_ptrY = std::clamp(s_ptrY + (int)(ry * speed), 0, 1079);
            pin_pointer_set_pos(s_ptrX, s_ptrY);
        }
    }

    const std::array<int, 2> pos = getTouchPosition();
    Input::mousePointer.rawX = pos[0];
    Input::mousePointer.rawY = pos[1];
    const auto coords = Scratch::screenToScratchCoords((float)pos[0], (float)pos[1], PinScreen::width(), PinScreen::height());
    Input::mousePointer.x = (int)coords.first;
    Input::mousePointer.y = (int)coords.second;
    Input::clampMouseToStage();
    Input::mousePointer.isPressed = (buttons & 7) != 0 || click;
    if (buttons & 2) Input::mousePointer.mouseButton = Input::Mouse::RIGHT;
    else if (buttons & 4) Input::mousePointer.mouseButton = Input::Mouse::MIDDLE;
    else Input::mousePointer.mouseButton = Input::Mouse::LEFT;

    BlockExecutor::doSpriteClicking();
}
