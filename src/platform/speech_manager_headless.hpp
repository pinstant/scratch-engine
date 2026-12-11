// Speech bubbles for the Pinstant renderer (upstream's generic SpeechManager).
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "speech_manager.hpp"
#include <se_export.hpp>

class SE_EXPORT SpeechManagerPinstant : public SpeechManager {
  public:
    SpeechManagerPinstant() = default;
    ~SpeechManagerPinstant() override { cleanup(); }
};
