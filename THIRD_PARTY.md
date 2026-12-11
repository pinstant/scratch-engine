# Third-party code and assets

All vendored copies are pinned; nothing is downloaded at build time.

| Component | Version | Licence | Where |
|---|---|---|---|
| Scratch Everywhere! | b791ab27a8c9 (2026-12-11) | LGPL-3.0 | `vendor/ScratchEverywhere` (source, include, external-include, gfx/ingame) |
| yyjson | 0.13.0 (6447536015f3) | MIT | `vendor/yyjson` |
| miniz | 3.1.1 (d10b03cc7347) | MIT | `vendor/miniz` |
| expected-lite | v0.10.0 (3583e95bad46) | BSL-1.0 | `vendor/expected-lite` |
| Ryu (ulfjack) | 4c0618b0e44f | Apache-2.0 or BSL-1.0 | `vendor/ryu` |
| LunaSVG | v3.5.0 (83c58df8103d) | MIT | `vendor/lunasvg` |
| PlutoVG | v1.3.3 (bbd91f0d06a7) | MIT; FreeType-derived parts under the FTL | `vendor/plutovg` |
| stb | 21866938dc82 | MIT or public domain | `vendor/stb` |
| dr_libs | dfbebc36e7a1 | MIT-0 or public domain | `vendor/dr_libs` |
| TinySoundFont | a3621a19c650 | MIT | `vendor/TinySoundFont` |
| Fonts (Noto Sans/Serif, Griffy, Handlee, Knewave, Scratch Savers) | from upstream | OFL-1.1 | `vendor/ScratchEverywhere/gfx/ingame/fonts` |
| Grand9K Pixel font | from upstream | CC BY-SA 3.0 | same |
| Scratch Soundfont (`scratch.sf2`) | from upstream | CC BY-SA 2.0 (samples are Scratch support materials) | `vendor/ScratchEverywhere/gfx/ingame` |
| GCC libstdc++ / libgcc | Ubuntu 11.4.0 (from the SDK) | GPL-3.0+ with the GCC Runtime Library Exception | linked by the SDK |

Upstream expects a "ryuJS" fork of Ryu for number formatting; this port uses
plain Ryu (`src/compat/ryu/d2s.h`), so a few number-to-string edge cases may
differ from Scratch.

Licence texts are in `LICENSE` and `licenses/` and are packaged with the engine.
