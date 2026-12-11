# Scratch Everywhere! for Pinstant

A Pinstant engine that plays Scratch 3 projects (`.sb3`), built on the
open-source [Scratch Everywhere!](https://github.com/ScratchEverywhere/ScratchEverywhere)
runtime. Not affiliated with or endorsed by the Scratch Foundation, the
Scratch Team or MIT.

- Engine id `org.pinstant.engine.scratch`, format `scratch3`, extension `.sb3`.
- Licence: LGPL-3.0 (see `LICENSE`, `licenses/`, `THIRD_PARTY.md`). This source
  must be published alongside any build that is shipped.

## How it fits together

Upstream picks its backends with `RENDERER_*`, `WINDOWING_*` and `AUDIO_*`.
This port builds upstream's *headless* backend and replaces its headers and
sources with Pinstant ones in `src/platform/` (same class names, so upstream's
backend tables are untouched):

| File | Does |
|---|---|
| `pin_canvas.*` | software rasteriser: shapes, transformed image blits, glyphs, pen layer |
| `pin_screen.*` | the stage framebuffer, scaled to the screen height and centred |
| `renderer_pinstant.cpp` | `Renderer_Headless`: stage, sprites, pen, UI boxes |
| `image_pinstant.cpp` | `Image_Headless` (keeps RGBA pixels) and `TextObjectHeadless` (upstream's glyph atlas) |
| `input_pinstant.cpp` | window, keyboard, controllers (through upstream's control mapping), pointer, "ask" via OS text entry |
| `pinstant_os.cpp` | paths (`game:`, `save:`, in-memory `romfs/`), threads (run inline), timer |
| `src/main.cpp` | front end: settings, engine files, audio (48 kHz stereo from upstream's mixer), main loop |

Upstream source changes are marked `PINSTANT` (grep for it).

Disabled: networking, cloud variables, Lua/JS extensions, Discord, the JIT
(needs executable memory and I-cache maintenance), the menus.

## Engine settings

Stage resolution (480x360 or 960x720), d-pad as arrow keys or upstream's
letters, right stick as mouse (RB / R3 click), volume.

Per-project controls: put `<project>.sb3.json` next to the project with
`{"controls": {"<scratch key>": ["dpadUp", "A", ...]}}` (upstream's format).

## Building

Needs the Pinstant SDK with `build.cxx_stdlib` (`libstdc++`).

    python tools/pbuild.py <sdk>        # parallel compile with the SDK's flags
    python <sdk>/tools/pin.py build     # link, check and stage build/pkg/

### On a PC (test harness)

`host/` builds the engine natively on Linux against a stand-in SDK
(`host/host_pin.cpp`): frames are written as PPM, audio is measured, input is
scripted.

    python3 host/build.py <sdk> ~/scratch-host
    cd ~/scratch-host/run
    python3 <repo>/host/make_test_sb3.py "game:test.sb3"
    HOST_FRAMES=200 HOST_DUMP=100,190 HOST_INPUT='120-124:key:0x4F;160-163:mouse:1020,540' ../scratch-host
