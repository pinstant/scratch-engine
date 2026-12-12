// Pinstant front end for Scratch Everywhere!: loads the game's .sb3, runs the
// project loop, feeds audio. Modelled on upstream's libretro front end.
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "platform/input_headless.hpp"
#include "platform/pin_screen.hpp"
#include <audiostack.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cxxabi.h>
#include <exception>
#include <typeinfo>
#include <menuManager.hpp>
#include <pinstant/pin.h>
#include <pinstant/pin_engine.h>
#include <renderer.hpp>
#include <runtime.hpp>
#include <string>
#include <ui/theme.hpp>
#include <unzip.hpp>

static ScriptThread monitorDisplayThread;

// A C++ throw can't be caught here (no unwinding): it ends in std::terminate.
// Say what was thrown before the engine stops, instead of a bare exit 134.
#if defined(__aarch64__) // the console build links with --wrap=abort,--wrap=__cxa_throw
// abort() itself (linked with --wrap=abort): log who called it, as an
// offset from pin_main, to look up in build/game.elf.
extern "C" [[noreturn]] void __real_abort(void);
extern "C" int pin_main(int, char **);
extern "C" [[noreturn]] void __wrap_abort(void) {
    const uintptr_t ra = (uintptr_t)__builtin_return_address(0);
    pin_log("scratch: abort() called from pin_main%+lld", (long long)(ra - (uintptr_t)&pin_main));
    __real_abort();
}

// A throw (linked with --wrap=__cxa_throw): the SDK has no unwind tables, so
// it would abort inside the unwinder. Log what was thrown, and from where.
extern "C" [[noreturn]] void __wrap___cxa_throw(void *obj, std::type_info *t, void (*)(void *)) {
    const uintptr_t ra = (uintptr_t)__builtin_return_address(0);
    const char *name = t ? t->name() : "?";
    const char *what = "";
    if (t && (!std::strncmp(name, "St", 2) || std::strstr(name, "nlohmann") || std::strstr(name, "exception")))
        what = static_cast<std::exception *>(obj)->what();
    pin_log("scratch: C++ exception %s (%s) thrown from pin_main%+lld", name, what, (long long)(ra - (uintptr_t)&pin_main));
    std::_Exit(134);
}

#endif

[[noreturn]] static void onTerminate() {
    const std::type_info *t = abi::__cxa_current_exception_type();
    const char *name = t ? t->name() : "none";
    const char *what = "";
    if (t && (!std::strncmp(name, "St", 2) || std::strstr(name, "nlohmann") || std::strstr(name, "exception"))) {
        std::exception_ptr ep = std::current_exception();
        void *obj = *reinterpret_cast<void **>(&ep); // libstdc++: the thrown object
        if (obj) what = static_cast<std::exception *>(obj)->what();
    }
    pin_log("scratch: stopped by an uncaught C++ exception: %s: %s", name, what);
    std::_Exit(134);
}

// ------------------------------------------------------------ engine files
// The engine's own files (fonts, speech bubbles, the General MIDI sound font)
// are package files; upstream opens them as "romfs/gfx/...", so they are served
// from memory under those names.
static const char *const kAssets[] = {
    "gfx/ingame/missing.png",
    "gfx/ingame/speech.svg",
    "gfx/ingame/speech_simple.svg",
    "gfx/ingame/speechbubble.svg",
    "gfx/ingame/fonts/Grand9KPixel.ttf",
    "gfx/ingame/fonts/Griffy-Regular.ttf",
    "gfx/ingame/fonts/Handlee-Regular.ttf",
    "gfx/ingame/fonts/Knewave-Regular.ttf",
    "gfx/ingame/fonts/NotoSans-Medium.ttf",
    "gfx/ingame/fonts/NotoSerif-Regular.ttf",
    "gfx/ingame/fonts/ScratchSavers.ttf",
    "gfx/ingame/scratch.sf2",
};

static void loadAssets() {
    for (const char *name : kAssets) {
        size_t len = 0;
        void *data = pin_engine_data_load(name, &len);
        if (!data) {
            pin_log("scratch: missing engine file %s", name);
            continue;
        }
        ramfs_add((std::string("romfs/") + name).c_str(), data, len); // kept for the whole run
    }
}

// ------------------------------------------------------------ settings
static int volume = 10; // 0..10
static void readSettings() {
    char v[24];
    PinInput::stickCursor = pin_engine_setting_bool("stick_cursor", 0) != 0;
    PinInput::dpadArrows = !(pin_engine_setting_get("dpad", v, sizeof v) > 0 && !std::strcmp(v, "letters"));
    volume = pin_engine_setting_int("volume", 10);
    if (volume < 0) volume = 0;
    if (volume > 10) volume = 10;
    pin_log("scratch: settings: stick cursor %d, d-pad %s, volume %d", PinInput::stickCursor,
            PinInput::dpadArrows ? "arrows" : "letters", volume);
}

