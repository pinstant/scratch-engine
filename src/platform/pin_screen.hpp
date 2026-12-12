// pin_screen - the stage framebuffer and its presentation on the TV.
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "pin_canvas.hpp"

namespace PinScreen {
bool init(int w, int h);      // stage size in pixels (4:3)
void shutdown();
PinCanvas::Target &target();  // the back buffer being drawn
void frameStart(); // the frame's drawing starts (for the timing log)
void present();               // show it (scaled to the screen height, centred) and flip
bool presentedSinceLastCheck();
// Screen (1920x1080 space) -> stage pixel; false when outside the stage.
bool screenToStage(int sx, int sy, int &x, int &y);
int width();
int height();
} // namespace PinScreen