// ------------------------------------------------------------ audio
// 48 kHz stereo S16 push stream, filled from upstream's mixer.
enum { AUDIO_TARGET = 2400 }; // frames kept queued (50 ms)
static int audioOpened;
static int16_t audioBuf[1024 * 2];

static void audioStop() {
    if (audioOpened) pin_abi()->audio_close();
    audioOpened = 0;
}
static void audioStart() {
    audioStop();
    struct pin_audio_config cfg = {Mixer::rate, 2, PIN_AUDIO_S16, 4096};
    if (PIN_ABI_HAS(pin_abi(), audio_open) && PIN_ABI_HAS(pin_abi(), audio_write) && PIN_ABI_HAS(pin_abi(), audio_queued) &&
        pin_abi()->audio_open(&cfg) == 0) {
        if (cfg.channels == 2 && cfg.format == PIN_AUDIO_S16 && cfg.rate == Mixer::rate) audioOpened = 1;
        else pin_abi()->audio_close();
    }
    pin_log("scratch: audio %s", audioOpened ? "on (48 kHz stereo)" : "off");
}
static void audioPump() {
    if (!audioOpened) return;
    int queued = pin_abi()->audio_queued();
    if (queued < 0) {
        audioStop();
        return;
    }
    int want = AUDIO_TARGET - queued;
    while (want > 0) {
        int n = want > 1024 ? 1024 : want;
        Mixer::requestSound(audioBuf, n);
        if (volume < 10)
            for (int i = 0; i < n * 2; i++) audioBuf[i] = (int16_t)(audioBuf[i] * volume / 10);
        int k = pin_abi()->audio_write(audioBuf, (uint32_t)n);
        if (k <= 0) break;
        want -= k;
    }
}

static void lifecycle(const struct pin_event *ev) {
    if (ev->type == PIN_EV_PAUSED || ev->type == PIN_EV_SUSPENDING) audioStop();
    if (ev->type == PIN_EV_RESUMED) audioStart();
}

// ------------------------------------------------------------ messages
static void notice(const char *text) {
    struct pin_fb ui;
    if (pin_fb_init(&ui, 640, 360) < 0) return;
    while (!pin_quit_requested()) {
        pin_input_update();
        if (pin_key_pressed(PIN_KEY_ESCAPE) || pin_pad_pressed(0, PIN_PAD_B) || pin_pad_pressed(0, PIN_PAD_A)) break;
        pin_fb_clear(&ui, PIN_RGB(32, 36, 52));
        pin_fb_text(&ui, 32, 40, 3, PIN_RGB(255, 255, 255), "Scratch Everywhere!");
        pin_fb_text(&ui, 32, 80, 1, PIN_RGB(190, 196, 210), "Plays Scratch 3 projects (.sb3). Not affiliated with the Scratch Team.");
        pin_fb_text(&ui, 32, 130, 1, PIN_RGB(255, 220, 90), text);
        pin_fb_text(&ui, 32, 300, 1, PIN_RGB(190, 196, 210), "A / B / Escape: close");
        pin_fb_present(&ui);
    }
    pin_fb_free(&ui);
}

int pin_main(int, char **) {
    pin_log("scratch: start");
    std::set_terminate(onTerminate);
    const char *content = pin_engine_content(0);
    if (!content) {
        notice("Start a Scratch project from the dashboard.");
        return 0;
    }
    readSettings();
    loadAssets();

    char quality[16];
    const bool high = pin_engine_setting_get("quality", quality, sizeof quality) > 0 && !std::strcmp(quality, "high");
    if (!PinScreen::init(high ? 960 : 480, high ? 720 : 360)) pin_panic("scratch: no framebuffer");

    Unzip::filePath = std::string("game:") + content;
    pin_log("scratch: project %s", Unzip::filePath.c_str());
    if (!Render::init()) pin_panic("scratch: renderer init failed");
    if (!MenuManager::loadProject()) {
        Render::deInit();
        PinScreen::shutdown();
        notice("This project could not be loaded.");
        return 1;
    }
    UI::Theme::load(); // monitor and UI colours (upstream's menu start-up does this)
    Scratch::initializeRuntime();
    Scratch::initializeScratchProject();

    pin_input_event_hook = lifecycle;
    audioStart();

    uint64_t frames = 0;
    while (!pin_quit_requested()) {
        pin_input_update();
        if (pin_engine_settings_changed()) readSettings();
        if (pin_quit_requested()) break;
        if (pin_paused()) {
            Render::renderSprites(); // keep the stage on screen behind the overlay
            continue;
        }
        auto code = Scratch::stepScratchProject(monitorDisplayThread);
        if (!code.first) break;
        audioPump();
        if (PinScreen::presentedSinceLastCheck()) frames++;
        else pin_sleep_us(1000); // between frames: don't spin flat out
    }
    pin_log("scratch: quit after %llu frames", (unsigned long long)frames);
    audioStop();
    pin_input_event_hook = NULL;
    Scratch::cleanupScratchProject();
    Render::deInit();
    PinScreen::shutdown();
    return 0;
}
